#include "Geometry.h"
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
    void segment(const Object& o, const Matrix& m, const Segment& s) {
        Point a = s.from, b = s.to;
        double len = std::hypot(b.x - a.x, b.y - a.y), w = s.line.width, size = std::max(6.0, w * 4);
        if (len <= 0 || s.endmarks.at == EndmarkAt::none || s.line.pattern == 1) { path(o, m, {{PathVerb::move, a, {}, {}}, {PathVerb::line, b, {}, {}}}, {}, s.line); return; }
        double dx = (b.x - a.x) / len, dy = (b.y - a.y) / len;
        bool atStart = int(s.endmarks.at) & 1, atEnd = int(s.endmarks.at) & 2, arrow = s.endmarks.kind == EndmarkKind::arrow;
        double cut = arrow ? std::min(size * 0.8, len / 2) : 0;
        Point from{a.x + (atStart ? dx * cut : 0), a.y + (atStart ? dy * cut : 0)}, to{b.x - (atEnd ? dx * cut : 0), b.y - (atEnd ? dy * cut : 0)};
        path(o, m, {{PathVerb::move, from, {}, {}}, {PathVerb::line, to, {}, {}}}, {}, s.line);
        auto mark = [&](Point tip, double ux, double uy) {        // u points out of the line
            double h = arrow ? size * 0.4 : size / 2;
            if (arrow) path(o, m, {{PathVerb::move, tip, {}, {}}, {PathVerb::line, {tip.x - ux * size - uy * h, tip.y - uy * size + ux * h}, {}, {}},
                                   {PathVerb::line, {tip.x - ux * size + uy * h, tip.y - uy * size - ux * h}, {}, {}}, {PathVerb::close, {}, {}, {}}}, Fill{s.line.pattern, s.line.color, s.line.opacity}, {});
            else path(o, m, {{PathVerb::move, {tip.x - uy * h, tip.y + ux * h}, {}, {}}, {PathVerb::line, {tip.x + uy * h, tip.y - ux * h}, {}, {}}}, {}, s.line);
        };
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
        double w = it->second.width, h = it->second.height;
        if (p.display == Picture::Display::scaled) scene.items.push_back(std::move(i));
        else {                                                    // its own size, clipped to the frame
            i.path = rectanglePath(o.frame, 0);
            i.clipToBox = true;
            i.box.width = w;
            i.box.height = h;
            if (p.display == Picture::Display::truncatedCentered) { i.box.x += (o.frame.width - w) / 2; i.box.y += (o.frame.height - h) / 2; }
            scene.items.push_back(std::move(i));
        }
    }
    void object(const Object& o, const std::unordered_set<ObjectId>* only) {
        if (o.hidden) return;
        if (only && only->count(o.id)) only = nullptr;
        if (auto* g = std::get_if<Group>(&o.shape)) { for (const auto& c : g->children) object(*c, only); return; }
        if (only) return;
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
            path(o, m, outlinePath(o), f ? std::optional<Fill>(*f) : std::nullopt, l ? std::optional<Line>(*l) : std::nullopt);
        }
    }
};

}  // namespace

Scene buildScene(const Snapshot& s, TextEngine&, Layer layer, const std::vector<ObjectId>& only) {
    Scene scene;
    scene.area = {0, 0, s.settings.width, s.settings.height};
    Builder b{s, scene};
    std::unordered_set<ObjectId> set(only.begin(), only.end());
    for (const auto& o : s.objects)
        if (layer == Layer::all || o->background == (layer == Layer::background)) b.object(*o, only.empty() ? nullptr : &set);
    return scene;
}

}  // namespace dr
