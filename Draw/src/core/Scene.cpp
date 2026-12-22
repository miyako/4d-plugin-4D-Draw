#include "Geometry.h"
#include "Live.h"
#include "Services.h"
#include "Text.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace dr {

static Services* g_services = nullptr;
void setServices(Services* s) { g_services = s; }
Services& services() { return *g_services; }

namespace {

struct Builder {
    const Snapshot& doc;
    const Snapshot& whole;
    Scene& scene;

    void path(const Object& o, const Matrix& m, Path p, std::optional<Fill> fill, std::optional<Line> line) {
        if (fill && fill->pattern == 1) fill.reset();
        if (line && line->pattern == 1) line.reset();
        if ((!fill && !line) || p.empty()) return;
        SceneItem i;
        i.object = o.id;
        i.name = o.name;
        i.matrix = m;
        i.path = std::move(p);
        i.fill = fill;
        i.line = line;
        scene.items.push_back(std::move(i));
    }
    // A line with its endmarks. The arrow's tip is the end point; the line stops inside the arrow.
    void endmark(const Object& o, const Matrix& m, const Segment& s, Point tip, double ux, double uy) {        // u points out of the line
        double w = s.line.width, size = std::max(6.0, w * 4);
        bool arrow = s.endmarks.kind == EndmarkKind::arrow;
        double h = arrow ? size * 0.4 : size / 2;
        Line plain = s.line;
        plain.style = nullptr;
        if (arrow) path(o, m, {{PathVerb::move, tip, {}, {}}, {PathVerb::line, {tip.x - ux * size - uy * h, tip.y - uy * size + ux * h}, {}, {}},
                               {PathVerb::line, {tip.x - ux * size + uy * h, tip.y - uy * size - ux * h}, {}, {}}, {PathVerb::close, {}, {}, {}}}, Fill{s.line.pattern, s.line.color, s.line.opacity}, {});
        else path(o, m, {{PathVerb::move, {tip.x - uy * h, tip.y + ux * h}, {}, {}}, {PathVerb::line, {tip.x + uy * h, tip.y - ux * h}, {}, {}}}, {}, plain);
    }
    void connector(const Object& o, const Segment& s) {
        for (const Attachment* a : {&s.connector->from, &s.connector->to}) if (a->object && isHidden(a->object)) return;
        Path p = segmentPath(s);
        if (s.endmarks.at == EndmarkAt::none || s.line.pattern == 1) { path(o, {}, std::move(p), {}, s.line); return; }
        double size = std::max(6.0, s.line.width * 4), cut = s.endmarks.kind == EndmarkKind::arrow ? size * 0.8 : 0;
        auto unit = [](Point a, Point b) { double l = std::hypot(b.x - a.x, b.y - a.y); return l > 1e-9 ? Point{(b.x - a.x) / l, (b.y - a.y) / l} : Point{}; };
        Point a = s.from, b = s.to;
        PathVerb& last = p.back();
        Point da = unit(p[1].kind == PathVerb::cubic ? p[1].c1 : p[1].p, a), db = unit(last.kind == PathVerb::cubic ? last.c2 : p[p.size() - 2].p, b);
        double first = std::hypot(p[1].p.x - a.x, p[1].p.y - a.y) / 2, end = std::hypot(p[p.size() - 2].p.x - b.x, p[p.size() - 2].p.y - b.y) / 2;
        bool atStart = int(s.endmarks.at) & 1, atEnd = int(s.endmarks.at) & 2;
        if (atStart) { double k = std::min(cut, first); p[0].p = {a.x - da.x * k, a.y - da.y * k}; }
        if (atEnd) { double k = std::min(cut, end); last.p = {b.x - db.x * k, b.y - db.y * k}; }
        path(o, {}, std::move(p), {}, s.line);
        if (atStart) endmark(o, {}, s, a, da.x, da.y);
        if (atEnd) endmark(o, {}, s, b, db.x, db.y);
    }
    void segment(const Object& o, const Matrix& m, const Segment& s) {
        if (s.connector) { connector(o, s); return; }
        Point a = s.from, b = s.to;
        double len = std::hypot(b.x - a.x, b.y - a.y), w = s.line.width, size = std::max(6.0, w * 4);
        if (len <= 0 || s.endmarks.at == EndmarkAt::none || s.line.pattern == 1) { path(o, m, {{PathVerb::move, a, {}, {}}, {PathVerb::line, b, {}, {}}}, {}, s.line); return; }
        double dx = (b.x - a.x) / len, dy = (b.y - a.y) / len;
        bool atStart = int(s.endmarks.at) & 1, atEnd = int(s.endmarks.at) & 2, arrow = s.endmarks.kind == EndmarkKind::arrow;
        double cut = arrow ? std::min(size * 0.8, len / 2) : 0;
        Point from{a.x + (atStart ? dx * cut : 0), a.y + (atStart ? dy * cut : 0)}, to{b.x - (atEnd ? dx * cut : 0), b.y - (atEnd ? dy * cut : 0)};
        path(o, m, {{PathVerb::move, from, {}, {}}, {PathVerb::line, to, {}, {}}}, {}, s.line);
        auto mark = [&](Point tip, double ux, double uy) { endmark(o, m, s, tip, ux, uy); };
        if (atStart) mark(a, -dx, -dy);
        if (atEnd) mark(b, dx, dy);
    }
    Matrix flipped(const Object& o, const Matrix& m) {
        if (!o.flipH && !o.flipV) return m;
        Point c = o.frame.center();
        return multiply(m, {o.flipH ? -1.0 : 1.0, 0, 0, o.flipV ? -1.0 : 1.0, o.flipH ? 2 * c.x : 0, o.flipV ? 2 * c.y : 0});
    }
    void text(const Object& o, const Matrix& m, const Text& t) {
        SceneItem i;
        i.kind = SceneItem::Kind::text;
        i.object = o.id;
        i.name = o.name;
        i.matrix = flipped(o, m);
        i.text = std::make_shared<const Text>(display(t, doc.settings.showValues).text);
        i.box = o.frame;
        i.clipToBox = t.fixedFrame;
        if (!i.text->content.empty()) scene.items.push_back(std::move(i));
    }
    void picture(const Object& o, const Matrix& m, const Picture& p) {
        auto it = doc.resources.find(p.resource);
        if (it == doc.resources.end() || !it->second.bytes || (p.reference && !doc.settings.showValues)) {
            path(o, m, rectanglePath(o.frame, 0), Fill{2, 0, 1}, Line{3, 0x808080, 0.25, 1});
            if (!p.reference) return;
            SceneItem i;
            Text t;
            t.content = toUtf16(referenceName(*p.reference));
            t.style = doc.settings.defaults.textStyle;
            t.style.size = 9;
            i.kind = SceneItem::Kind::text;
            i.object = o.id;
        i.name = o.name;
            i.matrix = m;
            i.text = std::make_shared<const Text>(std::move(t));
            i.box = {o.frame.x + 2, o.frame.y + 2, std::max(1.0, o.frame.width - 4), std::max(1.0, o.frame.height - 4)};
            i.clipToBox = true;
            scene.items.push_back(std::move(i));
            return;
        }
        SceneItem i;
        i.kind = SceneItem::Kind::image;
        i.object = o.id;
        i.name = o.name;
        i.matrix = flipped(o, m);
        i.image = it->second.bytes;
        i.mime = it->second.mime;
        i.box = o.frame;
        i.adjust = p.adjust;
        double w = it->second.width, h = it->second.height;
        if (p.display == Picture::Display::scaled) {
            if (p.cornerRadius > 0) { i.path = rectanglePath(o.frame, p.cornerRadius); i.clipToBox = true; }
            scene.items.push_back(std::move(i));
        }
        else {                                                    // its own size, clipped to the frame
            i.path = rectanglePath(o.frame, p.cornerRadius);
            i.clipToBox = true;
            i.box.width = w;
            i.box.height = h;
            if (p.display == Picture::Display::truncatedCentered) { i.box.x += (o.frame.width - w) / 2; i.box.y += (o.frame.height - h) / 2; }
            scene.items.push_back(std::move(i));
        }
    }
    std::optional<std::unordered_set<ObjectId>> hidden;          // objects that are not drawn, filled when a connector asks
    void collectHidden(const Object& o, bool off, const json::Value* row) {
        row = rowOf(doc.data(), o, row);
        auto l = o.hidden || off ? std::nullopt : look(o, row);
        off = off || o.hidden || (l && l->object.hidden);
        if (off) hidden->insert(o.id);
        if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) collectHidden(*c, off, row);
    }
    bool isHidden(ObjectId id) {
        if (!hidden) { hidden.emplace(); for (const auto& o : whole.objects) collectHidden(*o, false, nullptr); }
        return hidden->count(id) != 0;
    }
    void object(const Object& stored, const std::unordered_set<ObjectId>* only, const json::Value* row) {
        row = rowOf(doc.data(), stored, row);
        auto live = look(stored, row);
        const Object& o = live ? live->object : stored;
        if (o.hidden) return;
        if (only && only->count(o.id)) only = nullptr;
        if (auto* g = std::get_if<Group>(&o.shape)) { for (const auto& c : g->children) object(*c, only, row); return; }
        if (only) return;
        std::size_t start = scene.items.size();
        draw(o, live ? live->level : std::nullopt);
        if (o.shadow && o.shadow->opacity > 0) shadow(o, start);
    }
    // The shadow lies under the whole object: of its filled parts, or of its lines when it has none.
    void shadow(const Object& o, std::size_t start) {
        std::vector<SceneItem> under;
        auto filled = [](const SceneItem& i) { return i.kind == SceneItem::Kind::path && i.fill && !i.clipToBox; };
        bool any = std::any_of(scene.items.begin() + std::ptrdiff_t(start), scene.items.end(), filled);
        for (std::size_t k = start; k < scene.items.size(); ++k) {
            const SceneItem& i = scene.items[k];
            if (i.kind == SceneItem::Kind::path && (i.clipToBox || (any && !i.fill))) continue;
            SceneItem n = i;
            n.shadow = o.shadow;
            n.outside = i.kind == SceneItem::Kind::path && i.fill && i.fill->opacity < 1;
            if (i.kind == SceneItem::Kind::image) { n.kind = SceneItem::Kind::path; n.path = rectanglePath(o.frame, imageRadius(o)); n.fill = Fill{3, 0, 1}; n.image = nullptr; n.clipToBox = false; }
            under.push_back(std::move(n));
        }
        scene.items.insert(scene.items.begin() + std::ptrdiff_t(start), std::make_move_iterator(under.begin()), std::make_move_iterator(under.end()));
    }
    static double imageRadius(const Object& o) { auto* p = std::get_if<Picture>(&o.shape); return p ? p->cornerRadius : 0; }
    // Fills a shape up to a level from the bottom; the rest is a faint version of the same fill.
    void filled(const Object& o, const Matrix& m, const Path& p, const Fill& f, double level) {
        Fill faint = f;
        faint.opacity *= 0.15;
        path(o, m, p, faint, {});
        std::size_t n = scene.items.size();
        path(o, m, p, f, {});
        if (scene.items.size() == n) return;
        Rect b = pathBounds(p, {});
        scene.items.back().clipToBox = true;
        scene.items.back().box = {b.x, b.y + b.height * (1 - level), b.width, b.height * level};
    }
    void draw(const Object& o, std::optional<double> level) {
        Matrix m = placement(o);
        if (auto* a = std::get_if<Arc>(&o.shape)) {
            path(o, m, outlinePath(o), a->fill, {});
            Path curve = wedgePath(o.frame, a->start, a->length, true);
            Matrix k = flipped(o, m);
            path(o, k, std::move(curve), {}, a->line);
        } else if (auto* s = std::get_if<Segment>(&o.shape)) segment(o, m, *s);
        else if (auto* t = std::get_if<Text>(&o.shape)) text(o, m, *t);
        else if (auto* p = std::get_if<Picture>(&o.shape)) picture(o, m, *p);
        else {
            const Fill* f = fillOf(o);
            const Line* l = lineOf(o);
            if (level && f) { filled(o, m, outlinePath(o), *f, *level); f = nullptr; }
            path(o, m, outlinePath(o), f ? std::optional<Fill>(*f) : std::nullopt, l ? std::optional<Line>(*l) : std::nullopt);
        }
    }
};

}  // namespace

Scene buildScene(const Snapshot& s, TextEngine&, Layer layer, const std::vector<ObjectId>& only, const Snapshot* whole) {
    Scene scene;
    scene.area = {0, 0, s.settings.width, s.settings.height};
    Builder b{s, whole ? *whole : s, scene, {}};
    std::unordered_set<ObjectId> set(only.begin(), only.end());
    for (const auto& o : s.objects)
        if (layer == Layer::all || o->background == (layer == Layer::background)) b.object(*o, only.empty() ? nullptr : &set, nullptr);
    return scene;
}

}  // namespace dr
