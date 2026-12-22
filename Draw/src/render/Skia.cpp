// Painting a Scene with Skia, and the raster and PDF formats.
#include "Skia.h"
#include "../core/Geometry.h"
#include "../core/Patterns.h"
#include "../core/Services.h"
#include "../core/Text.h"
#include "Version.h"

#include "include/codec/SkCodec.h"
#include "include/codec/SkEncodedImageFormat.h"
#include "include/codec/SkGifDecoder.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/codec/SkPngDecoder.h"
#include "include/codec/SkWebpDecoder.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkBlurTypes.h"
#include "include/core/SkColorFilter.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkMaskFilter.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPathUtils.h"
#include "include/core/SkShader.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/docs/SkPDFDocument.h"
#include "include/docs/SkPDFJpegHelpers.h"
#include "include/effects/SkColorMatrix.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"
#include "include/effects/SkImageFilters.h"
#include "include/encode/SkJpegEncoder.h"
#include "include/encode/SkPngEncoder.h"
#include "modules/skresources/include/SkResources.h"
#include "modules/skshaper/include/SkShaper_factory.h"
#include "modules/skshaper/include/SkShaper_harfbuzz.h"
#include "modules/skshaper/include/SkShaper_skunicode.h"
#include "modules/skunicode/include/SkUnicode_icu.h"
#include "modules/svg/include/SkSVGDOM.h"
#include "modules/svg/include/SkSVGRenderContext.h"
#include "modules/svg/include/SkSVGSVG.h"

#include <algorithm>
#include <cmath>
#include <list>
#include <mutex>

namespace dr::render {

// ---- colours -------------------------------------------------------------------------------------------

static double linear(double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }
static double gamma(double v) { v = std::clamp(v, 0.0, 1.0); return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055; }
// Lightness inverted in OKLab and kept between the dark page (0.2) and near-white (0.97).
std::uint32_t adaptColor(std::uint32_t c) {
    double r = linear((c >> 16 & 255) / 255.0), g = linear((c >> 8 & 255) / 255.0), b = linear((c & 255) / 255.0);
    double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b), m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b),
           s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    double L = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, A = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s, B = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    L = 0.97 - L * 0.77;
    l = L + 0.3963377774 * A + 0.2158037573 * B;
    m = L - 0.1055613458 * A - 0.0638541728 * B;
    s = L - 0.0894841775 * A - 1.2914855480 * B;
    l = l * l * l; m = m * m * m; s = s * s * s;
    auto byte = [](double v) { return std::uint32_t(std::lround(gamma(v) * 255)); };
    return byte(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s) << 16 | byte(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s) << 8 | byte(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s);
}
static SkColor color(std::int32_t rgb, double opacity, bool adaptive) {
    std::uint32_t c = std::uint32_t(rgb) & 0xFFFFFF;
    return SkColorSetA(0xFF000000 | (adaptive ? adaptColor(c) : c), U8CPU(std::lround(255 * std::clamp(opacity, 0.0, 1.0))));
}

// ---- pictures ------------------------------------------------------------------------------------------

static std::unique_ptr<SkCodec> codec(const Bytes& b) {
    auto data = SkData::MakeWithCopy(b.data(), b.size());
    if (SkPngDecoder::IsPng(b.data(), b.size())) return SkPngDecoder::Decode(data, nullptr);
    if (SkJpegDecoder::IsJpeg(b.data(), b.size())) return SkJpegDecoder::Decode(data, nullptr);
    if (SkGifDecoder::IsGif(b.data(), b.size())) return SkGifDecoder::Decode(data, nullptr);
    if (SkWebpDecoder::IsWebp(b.data(), b.size())) return SkWebpDecoder::Decode(data, nullptr);
    return nullptr;
}
static bool isSvg(const Bytes& b) {
    std::string_view head(reinterpret_cast<const char*>(b.data()), std::min<std::size_t>(b.size(), 4096));
    return head.find("<svg") != std::string_view::npos;
}
namespace {
struct Shapers final : SkShapers::Factory {                  // HarfBuzz with font fallback, for <text> in SVG pictures
    sk_sp<SkUnicode> unicode = SkUnicodes::ICU::Make();
    std::unique_ptr<SkShaper> makeShaper(sk_sp<SkFontMgr> fallback) override { return SkShapers::HB::ShaperDrivenWrapper(unicode, std::move(fallback)); }
    std::unique_ptr<SkShaper::BiDiRunIterator> makeBidiRunIterator(const char* t, size_t n, uint8_t level) override { return SkShapers::unicode::BidiRunIterator(unicode, t, n, level); }
    std::unique_ptr<SkShaper::ScriptRunIterator> makeScriptRunIterator(const char* t, size_t n, SkFourByteTag script) override { return SkShapers::HB::ScriptRunIterator(t, n, script); }
    SkUnicode* getUnicode() override { return unicode.get(); }
};
}  // namespace
// Only data: URIs are resolved, so a picture cannot reach the network or other files.
static sk_sp<SkSVGDOM> dom(const Bytes& b) {
    SkMemoryStream s(b.data(), b.size());
    return SkSVGDOM::Builder().setFontManager(fontManager()).setTextShapingFactory(sk_make_sp<Shapers>())
        .setResourceProvider(skresources::DataURIResourceProviderProxy::Make(nullptr, skresources::ImageDecodeStrategy::kPreDecode, fontManager())).make(s);
}
static SkSize svgSize(SkSVGDOM& d) {
    SkSize s = d.getRoot()->intrinsicSize(SkSVGLengthContext(SkSize::Make(0, 0)));
    if (s.isEmpty()) if (auto& v = d.getRoot()->getViewBox(); v.has_value()) s = SkSize::Make(v->width(), v->height());
    if (s.isEmpty()) s = SkSize::Make(300, 150);
    return s;
}
namespace {
std::mutex& pictureMutex() { static std::mutex m; return m; }
template <class T> struct Cache {
    std::list<std::pair<std::shared_ptr<const Bytes>, T>> items;
    std::size_t bytes = 0;
    template <class F> T get(const std::shared_ptr<const Bytes>& key, F make) {
        for (auto it = items.begin(); it != items.end(); ++it) if (it->first == key) { items.splice(items.begin(), items, it); return items.front().second; }
        items.emplace_front(key, make(*key));
        bytes += key->size();
        while (items.size() > 1 && (items.size() > 64 || bytes > 128u << 20)) { bytes -= items.back().first->size(); items.pop_back(); }
        return items.front().second;
    }
};
}  // namespace
sk_sp<SkImage> image(const std::shared_ptr<const Bytes>& b) {
    if (!b || b->empty()) return nullptr;
    static auto* cache = new Cache<sk_sp<SkImage>>;
    std::lock_guard g(pictureMutex());
    return cache->get(b, [](const Bytes& k) -> sk_sp<SkImage> { auto c = codec(k); return c ? SkCodecs::DeferredImage(std::move(c)) : nullptr; });
}
bool drawSvg(SkCanvas& canvas, const std::shared_ptr<const Bytes>& b, const Rect& box) {
    static auto* cache = new Cache<sk_sp<SkSVGDOM>>;
    std::lock_guard g(pictureMutex());
    auto d = cache->get(b, [](const Bytes& k) { return isSvg(k) ? dom(k) : nullptr; });
    if (!d) return false;
    SkSize s = svgSize(*d);
    canvas.save();
    canvas.translate(SkScalar(box.x), SkScalar(box.y));
    canvas.scale(SkScalar(box.width) / s.width(), SkScalar(box.height) / s.height());
    canvas.clipRect(SkRect::MakeSize(s));
    d->setContainerSize(s);
    d->render(&canvas);
    canvas.restore();
    return true;
}
Result<Resource> decodeResource(Bytes b) {
    Resource r;
    if (b.empty()) return {{}, Err::noPicture};
    if (auto c = codec(b)) {
        SkISize s = c->dimensions();
        if (SkEncodedOriginSwapsWidthHeight(c->getOrigin())) s = {s.height(), s.width()};
        if (double(s.width()) * s.height() > 100e6) return {{}, Err::bitmapTooLarge};
        SkBitmap probe;                                       // a file that cannot be decoded is refused now, not when drawing
        auto info = c->getInfo().makeColorType(kN32_SkColorType).makeAlphaType(kPremul_SkAlphaType);
        if (!probe.tryAllocPixels(info)) return {{}, Err::memory};
        auto e = c->getPixels(info, probe.getPixels(), probe.rowBytes());
        if (e != SkCodec::kSuccess && e != SkCodec::kIncompleteInput) return {{}, Err::badFileType};
        double k = 0;
        switch (c->getEncodedFormat()) {
            case SkEncodedImageFormat::kPNG: r.mime = "image/png"; k = pngPixelsPerPoint(b); break;
            case SkEncodedImageFormat::kJPEG: r.mime = "image/jpeg"; break;
            case SkEncodedImageFormat::kGIF: r.mime = "image/gif"; break;
            default: r.mime = "image/webp"; break;
        }
        if (!(k > 0.05 && k < 50)) k = 1;
        r.width = s.width() / k;
        r.height = s.height() / k;
    } else if (isSvg(b)) {
        std::lock_guard g(pictureMutex());
        auto d = dom(b);
        if (!d) return {{}, Err::badFileType};
        SkSize s = svgSize(*d);
        r.mime = "image/svg+xml";
        r.width = s.width();
        r.height = s.height();
    } else return {{}, Err::badFileType};
    if (!(r.width > 0 && r.height > 0 && r.width < 1e6 && r.height < 1e6)) return {{}, Err::badFileType};
    r.bytes = std::make_shared<const Bytes>(std::move(b));
    return {std::move(r)};
}

// ---- picture adjustments --------------------------------------------------------------------------------

Rect adjustedBox(const SceneItem& i) { double g = i.adjust->blur * 1.5; return {i.box.x - g, i.box.y - g, i.box.width + 2 * g, i.box.height + 2 * g}; }
// A new PNG with the adjustments applied, for every output format. Cached.
std::shared_ptr<const Bytes> adjusted(const SceneItem& i) {
    struct Entry { std::shared_ptr<const Bytes> source; Adjust adjust; double width, height; std::shared_ptr<const Bytes> out; };
    static auto* cache = new std::list<Entry>;
    static std::mutex m;
    std::lock_guard g(m);
    for (auto it = cache->begin(); it != cache->end(); ++it)
        if (it->source == i.image && it->adjust == *i.adjust && it->width == i.box.width && it->height == i.box.height) { cache->splice(cache->begin(), *cache, it); return cache->front().out; }
    const Adjust& a = *i.adjust;
    bool vector = i.mime == "image/svg+xml";
    auto source = vector ? nullptr : image(i.image);
    Rect box = adjustedBox(i);
    double k = vector || !source ? 3 : std::max({1.0, source->width() / std::max(i.box.width, 1.0), source->height() / std::max(i.box.height, 1.0)});
    k = std::min({k, 8.0, std::sqrt(16e6 / std::max(1.0, box.width * box.height))});
    SkBitmap b;
    std::shared_ptr<const Bytes> out;
    if (b.tryAllocN32Pixels(std::max(1, int(std::lround(box.width * k))), std::max(1, int(std::lround(box.height * k))))) {
        SkCanvas c(b);
        c.clear(SK_ColorTRANSPARENT);
        c.scale(SkScalar(b.width() / box.width), SkScalar(b.height() / box.height));
        c.translate(SkScalar(-box.x), SkScalar(-box.y));
        SkColorMatrix cm;
        cm.setSaturation(SkScalar(1 + a.saturation));
        double f = a.contrast >= 0 ? 1 + a.contrast * 2 : 1 + a.contrast, t = (1 - f) / 2 + a.brightness;
        SkColorMatrix level(float(f), 0, 0, 0, float(t), 0, float(f), 0, 0, float(t), 0, 0, float(f), 0, float(t), 0, 0, 0, 1, 0);
        cm.postConcat(level);
        sk_sp<SkColorFilter> filter = SkColorFilters::Matrix(cm);
        if (a.tint) {                                              // grey, then multiplied by the colour
            SkColorMatrix grey, by;
            grey.setSaturation(0);
            by.setScale(float((*a.tint >> 16 & 255) / 255.0), float((*a.tint >> 8 & 255) / 255.0), float((*a.tint & 255) / 255.0));
            grey.postConcat(by);
            filter = SkColorFilters::Matrix(grey)->makeComposed(filter);
        }
        SkPaint p;
        p.setColorFilter(filter);
        if (a.blur > 0) p.setImageFilter(SkImageFilters::Blur(SkScalar(a.blur / 2), SkScalar(a.blur / 2), nullptr));
        c.saveLayer(nullptr, &p);
        SkRect r = SkRect::MakeXYWH(SkScalar(i.box.x), SkScalar(i.box.y), SkScalar(i.box.width), SkScalar(i.box.height));
        if (vector) drawSvg(c, i.image, i.box); else if (source) c.drawImageRect(source, r, SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
        c.restore();
        SkDynamicMemoryWStream s;
        if (SkPngEncoder::Encode(&s, b.pixmap(), {})) { auto d = s.detachAsData(); out = std::make_shared<const Bytes>(d->bytes(), d->bytes() + d->size()); }
    }
    cache->push_front({i.image, a, i.box.width, i.box.height, out});
    if (cache->size() > 32) cache->pop_back();
    return out;
}

// ---- paths and patterns --------------------------------------------------------------------------------

SkMatrix skMatrix(const Matrix& m) { return SkMatrix::MakeAll(SkScalar(m.a), SkScalar(m.c), SkScalar(m.tx), SkScalar(m.b), SkScalar(m.d), SkScalar(m.ty), 0, 0, 1); }
SkPath skPath(const std::vector<PathVerb>& v) {
    SkPathBuilder b;
    auto p = [](Point k) { return SkPoint::Make(SkScalar(k.x), SkScalar(k.y)); };
    for (const auto& k : v) switch (k.kind) {
        case PathVerb::move: b.moveTo(p(k.p)); break;
        case PathVerb::line: b.lineTo(p(k.p)); break;
        case PathVerb::cubic: b.cubicTo(p(k.c1), p(k.c2), p(k.p)); break;
        case PathVerb::close: b.close(); break;
    }
    return b.detach();
}
// One tile of a pattern as rectangles: full-width and full-height bars stay whole.
std::vector<Rect> patternRects(int pattern) {
    const std::uint8_t* bits = patternBits(pattern);
    std::vector<Rect> out;
    if (!bits) return out;
    bool used[8][8] = {};
    auto on = [&](int x, int y) { return (bits[y] & (0x80 >> x)) && !used[y][x]; };
    auto take = [&](int x, int y, int w, int h) { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) used[y + j][x + i] = true; out.push_back({double(x), double(y), double(w), double(h)}); };
    for (int x = 0; x < 8; ++x) { bool all = true; for (int y = 0; y < 8; ++y) all &= bool(bits[y] & (0x80 >> x)); if (all) { int w = 1; for (;x + w < 8; ++w) { bool more = true; for (int y = 0; y < 8; ++y) more &= bool(bits[y] & (0x80 >> (x + w))); if (!more) break; } take(x, 0, w, 8); x += w - 1; } }
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) {
        if (!on(x, y)) continue;
        int w = 1, h = 1;
        while (x + w < 8 && on(x + w, y)) ++w;
        for (bool more = true; more && y + h < 8;) { for (int i = 0; i < w; ++i) more &= on(x + i, y + h); if (more) ++h; }
        take(x, y, w, h);
    }
    return out;
}
static SkPath patternPath(int pattern, SkRect r) {
    SkPathBuilder b;
    int x0 = int(std::floor(r.left() / 8)), x1 = int(std::ceil(r.right() / 8)), y0 = int(std::floor(r.top() / 8)), y1 = int(std::ceil(r.bottom() / 8));
    for (const Rect& k : patternRects(pattern)) {
        bool wide = k.width == 8, tall = k.height == 8;
        for (int y = y0; y < (tall ? y0 + 1 : y1); ++y) for (int x = x0; x < (wide ? x0 + 1 : x1); ++x)
            b.addRect(SkRect::MakeXYWH(SkScalar(x * 8 + k.x), SkScalar(y * 8 + k.y), SkScalar(wide ? (x1 - x0) * 8 : k.width), SkScalar(tall ? (y1 - y0) * 8 : k.height)));
    }
    return b.detach();
}
static sk_sp<SkShader> patternShader(int pattern, SkColor fg, SkColor bg, const Matrix& item, double scale) {
    const std::uint8_t* bits = patternBits(pattern);
    SkBitmap m;
    m.allocN32Pixels(8, 8);
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) *m.getAddr32(x, y) = SkPreMultiplyColor(bits[y] & (0x80 >> x) ? fg : bg);
    m.setImmutable();
    SkMatrix local = skMatrix(invert(item));                 // the tile is anchored to the document, not to the object
    return m.asImage()->makeShader(SkTileMode::kRepeat, SkTileMode::kRepeat, scale >= 1 ? SkSamplingOptions(SkFilterMode::kNearest) : SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear), &local);
}

// ---- painting -------------------------------------------------------------------------------------------

namespace {
struct Painter {
    SkCanvas& c;
    const PaintOptions& o;

    sk_sp<SkShader> gradient(const Fill& f, SkRect b) {
        const Gradient& g = *f.gradient;
        std::vector<SkColor> colors;
        std::vector<SkScalar> at;
        for (const Stop& s : g.stops) { colors.push_back(color(stopColor(f, s), 1, o.adaptive)); at.push_back(SkScalar(s.at)); }
        if (g.radial) return SkGradientShader::MakeRadial(b.center(), std::max(0.01f, std::hypot(b.width(), b.height()) / 2), colors.data(), at.data(), int(at.size()), SkTileMode::kClamp);
        GradientLine l = gradientLine(g, {b.x(), b.y(), b.width(), b.height()});
        SkPoint p[2] = {{SkScalar(l.from.x), SkScalar(l.from.y)}, {SkScalar(l.to.x), SkScalar(l.to.y)}};
        return SkGradientShader::MakeLinear(p, colors.data(), at.data(), int(at.size()), SkTileMode::kClamp);
    }
    void style(SkPaint& s, const Line& l) {
        s.setStrokeWidth(SkScalar(o.screen ? std::max(l.width, 1 / o.scale) : l.width));
        s.setStrokeJoin(l.style && l.style->roundJoin ? SkPaint::kRound_Join : SkPaint::kMiter_Join);
        s.setStrokeMiter(4);
        if (!l.style) return;
        if (l.style->roundCap) s.setStrokeCap(SkPaint::kRound_Cap);
        std::vector<SkScalar> d(l.style->dash.begin(), l.style->dash.end());
        if (d.size() % 2) d.insert(d.end(), l.style->dash.begin(), l.style->dash.end());
        if (!d.empty()) s.setPathEffect(SkDashPathEffect::Make({d.data(), d.size()}, 0));
    }
    // Only the shadow is blurred. An image filter on the object would turn all of it into a bitmap in PDF.
    void shadow(const SceneItem& i) {
        const Shadow& s = *i.shadow;
        double sigma = s.blur / 2;
        SkPaint p;
        p.setAntiAlias(true);
        p.setColor(color(s.color, s.opacity, false));
        c.save();
        if (i.outside) c.clipPath(skPath(i.path).makeTransform(skMatrix(i.matrix)), SkClipOp::kDifference, true);
        c.translate(SkScalar(s.dx), SkScalar(s.dy));                  // on the page, however the object is turned
        c.concat(skMatrix(i.matrix));
        if (i.kind == SceneItem::Kind::text) {
            SkPaint layer;
            auto tint = SkColorFilters::Blend(p.getColor(), SkBlendMode::kSrcIn);
            auto flat = SkImageFilters::ColorFilter(tint, nullptr);
            layer.setImageFilter(sigma > 0 ? SkImageFilters::Blur(SkScalar(sigma), SkScalar(sigma), flat) : flat);
            c.saveLayer(nullptr, &layer);
            paintText(c, *i.text, i.box, false);
            c.restore();
        } else {
            if (sigma > 0) p.setMaskFilter(SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, SkScalar(sigma)));
            if (!i.fill && i.line) { p.setStyle(SkPaint::kStroke_Style); style(p, *i.line); }
            c.drawPath(skPath(i.path), p);
        }
        c.restore();
    }

    // Fills shape (in item space, the canvas already transformed) with a pattern and colour.
    void fill(const SkPath& shape, int pattern, std::int32_t rgb, double opacity, const Matrix& m, const Fill* effects = nullptr) {
        SkPaint p;
        p.setAntiAlias(true);
        if (pattern == 3 && effects && effects->gradient) { p.setShader(gradient(*effects, shape.computeTightBounds())); p.setAlphaf(float(std::clamp(opacity, 0.0, 1.0))); c.drawPath(shape, p); return; }
        if (pattern == 1) return;
        SkColor paper = color(0xFFFFFF, opacity, o.adaptive), ink = color(rgb, opacity, o.adaptive);
        if (pattern == 2) { p.setColor(paper); c.drawPath(shape, p); return; }
        if (pattern == 3 || !patternBits(pattern)) { p.setColor(ink); c.drawPath(shape, p); return; }
        if (!o.vectorPatterns) { p.setShader(patternShader(pattern, ink, paper, m, o.scale)); c.drawPath(shape, p); return; }
        p.setColor(paper);
        c.drawPath(shape, p);
        c.save();
        c.clipPath(shape, true);
        c.concat(skMatrix(invert(m)));
        p.setColor(ink);
        c.drawPath(patternPath(pattern, skMatrix(m).mapRect(shape.getBounds())), p);
        c.restore();
    }
    void path(const SceneItem& i) {
        SkPath p = skPath(i.path);
        if (i.fill) fill(p, i.fill->pattern, i.fill->color, i.fill->opacity, i.matrix, &*i.fill);
        if (!i.line || i.line->width <= 0) return;
        SkPaint s;
        s.setAntiAlias(true);
        s.setStyle(SkPaint::kStroke_Style);
        style(s, *i.line);
        int pattern = i.line->pattern;
        if (pattern == 2 || pattern == 3 || !patternBits(pattern)) { s.setColor(color(pattern == 2 ? 0xFFFFFF : i.line->color, i.line->opacity, o.adaptive)); c.drawPath(p, s); return; }
        fill(skpathutils::FillPathWithPaint(p, s), pattern, i.line->color, i.line->opacity, i.matrix);
    }
    void item(const SceneItem& i) {
        if (i.shadow) { shadow(i); return; }
        c.save();
        c.concat(skMatrix(i.matrix));
        SkRect box = SkRect::MakeXYWH(SkScalar(i.box.x), SkScalar(i.box.y), SkScalar(i.box.width), SkScalar(i.box.height));
        if (i.clipToBox) { if (i.kind == SceneItem::Kind::image) c.clipPath(skPath(i.path), true); else c.clipRect(box, true); }
        if (i.kind == SceneItem::Kind::path) path(i);
        else if (i.kind == SceneItem::Kind::text) paintText(c, *i.text, i.box, o.adaptive);
        else if (i.adjust) { Rect b = adjustedBox(i); if (auto k = image(adjusted(i))) c.drawImageRect(k, SkRect::MakeXYWH(SkScalar(b.x), SkScalar(b.y), SkScalar(b.width), SkScalar(b.height)), SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear)); }
        else if (i.mime == "image/svg+xml") drawSvg(c, i.image, i.box);
        else if (auto k = image(i.image)) c.drawImageRect(k, box, SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
        c.restore();
    }
};
}  // namespace

void paint(SkCanvas& c, const Scene& s, const PaintOptions& o) {
    Painter p{c, o};
    SkRect clip = c.getLocalClipBounds();
    for (const auto& i : s.items) {
        if (i.kind == SceneItem::Kind::path && !clip.isEmpty()) {       // cheap culling; text and pictures cull themselves
            Rect b = pathBounds(i.path, i.matrix);
            double g = i.line ? i.line->width * 2 + 2 : 1;
            if (i.shadow) g += i.shadow->blur * 1.5 + std::max(std::fabs(i.shadow->dx), std::fabs(i.shadow->dy));
            if (b.right() + g < clip.left() || b.x - g > clip.right() || b.bottom() + g < clip.top() || b.y - g > clip.bottom()) continue;
        }
        p.item(i);
    }
}

static SkImageInfo info(int w, int h) { return SkImageInfo::Make(w, h, kBGRA_8888_SkColorType, kPremul_SkAlphaType, SkColorSpace::MakeSRGB()); }
Err raster(const Scene& s, double scale, CanvasAppearance a, void* pixels, int w, int h, std::size_t row) {
    auto c = SkCanvas::MakeRasterDirect(info(w, h), pixels, row);
    if (!c) return Err::memory;
    c->clear(SK_ColorTRANSPARENT);
    c->scale(SkScalar(scale), SkScalar(scale));
    c->translate(SkScalar(-s.area.x), SkScalar(-s.area.y));
    paint(*c, s, {scale, false, a == CanvasAppearance::adaptive, false});
    return Err::ok;
}
static Bytes bytesOf(SkDynamicMemoryWStream& s) { auto d = s.detachAsData(); return {d->bytes(), d->bytes() + d->size()}; }

static Result<Bytes> encodeRaster(const Scene& s, Format f, const ExportOptions& o, const Bytes* document, bool blackAndWhite, bool adaptive = false) {
    int w = std::max(1, int(std::ceil(s.area.width * o.scale - 1e-6))), h = std::max(1, int(std::ceil(s.area.height * o.scale - 1e-6)));
    if (double(w) * h > 100e6) return {{}, Err::bitmapTooLarge};
    SkBitmap b;
    if (!b.tryAllocPixels(info(w, h))) return {{}, Err::memory};
    if (Err e = raster(s, o.scale, adaptive ? CanvasAppearance::adaptive : CanvasAppearance::paper, b.getPixels(), w, h, b.rowBytes()); e != Err::ok) return {{}, e};
    std::optional<std::int32_t> back = o.background;
    if (!back && f == Format::jpeg) back = 0xFFFFFF;
    if (back) {
        SkBitmap k;
        if (!k.tryAllocPixels(info(w, h))) return {{}, Err::memory};
        SkCanvas c(k);
        c.clear(color(*back, 1, false));
        c.drawImage(b.asImage(), 0, 0);
        b = k;
    }
    if (blackAndWhite) for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        std::uint32_t* p = b.getAddr32(x, y);
        std::uint32_t v = *p;
        *p = ((v & 255) * 11 + (v >> 8 & 255) * 59 + (v >> 16 & 255) * 30) / 100 >= 128 ? 0xFFFFFFFF : 0xFF000000;
    }
    SkDynamicMemoryWStream out;
    if (f == Format::jpeg) {
        SkJpegEncoder::Options k;
        k.fQuality = std::clamp(o.jpegQuality, 1, 100);
        if (!SkJpegEncoder::Encode(&out, b.pixmap(), k)) return {{}, Err::memory};
        return {bytesOf(out)};
    }
    if (!SkPngEncoder::Encode(&out, b.pixmap(), {})) return {{}, Err::memory};
    return {pngWithChunks(bytesOf(out), o.scale, o.embedDocument ? document : nullptr)};
}
Result<Bytes> encode(const Scene& s, Format f, const ExportOptions& o, const Bytes* document) {
    if (f == Format::pdf) return pdf(std::span(&s, 1), s.area.width, s.area.height);
    if (f == Format::svg) return {svg(s, o, document)};
    return encodeRaster(s, f, o, document, false);
}
Result<Bytes> encodeAdaptive(const Scene& s, const ExportOptions& o, const Bytes* document) { return encodeRaster(s, Format::png, o, document, false, true); }
Result<Bytes> encodePixels(const void* bgra, int w, int h, std::size_t row, double scale) {
    SkDynamicMemoryWStream out;
    if (!SkPngEncoder::Encode(&out, SkPixmap(info(w, h), bgra, row), {})) return {{}, Err::memory};
    return {pngWithChunks(bytesOf(out), scale, nullptr)};
}
Pixels pixels(const Bytes& b) {
    Pixels p;
    auto c = codec(b);
    if (!c) return p;
    p.width = c->dimensions().width();
    p.height = c->dimensions().height();
    p.bgra.resize(std::size_t(p.width) * std::size_t(p.height) * 4);
    if (c->getPixels(info(p.width, p.height), p.bgra.data(), std::size_t(p.width) * 4) != SkCodec::kSuccess) return {};
    return p;
}
Result<Bytes> pdf(std::span<const Scene> pages, double w, double h, Point at) {
    SkDynamicMemoryWStream out;
    SkPDF::Metadata m = SkPDF::JPEG::MetadataWithCallbacks();
    m.fCreator = "4D Draw";
    m.fProducer = SkString((std::string("4D Draw ") + kVersion).c_str());
    auto d = SkPDF::MakeDocument(&out, m);
    if (!d) return {{}, Err::memory};
    for (const Scene& s : pages) {
        SkCanvas* c = d->beginPage(SkScalar(w), SkScalar(h));
        c->translate(SkScalar(at.x), SkScalar(at.y));
        c->clipRect(SkRect::MakeWH(SkScalar(s.area.width), SkScalar(s.area.height)));
        c->translate(SkScalar(-s.area.x), SkScalar(-s.area.y));
        paint(*c, s, {1, false, false, true});
        d->endPage();
    }
    d->close();
    return {bytesOf(out)};
}

// ---- the core's services ----------------------------------------------------------------------------------

namespace {
class SkiaServices final : public Services {
    TextEngine& text() override { return textEngine(); }
    Result<Bytes> encode(const Scene& s, const std::string& f, const EncodeOptions& o, const Bytes* document) override {
        ExportOptions e{o.scale, o.quality, o.background, o.embed, o.textAsPaths};
        if (f == "png" || f == "jpeg") return encodeRaster(s, f == "png" ? Format::png : Format::jpeg, e, document, o.blackAndWhite);
        if (f == "pdf") return render::encode(s, Format::pdf, e, nullptr);
        if (f == "svg") return render::encode(s, Format::svg, e, document);
        return {{}, Err::badFileType};
    }
    Result<Bytes> pdf(std::span<const Scene> pages, double w, double h) override { return render::pdf(pages, w, h); }
    Result<Resource> decode(Bytes b) override { return decodeResource(std::move(b)); }
    Result<Bytes> embedded(const Bytes& b) override { return embeddedDocument(b); }
    std::vector<Object> svgObjects(const Bytes& b) override { return render::svgObjects(b); }
    Result<std::vector<Point>> pdfPages(const Bytes& b, const std::string& p) override { return render::pdfPages(b, p); }
    Result<PdfPicture> pdfPage(const Bytes& b, const std::string& p, int page, double dpi, double most) override { return render::pdfPage(b, p, page, dpi, most); }
    std::vector<std::string> families() override { return render::families(); }
    bool installed(const std::string& f) override { return render::installed(f); }
};
}  // namespace
#if !defined(_WIN32)
bool setIcuData(const void*) { return true; }                // ICU data is inside the static library
static void loadIcu() {}
#else
void loadIcu();
#endif
void install() {
    static const bool once = [] { loadIcu(); setServices(new SkiaServices); return true; }();
    (void)once;
}

}  // namespace dr::render
