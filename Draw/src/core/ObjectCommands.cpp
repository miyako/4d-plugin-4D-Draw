// Object Creation, Object Manipulation and the calculations of Utilities.
#include "Internal.h"
#include <algorithm>
#include <cmath>

namespace dr {

using namespace detail;
namespace {

struct Corners { double x1, y1, x2, y2; };
Corners corners(Ctx& c, std::size_t first, std::int32_t mode) {     // two points; relative: the second from the first
    double a = c.d(first), b = c.d(first + 1), e = c.d(first + 2), f = c.d(first + 3);
    return {c.x(a), c.y(b), c.x(mode ? a + e : e), c.y(mode ? b + f : f)};
}
Rect frameOf(const Corners& k) { return {std::min(k.x1, k.x2), std::min(k.y1, k.y2), std::fabs(k.x2 - k.x1), std::fabs(k.y2 - k.y1)}; }
void create(Ctx& c, Object o) {
    applyDefaults(c.set().defaults, o);
    c.edit([&](Document& d) {
        require(d.state().objects.size() < kMaxObjects, Err::tooManyObjects);
        c.result({d.add(std::move(o))});
    });
}
std::int32_t mode(Ctx& c, std::size_t i) { std::int32_t m = c.i(i); require(m == 0 || m == 1, Err::outOfRange); return m; }

void drawArc(Ctx& c) {
    c.result({0});
    c.open();
    std::int32_t s = c.i(1), l = c.i(2);
    require(s >= 0 && s < 360 && l >= 1 && l < 360, Err::badAngle);
    double rx = c.d(3) * c.unit(), ry = c.d(4) * c.unit(), x = c.x(c.d(5)), y = c.y(c.d(6));
    require(rx > 0 && ry > 0 && rx < 1e6 && ry < 1e6, Err::badObjectSize);
    Object o;
    o.type = ObjectType::arc;
    o.frame = {x - rx, y - ry, 2 * rx, 2 * ry};
    o.shape = Arc{{}, {}, double(s), double(l)};
    create(c, std::move(o));
}
void drawLine(Ctx& c) {
    c.result({0});
    c.open();
    Corners k = corners(c, 1, mode(c, 5));
    Object o;
    o.type = ObjectType::line;
    o.frame = frameOf(k);
    o.shape = Segment{{}, {k.x1, k.y1}, {k.x2, k.y2}, {}};
    create(c, std::move(o));
}
void drawBox(Ctx& c, bool oval) {
    c.result({0});
    c.open();
    std::int32_t m = mode(c, 5);
    double round = oval ? 0 : c.d(6);
    require(round >= 0 && round * c.unit() < 1e6, Err::badCorner);
    Object o;
    o.frame = frameOf(corners(c, 1, m));
    require(o.frame.width > 0 && o.frame.height > 0, Err::badObjectSize);
    o.type = oval ? ObjectType::oval : ObjectType::rectangle;
    if (oval) o.shape = Oval{}; else o.shape = Rectangle{{}, {}, round * c.unit()};
    create(c, std::move(o));
}
void drawOval(Ctx& c) { drawBox(c, true); }
void drawRectangle(Ctx& c) { drawBox(c, false); }
void drawText(Ctx& c) {
    c.result({0});
    c.open();
    std::u16string text = plainText(toUtf16(c.s(5)));
    require(!text.empty(), Err::emptyText);
    std::int32_t frame = c.i(6), up = c.i(7);
    require(frame >= 0 && frame <= 1 && up >= 0 && up <= 1, Err::outOfRange);
    Object o;
    o.type = ObjectType::text;
    o.frame = frameOf(corners(c, 1, 0));
    Text t;
    t.content = std::move(text);
    o.shape = std::move(t);
    applyDefaults(c.set().defaults, o);
    auto& k = std::get<Text>(o.shape);
    k.fixedFrame = frame == 1;
    k.expandUp = up == 1;
    if (o.frame.width <= 0) {                                 // no width: as wide as its longest line
        double w = 1;
        for (const auto& l : services().text().lines(k, 1e6)) w = std::max(w, l.width);
        o.frame.width = std::ceil(w * 4) / 4 + 0.25;
    }
    layout(o, false);
    c.edit([&](Document& d) {
        require(d.state().objects.size() < kMaxObjects, Err::tooManyObjects);
        c.result({d.add(std::move(o))});
    });
}

// ---- polygons ---------------------------------------------------------------------------------------

void startPolygon(Ctx& c) { c.open(); c.area->pendingPolygon.emplace(); }
void polygonLine(Ctx& c) {
    c.open();
    auto& p = c.area->pendingPolygon;
    require(p.has_value(), Err::noStartPoint);
    std::int32_t m = mode(c, 3);
    double x = c.d(1), y = c.d(2);
    if (m && !p->empty()) { x += c.fromX(p->back().x); y += c.fromY(p->back().y); }
    p->push_back({c.x(x), c.y(y), false});
}
void polygonCurve(Ctx& c) {
    c.open();
    auto& p = c.area->pendingPolygon;
    require(p.has_value() && !p->empty(), Err::noStartPoint);
    std::int32_t m = mode(c, 7);
    double ox = m ? c.fromX(p->back().x) : 0, oy = m ? c.fromY(p->back().y) : 0;
    Vertex v[3];
    for (int i = 0; i < 3; ++i) v[i] = {c.x(ox + c.d(std::size_t(1 + 2 * i))), c.y(oy + c.d(std::size_t(2 + 2 * i))), i < 2};
    p->insert(p->end(), v, v + 3);
}
void endPolygon(Ctx& c) {
    c.result({0});
    c.open();
    require(c.area->pendingPolygon.has_value(), Err::noStartPoint);
    Polygon p;
    p.vertices = std::move(*c.area->pendingPolygon);
    c.area->pendingPolygon.reset();
    require(p.vertices.size() >= 3, Err::fewVertices);
    // Ending on the first vertex closes the polygon (rounding of relative steps is allowed for).
    const Vertex &a = p.vertices.front(), &b = p.vertices.back();
    if (p.vertices.size() > 3 && std::hypot(a.x - b.x, a.y - b.y) < 1e-6) { p.closed = true; p.vertices.pop_back(); }
    Object o;
    o.type = ObjectType::polygon;
    o.frame = vertexBounds(p.vertices);
    o.shape = std::move(p);
    create(c, std::move(o));
}

// ---- pictures ----------------------------------------------------------------------------------------

Resource rendered(const Document& d, const std::vector<const Snapshot*>& layers, const std::vector<Ids>& ids, Rect area, std::int32_t dpi, std::int32_t option) {
    double scale = dpi / 72.0;
    require(std::ceil(area.width * scale) * std::ceil(area.height * scale) <= 100e6, Err::bitmapTooLarge);
    Scene all;
    all.area = area;
    for (std::size_t i = 0; i < layers.size(); ++i) {
        Scene s = buildScene(*layers[i], services().text(), Layer::all, ids[i]);
        all.items.insert(all.items.end(), s.items.begin(), s.items.end());
    }
    (void)d;
    EncodeOptions e;
    e.scale = scale;
    e.embed = false;
    e.blackAndWhite = option == 0;
    if (option != 1) e.background = 0xFFFFFF;
    Resource r = take(services().decode(take(services().encode(all, "png", e, nullptr))));
    r.width = area.width;
    r.height = area.height;
    return r;
}
void objectsToBitmap(Ctx& c) {
    c.result({0});
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t option = c.i(2);
    require(option >= 0 && option <= 2, Err::outOfRange);
    Document& d = c.doc();
    Rect area;
    std::size_t top = 0;
    bool first = true, background = true;
    for (ObjectId id : ids) {
        ObjectPtr o = d.find(id);
        Rect b = inkBounds(*o);
        area = first ? b : unite(area, b);
        first = false;
        top = std::max(top, d.indexOf(id));
        background &= d.find(d.topLevel(id))->background;
    }
    Resource r = rendered(d, {&d.state()}, {ids}, area, c.area->options.bitmapDpi, option);
    c.edit([&](Document& doc) {
        ObjectId id = addPicture(doc, std::move(r), {area.x, area.y});
        Object o = object(doc, id);
        o.frame = area;
        o.background = background;
        std::size_t below = 0;
        for (ObjectId k : ids) if (doc.topLevel(k) == k && doc.indexOf(k) <= top) ++below;
        for (ObjectId k : ids) check(doc.remove(k));
        check(doc.remove(id));
        doc.insert(std::make_shared<const Object>(std::move(o)), top + 1 - std::min(below, top + 1));
        if (!background) doc.select({id});
        c.result({id});
    });
}
void addToBitmap(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    ObjectId target = c.i(2);
    ObjectPtr p = c.doc().find(target);
    require(p != nullptr, Err::badObject);
    require(std::holds_alternative<Picture>(p->shape), Err::wrongType);
    ids.erase(std::remove(ids.begin(), ids.end(), target), ids.end());
    require(!ids.empty(), Err::badScope);
    Document& d = c.doc();
    Rect area = boundary(*p);
    for (ObjectId id : ids) area = unite(area, inkBounds(*d.find(id)));
    Resource r = rendered(d, {&d.state(), &d.state()}, {{target}, ids}, area, c.area->options.bitmapDpi, 1);
    c.edit([&](Document& doc) {
        Object o = object(doc, target);
        o.frame = area;
        o.rotation = 0;
        o.flipH = o.flipV = false;
        Picture k;
        k.resource = doc.addResource(std::move(r));
        o.shape = std::move(k);
        for (ObjectId id : ids) check(doc.remove(id));
        put(doc, std::move(o));
    });
}
void placePicture(Ctx& c) {
    c.result({});
    c.open();
    std::int32_t where = c.i(2);
    Bytes bytes = c.picture(1).bytes;
    require(!bytes.empty(), Err::noPicture);
    Resource r = take(services().decode(std::move(bytes)));
    require(where >= 0 && where <= 2, Err::outOfRange);
    Point at = c.set().origin;
    if (where < 2) {
        const Area& a = *c.area;
        Point view = a.viewWidth > 0 ? Point{a.scroll.x + a.viewWidth * 50 / a.zoom, a.scroll.y + a.viewHeight * 50 / a.zoom} : Point{c.set().width / 2, c.set().height / 2};
        Point m = where == 0 && a.lastClick ? *a.lastClick : view;
        at = {m.x - r.width / 2, m.y - r.height / 2};
    }
    c.edit([&](Document& d) { ObjectId id = addPicture(d, std::move(r), at); d.select({id}); });
}

// ---- manipulation --------------------------------------------------------------------------------------

template <class F> void each(Ctx& c, const Ids& ids, int lock, F f) {     // skips locked objects; 38 when all are
    bool any = false;
    c.edit([&](Document& d) {
        for (ObjectId id : ids) {
            if (locked(d, id, lock)) continue;
            Object o = object(d, id);
            f(d, o);
            put(d, std::move(o));
            any = true;
        }
        require(any, Err::allLocked);
    });
}
void alignObjects(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1), h = c.i(2), v = c.i(3);
    require(scope == -1 || scope == 0, Err::badScope);
    Ids ids = c.scope(scope);
    require(h >= 0 && h <= 3 && v >= 0 && v <= 3, Err::badAlignment);
    c.edit([&](Document& d) { align(d, ids, h, v); });
}
void count(Ctx& c) {
    c.result({0});
    c.open();
    std::int32_t scope = c.i(1);
    auto r = c.doc().children(scope);
    if (r.error == Err::wrongType) { c.result({1}); return; }
    if (r.error == Err::noSelection || r.error == Err::emptyDocument || r.error == Err::noForeground || r.error == Err::noBackground) return;
    check(r.error);
    c.result({std::int32_t(r.value.size())});
}
void remove(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    c.edit([&](Document& d) { removeObjects(d, ids); });
    currentEdit(*c.area);
}
void groupObjects(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1);
    require(scope == -1 || scope == 0, Err::badScope);
    auto ids = c.doc().resolve(scope);
    if (ids.error == Err::noSelection || ids.error == Err::emptyDocument) fail(Err::fewObjects);
    c.edit([&](Document& d) { group(d, ids.value); });
}
void ungroupObjects(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t level = c.i(2);
    require(level == -1 || (level >= 1 && level <= 64), Err::badUngroupLevel);
    c.edit([&](Document& d) { require(ungroup(d, ids, level), Err::groupsLocked); });
}
void hide(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t m = mode(c, 2);
    c.edit([&](Document& d) {
        bool any = false;
        for (ObjectId id : ids) {
            Object o = object(d, id);
            if (o.hidden == (m == 1)) continue;
            o.hidden = m == 1;
            put(d, std::move(o));
            any = true;
        }
        require(any, m ? Err::noVisible : Err::noInvisible);
    });
}
void move(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t m = mode(c, 4);
    Rect u = unionBounds(c.doc(), ids);
    double dx = m ? c.d(2) * c.unit() : c.x(c.d(2)) - u.x, dy = m ? c.d(3) * c.unit() : c.y(c.d(3)) - u.y;
    require(std::isfinite(dx) && std::isfinite(dy), Err::outOfRange);
    Rect to{u.x + dx, u.y + dy, u.width, u.height};
    require(intersects(to, {0, 0, c.set().width, c.set().height}), Err::outsideDocument);
    each(c, ids, 7, [&](Document&, Object& o) { translate(o, dx, dy); });
}
void rotate(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t a = c.i(2), m = c.i(3);
    require(a > -360 && a < 360, Err::badAngle);
    require(m == 0 || m == 1, Err::outOfRange);
    each(c, ids, 11, [&](Document&, Object& o) { rotateBy(o, m ? a : a - o.rotation); });
}
// A new frame for one object: anchor 0 leaves the dimension alone, 1 left/top, 2 centre, 3 right/bottom.
void resize(Document& d, Object& o, int h, int v, double w, double t) {
    Rect f = o.frame;
    if (h) { f.x += h == 2 ? (f.width - w) / 2 : h == 3 ? f.width - w : 0; f.width = w; }
    if (v) { f.y += v == 2 ? (f.height - t) / 2 : v == 3 ? f.height - t : 0; f.height = t; }
    setFrame(o, f);
    layout(o, d.state().settings.showValues);
    if (auto* g = std::get_if<Group>(&o.shape)) {
        for (auto& k : g->children) { auto n = std::make_shared<Object>(*k); layout(*n, d.state().settings.showValues); k = std::move(n); }
        refreshGroup(o);
    }
}
void anchors(std::int32_t h, std::int32_t v) { require(h >= 0 && h <= 3 && v >= 0 && v <= 3, Err::badAlignment); }
void scale(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t h = c.i(2), v = c.i(3);
    anchors(h, v);
    double sx = c.d(4), sy = c.d(5);
    require((!h || (sx > 0 && sx <= 8)) && (!v || (sy > 0 && sy <= 8)), Err::badScale);
    each(c, ids, 5, [&](Document& d, Object& o) { resize(d, o, h, v, o.frame.width * sx, o.frame.height * sy); });
}
void size(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t h = c.i(2), v = c.i(3), m = c.i(6);
    anchors(h, v);
    double w = c.d(4) * c.unit(), t = c.d(5) * c.unit();
    require(m == 0 || m == 1, Err::outOfRange);
    each(c, ids, 5, [&](Document& d, Object& o) {
        double nw = m ? o.frame.width + w : w, nt = m ? o.frame.height + t : t;
        bool thin = o.type == ObjectType::line || o.type == ObjectType::polygon;      // may have no width or height
        auto fits = [&](double n, double old) { return (n > 0 || (thin && old == 0 && n >= 0)) && n < 1e6; };
        require((!h || fits(nw, o.frame.width)) && (!v || fits(nt, o.frame.height)), Err::badObjectSize);
        resize(d, o, h, v, nw, nt);
    });
}

void calculate(Ctx& c, bool area) {
    std::int32_t scope = c.i(1);
    c.open();
    if (scope > 0 && !c.doc().find(scope)) { c.result({area ? -3.0 : double(kUndefined)}); fail(Err::badObject); }
    double sum = 0;
    for (ObjectId id : c.scope(scope)) { ObjectPtr o = c.doc().find(id); sum += area ? surface(*o) : perimeter(*o); }
    c.result({area ? sum / (c.unit() * c.unit()) : sum / c.unit()});
}
void calculateArea(Ctx& c) { calculate(c, true); }
void calculatePerimeter(Ctx& c) { calculate(c, false); }

}  // namespace

std::span<const Entry> detail::objectHandlers() {
    static const Entry e[] = {
        {"DR Draw arc", drawArc}, {"DR Draw line", drawLine}, {"DR Draw oval", drawOval}, {"DR Draw rectangle", drawRectangle},
        {"DR Draw text", drawText}, {"DR START POLYGON", startPolygon}, {"DR POLYGON LINE", polygonLine}, {"DR POLYGON CURVE", polygonCurve},
        {"DR End polygon", endPolygon}, {"DR Objects to bitmap", objectsToBitmap}, {"DR PLACE PICTURE", placePicture},
        {"DR ADD TO BITMAP", addToBitmap}, {"DR ALIGN", alignObjects}, {"DR Count", count}, {"DR DELETE", remove}, {"DR GROUP", groupObjects},
        {"DR HIDE", hide}, {"DR MOVE", move}, {"DR ROTATE", rotate}, {"DR SCALE", scale}, {"DR SIZE", size}, {"DR UNGROUP", ungroupObjects},
        {"DR Calculate area", calculateArea}, {"DR Calculate perimeter", calculatePerimeter}};
    return e;
}

}  // namespace dr
