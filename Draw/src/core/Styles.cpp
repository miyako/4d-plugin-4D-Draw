#include "Styles.h"
#include "Geometry.h"
#include "Internal.h"
#include "Text.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace dr {

constexpr std::int32_t kInk = 0x1F2933, kWhite = 0xFFFFFF, kBlueprint = 0x1B4B82;

const std::vector<Palette>& palettes() {
    static const std::vector<Palette> v{
        {"ocean", {0x0B5CAD, 0x0E7068, 0x155E75, 0x3B4CB8, 0x1E3A5F, 0x7DD3FC, 0x99F6E4, 0xC7D2FE}},
        {"forest", {0x2F6B3A, 0x4D6B1F, 0x1F5F54, 0x6B5B2A, 0x374B2E, 0xBBE5B3, 0xE3E8A4, 0xF2DDB0}},
        {"sunset", {0xB4371F, 0xA8480A, 0x9D2F5B, 0x7A2E6E, 0x5B2333, 0xFFC9A3, 0xFFE08A, 0xF9BFD0}},
        {"berry", {0x8E2A7B, 0x5E35A8, 0xA82255, 0x3F3D9E, 0x4A1F4F, 0xE9C3F0, 0xF8BFD4, 0xCFCBFA}},
        {"slate", {0x3C4F65, 0x546173, 0x2B3A4A, 0x5B5F6B, 0x1F2A36, 0xCBD5E1, 0xE2E8F0, 0xD9DDE3}},
        {"pastel", {0xA9D3F5, 0xB8E6C4, 0xFBE3A1, 0xF9C6C0, 0xD9C8F3, 0xA8E3E0, 0xFAD4B0, 0xDCE1E8}}};
    return v;
}
const std::vector<const char*>& styleNames() { static const std::vector<const char*> v{"classic", "flat", "card", "outline", "glass", "blueprint"}; return v; }
bool knownStyle(const StyleChoice& c) {
    auto named = [](const std::string& n) { return [&n](const auto& p) { return n == p.name; }; };
    return std::any_of(styleNames().begin(), styleNames().end(), [&](const char* n) { return c.style == n; }) && c.color >= 1 && c.color <= 8 &&
           (c.palette.empty() || std::any_of(palettes().begin(), palettes().end(), named(c.palette)));
}

static double luminance(std::int32_t c) {
    auto f = [&](int b) { double v = (c >> b & 255) / 255.0; return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * f(16) + 0.7152 * f(8) + 0.0722 * f(0);
}
double contrast(std::int32_t a, std::int32_t b) { double x = luminance(a), y = luminance(b); return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05); }
static std::int32_t mix(std::int32_t a, std::int32_t b, double t) {
    std::int32_t out = 0;
    for (int k = 16; k >= 0; k -= 8) out |= std::int32_t(std::lround((a >> k & 255) * (1 - t) + (b >> k & 255) * t)) << k;
    return out;
}
double worstContrast(const Fill& f, std::int32_t text) {
    auto on = [&](std::int32_t c) { return contrast(mix(kWhite, c, f.opacity), text); };
    if (f.pattern != 3 || !f.gradient) return on(f.pattern == 3 ? f.color : kWhite);
    double worst = 21;
    for (const Stop& s : f.gradient->stops) worst = std::min(worst, on(stopColor(f, s)));
    return worst;
}
std::int32_t readableOn(const Fill& f) { return worstContrast(f, kWhite) >= worstContrast(f, kInk) ? kWhite : kInk; }

static bool colorful(std::int32_t c) { int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255; return std::max({r, g, b}) - std::min({r, g, b}) > 24; }
// The colour an object already has: of its line in an outline, otherwise of its fill.
static std::int32_t ownColor(const Object& o) {
    const Fill* f = fillOf(o);
    const Line* l = lineOf(o);
    if (l && l->pattern == 3 && l->width > 0 && colorful(l->color)) return l->color;
    if (f && f->pattern == 3) return f->color;
    if (!f && l && l->pattern == 3 && l->color != 0) return l->color;
    return palettes()[0].colors[0];
}

void applyStyle(Document& d, const std::vector<ObjectId>& ids, const StyleChoice& choice) {
    using namespace detail;
    const std::string& s = choice.style;
    bool classic = s == "classic", flat = s == "flat", card = s == "card", outlined = s == "outline", glass = s == "glass", blueprint = s == "blueprint";
    std::optional<std::int32_t> color;
    for (const Palette& p : palettes()) if (choice.palette == p.name) color = p.colors[std::size_t(choice.color - 1)];
    static const auto cardGradient = std::make_shared<const Gradient>(Gradient{false, 270, {{0, {}, 0.1}, {1, {}, -0.1}}});
    static const auto glassGradient = std::make_shared<const Gradient>(Gradient{false, 270, {{0, {}, 0.45}, {1, {}, 0}}});
    static const auto soft = std::make_shared<const Shadow>(Shadow{0, 3, 10, 0.25, 0x102A43});
    static const auto round = std::make_shared<const LineStyle>(LineStyle{{}, true, true});
    std::vector<ObjectId> texts;
    for (ObjectId id : ids) {
        ObjectPtr p = d.find(id);
        if (!p) continue;
        if (p->type == ObjectType::text) { texts.push_back(id); continue; }
        Object o = *p;
        auto free = [&](int attribute) { return !locked(d, id, attribute); };
        std::int32_t c = color ? *color : ownColor(o);
        Fill* f = fillOf(o);
        Line* l = lineOf(o);
        if (f) {
            Fill n = *f;
            n.gradient = card ? cardGradient : glass ? glassGradient : nullptr;
            n.opacity = glass ? 0.4 : 1;
            n.color = blueprint ? kBlueprint : outlined ? mix(kWhite, c, 0.12) : c;
            n.pattern = 3;
            if (classic && !color) { n.pattern = f->pattern; n.color = f->color; }
            if (free(12)) f->pattern = n.pattern;
            if (free(13)) { f->color = n.color; f->opacity = n.opacity; f->gradient = n.gradient; }
        }
        if (l) {
            Line n = *l;
            n.style = nullptr;
            n.opacity = 1;
            n.pattern = 3;
            bool wedge = o.type == ObjectType::arc;
            if (!f) { n.color = classic ? 0 : blueprint ? kBlueprint : c; n.width = classic ? 1 : 1.5; if (!classic) n.style = round; }   // a line on the page
            else if (classic) { n.color = 0; n.width = 1; }
            else if (flat || card) { n.pattern = wedge ? 3 : 1; n.color = wedge ? kWhite : l->color; n.width = wedge ? 1.5 : l->width; if (!wedge) n.color = 0; }
            else if (outlined) { n.color = c; n.width = 1.5; n.style = round; }
            else { n.color = kWhite; n.width = 1; n.style = round; }
            if (free(14)) l->pattern = n.pattern;
            if (free(15)) { l->color = n.color; l->opacity = n.opacity; l->style = n.style; }
            if (free(16)) l->width = n.width;
        }
        if (auto* r = std::get_if<Rectangle>(&o.shape)) if (free(24)) r->cornerRadius = classic || blueprint ? 0 : flat ? 6 : 9;
        if (free(25)) {
            o.shadow = card && o.type != ObjectType::line ? soft : nullptr;
            if (auto* k = std::get_if<Picture>(&o.shape)) k->cornerRadius = classic || blueprint ? 0 : 9;
        }
        put(d, std::move(o));
    }
    if (texts.empty()) return;
    // What lies under each text, from the back to the front.
    struct Under { ObjectPtr object; Rect box; };
    std::vector<Under> all;
    std::map<ObjectId, std::size_t> place;
    for (const auto& top : d.state().objects) if (!top->hidden) for (ObjectId id : leaves(d, {top->id})) {
        ObjectPtr o = d.find(id);
        place[id] = all.size();
        const Fill* f = fillOf(*o);
        if (!o->hidden && f && f->pattern != 1 && f->opacity > 0.2) all.push_back({o, boundary(*o)});
    }
    for (ObjectId id : texts) {
        if (locked(d, id, 13)) continue;
        Object o = object(d, id);
        Rect b = boundary(o);
        Point m = b.center();
        std::int32_t c = classic ? 0 : blueprint ? kBlueprint : kInk;
        for (std::size_t i = place.count(id) ? place[id] : all.size(); i-- > 0;) {
            const Under& u = all[i];
            if (m.x < u.box.x || m.x > u.box.right() || m.y < u.box.y || m.y > u.box.bottom() || !hitTest(*u.object, m, 0)) continue;
            c = readableOn(*fillOf(*u.object));
            if (classic && c == kInk) c = 0;
            break;
        }
        Text& t = std::get<Text>(o.shape);
        t.style.color = c;
        for (Run& r : t.runs) r.style.color = c;
        if (!locked(d, id, 25)) o.shadow = nullptr;
        put(d, std::move(o));
    }
}

}  // namespace dr
