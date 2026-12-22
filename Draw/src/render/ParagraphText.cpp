// Text layout with SkParagraph. Every index is in UTF-16 units.
#include "Skia.h"
#include "../core/Services.h"
#include "../core/Text.h"

#include "include/core/SkFontMetrics.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkTypeface.h"
#include "modules/skparagraph/include/FontCollection.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skparagraph/include/ParagraphStyle.h"
#include "modules/skunicode/include/SkUnicode_icu.h"
#if defined(__APPLE__)
#include "include/ports/SkFontMgr_mac_ct.h"
#elif defined(_WIN32)
#include "include/ports/SkTypeface_win.h"
#else
#include "include/ports/SkFontMgr_fontconfig.h"
#include "include/ports/SkFontScanner_FreeType.h"
#endif

#include <algorithm>
#include <cmath>
#include <list>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace dr::render {

namespace tl = skia::textlayout;

namespace {

// SkParagraph and its font collection are not thread-safe: one lock covers layout and painting.
std::recursive_mutex& textMutex() { static std::recursive_mutex m; return m; }

const char* fallbackFamily() {
#if defined(_WIN32)
    return "Arial";
#elif defined(__APPLE__)
    return "Helvetica";
#else
    return "DejaVu Sans";
#endif
}

struct Layout {
    std::unique_ptr<tl::Paragraph> paragraph;
    std::u16string text;                          // as laid out: never empty
    bool empty = false;
    double width = 0;
    std::vector<GlyphLine> lines;
    double height = 0;
};

class Engine final : public TextEngine {
public:
    Engine() {
        fonts_ = sk_make_sp<tl::FontCollection>();
        fonts_->setDefaultFontManager(fontManager(), fallbackFamily());
        fonts_->enableFontFallback();
        fonts_->getParagraphCache()->turnOn(false);
        unicode_ = SkUnicodes::ICU::Make();
    }

    std::shared_ptr<Layout> layout(const Text& t, double width, bool adaptive = false) {
        std::string key;
        auto add = [&](const auto& v) { key.append(reinterpret_cast<const char*>(&v), sizeof v); };
        auto style = [&](const TextStyle& s) { add(s.size); add(s.style); add(s.color); key += s.font; key += '\0'; };
        add(width); add(t.justify); add(adaptive);
        style(t.style);
        for (const Run& r : t.runs) { add(r.start); add(r.length); style(r.style); }
        key.append(reinterpret_cast<const char*>(t.content.data()), t.content.size() * 2);
        if (auto it = index_.find(key); it != index_.end()) { order_.splice(order_.begin(), order_, it->second); return it->second->second; }
        auto l = make(t, width, adaptive);
        order_.emplace_front(key, l);
        index_[key] = order_.begin();
        if (order_.size() > 512) { index_.erase(order_.back().first); order_.pop_back(); }
        return l;
    }

    std::vector<GlyphLine> lines(const Text& t, double width) override { std::lock_guard g(textMutex()); return layout(t, width)->lines; }
    double height(const Text& t, double width) override { std::lock_guard g(textMutex()); return layout(t, width)->height; }
    TextHit hit(const Text& t, double width, Point p) override {
        std::lock_guard g(textMutex());
        auto l = layout(t, width);
        if (l->empty) return {0, true};
        double y = std::clamp(p.y, 0.0, std::max(0.0, l->height - 0.01));
        // Past the end of a line that ends in a line feed: stay before the line feed.
        const GlyphLine* line = &l->lines.back();
        double top = 0;
        for (const GlyphLine& k : l->lines) { if (y < top + k.height) { line = &k; break; } top += k.height; }
        auto r = l->paragraph->getGlyphPositionAtCoordinate(SkScalar(p.x), SkScalar(y));
        std::int32_t i = std::clamp<std::int32_t>(r.position, line->start, line->start + line->length);
        return {i, r.affinity == tl::Affinity::kDownstream};
    }
    Rect caret(const Text& t, double width, std::int32_t i) override {
        std::lock_guard g(textMutex());
        auto l = layout(t, width);
        i = std::clamp(i, 0, std::int32_t(t.content.size()));
        double top = 0;
        const GlyphLine* line = nullptr;
        for (const GlyphLine& k : l->lines) {
            line = &k;
            bool last = &k == &l->lines.back();
            if (last || i < k.start + k.length || (i == k.start + k.length && (std::size_t(i) < l->text.size() && l->text[std::size_t(i)] == u'\n'))) break;
            top += k.height;
        }
        if (!line) return {0, 0, 0, l->height};
        double x = line->x;
        if (!l->empty) {
            if (i > line->start) {                        // the trailing edge of the character before
                tl::Paragraph::GlyphInfo g;
                if (l->paragraph->getGlyphInfoAtUTF16Offset(std::size_t(i - 1), &g)) x = g.fDirection == tl::TextDirection::kLtr ? g.fGraphemeLayoutBounds.right() : g.fGraphemeLayoutBounds.left();
                if (l->text[std::size_t(i - 1)] == u' ' ) { auto b = box(*l, i - 1, i); if (b.width > 0) x = b.right(); }
            } else if (line->length > 0) {
                tl::Paragraph::GlyphInfo g;
                if (l->paragraph->getGlyphInfoAtUTF16Offset(std::size_t(i), &g)) x = g.fDirection == tl::TextDirection::kLtr ? g.fGraphemeLayoutBounds.left() : g.fGraphemeLayoutBounds.right();
            }
        } else x = t.justify == Justify::center ? width / 2 : t.justify == Justify::right ? width : 0;
        if (!l->empty && line->length == 0) x = t.justify == Justify::center ? width / 2 : t.justify == Justify::right ? width : 0;
        return {x, top, 1, line->height};
    }
    std::vector<Rect> selection(const Text& t, double width, std::int32_t first, std::int32_t last) override {
        std::lock_guard g(textMutex());
        std::vector<Rect> out;
        auto l = layout(t, width);
        if (l->empty || first >= last) return out;
        for (const auto& b : l->paragraph->getRectsForRange(unsigned(first), unsigned(last), tl::RectHeightStyle::kMax, tl::RectWidthStyle::kTight))
            out.push_back({b.rect.x(), b.rect.y(), std::max(2.0f, b.rect.width()), b.rect.height()});
        return out;
    }
    std::int32_t clusterStart(const Text& t, std::int32_t i) override { return cluster(t, i).first; }
    std::int32_t clusterEnd(const Text& t, std::int32_t i) override { return cluster(t, i).second; }

    std::pair<std::int32_t, std::int32_t> cluster(const Text& t, std::int32_t i) {      // {i, i} on a boundary
        std::int32_t n = std::int32_t(t.content.size());
        if (i <= 0 || i >= n) return {std::clamp(i, 0, n), std::clamp(i, 0, n)};
        if (t.content[std::size_t(i)] < 0x300 && t.content[std::size_t(i - 1)] < 0x300) return {i, i};
        std::lock_guard g(textMutex());
        if (t.content != graphemeText_) {
            graphemeText_ = t.content;
            graphemes_.clear();
            auto it = unicode_->makeBreakIterator("en", SkUnicode::BreakType::kGraphemes);
            if (it && it->setText(graphemeText_.data(), int(graphemeText_.size())))
                for (int p = it->first(); ; p = it->next()) { graphemes_.push_back(p); if (it->isDone() || p >= n) break; }
        }
        auto hi = std::lower_bound(graphemes_.begin(), graphemes_.end(), i);
        if (hi == graphemes_.end()) return {i, i};
        if (*hi == i) return {i, i};
        return {hi == graphemes_.begin() ? 0 : *(hi - 1), *hi};
    }

private:
    static Rect box(Layout& l, std::int32_t a, std::int32_t b) {
        Rect r;
        for (const auto& k : l.paragraph->getRectsForRange(unsigned(a), unsigned(b), tl::RectHeightStyle::kMax, tl::RectWidthStyle::kTight)) r = {k.rect.x(), k.rect.y(), k.rect.width(), k.rect.height()};
        return r;
    }
    tl::TextStyle style(const TextStyle& s, bool adaptive) {
        tl::TextStyle t;
        t.setFontFamilies({SkString(s.font.c_str()), SkString(fallbackFamily())});
        t.setFontSize(SkScalar(std::max(1.0, s.size)));
        t.setFontStyle({s.style & bold ? SkFontStyle::kBold_Weight : SkFontStyle::kNormal_Weight, SkFontStyle::kNormal_Width, s.style & italic ? SkFontStyle::kItalic_Slant : SkFontStyle::kUpright_Slant});
        t.setSubpixel(true);
        t.setFontHinting(SkFontHinting::kNone);
        t.setFontEdging(SkFont::Edging::kAntiAlias);
        SkColor c = 0xFF000000 | (adaptive ? adaptColor(std::uint32_t(s.color)) : std::uint32_t(s.color));
        t.setColor(c);
        if (s.style & outline) {
            SkPaint p;
            p.setAntiAlias(true);
            p.setColor(c);
            p.setStyle(SkPaint::kStroke_Style);
            p.setStrokeWidth(SkScalar(std::max(0.5, s.size / 24)));
            t.setForegroundPaint(p);
        }
        if (s.style & shadow) t.addShadow({SkColorSetA(c, 90), {SkScalar(std::max(1.0, s.size / 14)), SkScalar(std::max(1.0, s.size / 14))}, 0});
        if (s.style & underline) { t.setDecoration(tl::TextDecoration::kUnderline); t.setDecorationColor(c); t.setDecorationMode(tl::TextDecorationMode::kThrough); }
        return t;
    }
    std::shared_ptr<Layout> make(const Text& t, double width, bool adaptive) {
        auto l = std::make_shared<Layout>();
        l->empty = t.content.empty();
        l->text = l->empty ? u"x" : t.content;
        l->width = width;
        tl::ParagraphStyle p;
        p.setTextStyle(style(t.style, adaptive));
        p.setTextAlign(t.justify == Justify::center ? tl::TextAlign::kCenter : t.justify == Justify::right ? tl::TextAlign::kRight : tl::TextAlign::kLeft);
        p.setApplyRoundingHack(false);
        p.setReplaceTabCharacters(true);
        p.turnHintingOff();
        auto b = tl::ParagraphBuilder::make(p, fonts_, unicode_);
        std::int32_t at = 0, n = std::int32_t(l->text.size());
        auto put = [&](std::int32_t to, const TextStyle& s) {
            to = std::min(to, n);
            if (to <= at) return;
            b->pushStyle(style(s, adaptive));
            b->addText(l->text.substr(std::size_t(at), std::size_t(to - at)));
            b->pop();
            at = to;
        };
        if (!l->empty) for (const Run& r : t.runs) { put(r.start, t.style); put(r.start + r.length, r.style); }
        put(n, t.style);
        l->paragraph = b->Build();
        l->paragraph->layout(SkScalar(std::max(1.0, width)));
        l->height = l->paragraph->getHeight();
        std::vector<tl::LineMetrics> m;
        l->paragraph->getLineMetrics(m);
        auto at16 = [&](std::size_t i) { return std::int32_t(std::min(i, l->text.size())); };      // already UTF-16 here
        for (const auto& k : m) {
            GlyphLine g;
            g.start = l->empty ? 0 : at16(k.fStartIndex);
            g.length = l->empty ? 0 : std::max(0, at16(k.fEndIndex) - g.start);
            while (g.length > 0 && l->text[std::size_t(g.start + g.length - 1)] == u'\n') --g.length;
            g.x = k.fLeft;
            g.baseline = k.fBaseline;
            g.width = l->empty ? 0 : k.fWidth;
            g.height = k.fHeight;
            l->lines.push_back(g);
        }
        return l;
    }

    sk_sp<tl::FontCollection> fonts_;
    sk_sp<SkUnicode> unicode_;
    std::list<std::pair<std::string, std::shared_ptr<Layout>>> order_;
    std::unordered_map<std::string, std::list<std::pair<std::string, std::shared_ptr<Layout>>>::iterator> index_;
    std::u16string graphemeText_;
    std::vector<std::int32_t> graphemes_;
};

Engine& engine() { static Engine* e = new Engine; return *e; }     // never destroyed: 4D unloads plugins late

}  // namespace

sk_sp<SkFontMgr> fontManager() {
    static sk_sp<SkFontMgr>* m = new sk_sp<SkFontMgr>(
#if defined(__APPLE__)
        SkFontMgr_New_CoreText(nullptr)
#elif defined(_WIN32)
        SkFontMgr_New_DirectWrite()
#else
        SkFontMgr_New_FontConfig(nullptr, SkFontScanner_Make_FreeType())
#endif
    );
    return *m;
}
std::vector<std::string> families() {
    static const auto* v = [] {
        std::lock_guard g(textMutex());
        auto* out = new std::vector<std::string>;
        for (int i = 0; i < fontManager()->countFamilies(); ++i) {
            SkString s;
            fontManager()->getFamilyName(i, &s);
            if (!s.isEmpty() && s[0] != '.') out->push_back(s.c_str());
        }
        std::sort(out->begin(), out->end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
        out->erase(std::unique(out->begin(), out->end()), out->end());
        return out;
    }();
    return *v;
}
bool installed(const std::string& name) {
    static const auto* set = [] { auto* s = new std::unordered_set<std::string>; for (const auto& f : families()) s->insert(lower(f)); return s; }();
    return set->count(lower(name)) != 0;
}

TextEngine& textEngine() { return engine(); }

void paintText(SkCanvas& c, const Text& t, const Rect& box, bool adaptive) {
    std::lock_guard g(textMutex());
    if (t.content.empty()) return;
    engine().layout(t, box.width, adaptive)->paragraph->paint(&c, SkScalar(box.x), SkScalar(box.y));
}

std::vector<TextPiece> textPieces(const Text& t, double width, bool outlines) {
    std::lock_guard g(textMutex());
    std::vector<TextPiece> out;
    if (t.content.empty()) return out;
    auto l = engine().layout(t, width);
    for (const GlyphLine& k : l->lines) {
        std::int32_t at = k.start, end = k.start + k.length;
        while (at < end) {
            TextStyle s = styleAt(t, at);
            std::int32_t to = at + 1;
            for (const Run& r : t.runs) { if (r.start > at) { to = std::min(end, r.start); break; } if (at < r.start + r.length) { to = std::min(end, r.start + r.length); break; } to = end; }
            if (t.runs.empty()) to = end;
            if (to <= at) to = at + 1;
            TextPiece p;
            p.start = at;
            p.length = to - at;
            p.style = s;
            p.baseline = k.baseline;
            double left = 1e9, right = -1e9;
            for (const auto& b : l->paragraph->getRectsForRange(unsigned(at), unsigned(to), tl::RectHeightStyle::kTight, tl::RectWidthStyle::kTight)) { left = std::min(left, double(b.rect.left())); right = std::max(right, double(b.rect.right())); }
            p.x = left > right ? k.x : left;
            p.width = left > right ? 0 : right - left;
            out.push_back(std::move(p));
            at = to;
        }
    }
    if (!outlines) return out;
    // Glyph outlines, sorted into the pieces by position in the text.
    std::vector<std::int32_t> map;
    for (std::size_t i = 0; i < l->text.size(); ++i) {
        char32_t c = l->text[i];
        bool pair = c >= 0xD800 && c < 0xDC00;
        for (int k = 0, n = pair ? 4 : c < 0x80 ? 1 : c < 0x800 ? 2 : 3; k < n; ++k) map.push_back(std::int32_t(i));
        if (pair) ++i;
    }
    std::vector<SkPathBuilder> builders(out.size());
    std::vector<bool> complete(out.size(), true);
    l->paragraph->visit([&](int, const tl::Paragraph::VisitorInfo* v) {
        if (!v) return;
        for (int i = 0; i < v->count; ++i) {
            std::size_t byte = v->utf8Starts[i];
            if (byte >= map.size()) continue;
            std::int32_t at = map[byte];
            for (std::size_t k = 0; k < out.size(); ++k) {
                if (at < out[k].start || at >= out[k].start + out[k].length) continue;
                auto path = v->font.getPath(v->glyphs[i]);
                if (!path) { complete[k] = false; break; }
                builders[k].addPath(*path, SkMatrix::Translate(v->origin.x() + v->positions[i].x(), v->origin.y() + v->positions[i].y()));
                break;
            }
        }
    });
    for (std::size_t k = 0; k < out.size(); ++k) if (complete[k]) out[k].outline = builders[k].detach();
    return out;
}

}  // namespace dr::render
