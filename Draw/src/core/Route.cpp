#include "Route.h"
#include "Geometry.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace dr {

namespace {

constexpr double kStub = 12, kTiny = 1e-9;
constexpr Point kNormal[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};       // top, right, bottom, left
using Port = Attachment::Port;

struct Shape {                                                        // what routing needs of an object
    Rect box;
    std::vector<Point> outline;                                       // on the page; NaN separates subpaths
};
Shape shapeOf(const Object& o) {
    Shape s{boundary(o), {}};
    Path p = o.type == ObjectType::group ? rectanglePath(s.box, 0) : outlinePath(o);
    Matrix m = placement(o);
    for (auto& v : p) { v.p = apply(m, v.p); v.c1 = apply(m, v.c1); v.c2 = apply(m, v.c2); }
    s.outline = flatten(p, 0.05);
    return s;
}
// Crossings of the outline with the line from a towards b, as multiples of the distance: the
// first one after 0 when nearest, otherwise the last one before 1.
std::optional<double> crossing(const Shape& s, Point a, Point b, bool nearest) {
    std::optional<double> best;
    Point d{b.x - a.x, b.y - a.y};
    for (std::size_t i = 0; i + 1 < s.outline.size(); ++i) {
        Point p = s.outline[i], q = s.outline[i + 1];
        if (std::isnan(p.x) || std::isnan(q.x)) continue;
        Point e{q.x - p.x, q.y - p.y};
        double k = d.x * e.y - d.y * e.x;
        if (std::fabs(k) < 1e-12) continue;
        double t = ((p.x - a.x) * e.y - (p.y - a.y) * e.x) / k, u = ((p.x - a.x) * d.y - (p.y - a.y) * d.x) / k;
        if (u < -kTiny || u > 1 + kTiny || t < -kTiny || t > 1 + kTiny) continue;
        if (!best || (nearest ? t < *best : t > *best)) best = t;
    }
    return best;
}
Point along(Point a, Point b, double t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }

// A point given in the object's frame, on the page.
Point framePoint(const Object& o, double x, double y) {
    if (o.flipH) x = 1 - x;
    if (o.flipV) y = 1 - y;
    return apply(placement(o), {o.frame.x + x * o.frame.width, o.frame.y + y * o.frame.height});
}
Point portPoint(const Object& o, const Attachment& a) {
    switch (a.port) {
        case Port::top: return framePoint(o, 0.5, 0);
        case Port::right: return framePoint(o, 1, 0.5);
        case Port::bottom: return framePoint(o, 0.5, 1);
        case Port::left: return framePoint(o, 0, 0.5);
        case Port::custom: return framePoint(o, a.x, a.y);
        default: return boundary(o).center();
    }
}
int nearestSide(const Rect& b, Point p) {
    double d[] = {p.y - b.y, b.right() - p.x, b.bottom() - p.y, p.x - b.x};
    return int(std::min_element(d, d + 4) - d);
}

// One way to leave an object at a right angle.
struct Exit {
    Point end;                                                        // where the line is drawn to
    Point edge;                                                       // on the side of the upright box, plus the gap
    int side = 1;
    bool free = false;
};
Exit exitAt(const Object& o, const Shape& s, const Attachment& a, int side, std::optional<Point> through) {
    const Rect& b = s.box;
    Point n = kNormal[side], e = b.center();
    if (through) e = *through;
    if (side == 0) e.y = b.y; else if (side == 1) e.x = b.right(); else if (side == 2) e.y = b.bottom(); else e.x = b.x;
    Point in = e;                                                     // inwards until the outline
    Point far{e.x - n.x * b.width, e.y - n.y * b.height};
    if (a.port == Port::custom) in = portPoint(o, a);
    else if (auto t = crossing(s, e, far, true)) in = along(e, far, *t);
    return {{in.x + n.x * a.gap, in.y + n.y * a.gap}, {e.x + n.x * a.gap, e.y + n.y * a.gap}, side, false};
}
std::vector<Exit> exits(const Object* o, const Shape& s, const Attachment& a, Point where) {
    if (!o) return {{where, where, 1, true}};
    if (a.port == Port::automatic || a.port == Port::center) {
        std::vector<Exit> v;
        for (int k = 0; k < 4; ++k) v.push_back(exitAt(*o, s, a, k, {}));
        return v;
    }
    Point p = portPoint(*o, a);
    return {exitAt(*o, s, a, nearestSide(s.box, p), p)};
}

struct Line2 {                                                        // a route
    std::array<Point, 12> p;
    int n = 0;
    bool back = false;                                                // it turns back on itself
    void add(Point k) {
        if (n && std::fabs(p[std::size_t(n - 1)].x - k.x) < kTiny && std::fabs(p[std::size_t(n - 1)].y - k.y) < kTiny) return;
        if (n >= 2) {
            Point a = p[std::size_t(n - 2)], b = p[std::size_t(n - 1)];
            if ((std::fabs(a.x - b.x) < kTiny && std::fabs(b.x - k.x) < kTiny) || (std::fabs(a.y - b.y) < kTiny && std::fabs(b.y - k.y) < kTiny)) {
                if ((b.x - a.x) * (k.x - b.x) + (b.y - a.y) * (k.y - b.y) < 0) back = true;
                --n;
            }
        }
        p[std::size_t(n++)] = k;
    }
    double length() const { double s = 0; for (int i = 1; i < n; ++i) s += std::fabs(p[std::size_t(i)].x - p[std::size_t(i - 1)].x) + std::fabs(p[std::size_t(i)].y - p[std::size_t(i - 1)].y); return s; }
};
bool crosses(const Line2& l, const Rect& b) {
    constexpr double e = 1e-6;
    for (int i = 1; i < l.n; ++i) {
        Point a = l.p[std::size_t(i - 1)], c = l.p[std::size_t(i)];
        if (std::max(a.x, c.x) > b.x + e && std::min(a.x, c.x) < b.right() - e && std::max(a.y, c.y) > b.y + e && std::min(a.y, c.y) < b.bottom() - e) return true;
    }
    return false;
}
double space(const Rect& a, const Rect& b) { return std::max(std::max(b.x - a.right(), a.x - b.right()), std::max(b.y - a.bottom(), a.y - b.bottom())); }

struct Best { bool found = false; int corners = 0; double length = 0; Line2 line; const Exit* from = nullptr; const Exit* to = nullptr; };

void elbow(const Exit& a, const Exit& b, const Rect* A, const Rect* B, double bend, Best& best, Best& fallback) {
    double g = A && B ? space(*A, *B) : A ? space(*A, {b.edge.x, b.edge.y, 0, 0}) : B ? space(*B, {a.edge.x, a.edge.y, 0, 0}) : 0;
    double s = g > 0 ? std::min(kStub, g / 2) : kStub;
    Point na = kNormal[a.side], nb = kNormal[b.side];
    Point p = a.edge, q = b.edge;
    if (!a.free) p = {p.x + na.x * s, p.y + na.y * s};
    if (!b.free) q = {q.x + nb.x * s, q.y + nb.y * s};
    Rect ra = A ? *A : Rect{p.x, p.y, 0, 0}, rb = B ? *B : Rect{q.x, q.y, 0, 0}, u = unite(ra, rb);
    std::array<double, 5> xs{p.x + (q.x - p.x) * bend, u.x - s, u.right() + s}, ys{p.y + (q.y - p.y) * bend, u.y - s, u.bottom() + s};
    std::size_t nx = 3, ny = 3;
    if (rb.x >= ra.right()) xs[nx++] = (ra.right() + rb.x) / 2;
    if (ra.x >= rb.right()) xs[nx++] = (rb.right() + ra.x) / 2;
    if (rb.y >= ra.bottom()) ys[ny++] = (ra.bottom() + rb.y) / 2;
    if (ra.y >= rb.bottom()) ys[ny++] = (rb.bottom() + ra.y) / 2;
    auto attempt = [&](std::initializer_list<Point> middle) {
        Line2 l;
        l.add(a.edge);
        l.add(p);
        for (Point k : middle) l.add(k);
        l.add(q);
        l.add(b.edge);
        double length = l.length();
        Best& to = l.back || (A && crosses(l, *A)) || (B && crosses(l, *B)) ? fallback : best;
        if (to.found && (to.corners < l.n || (to.corners == l.n && to.length <= length + 1e-6))) return;
        to = {true, l.n, length, l, &a, &b};
    };
    if (std::fabs(p.x - q.x) < kTiny || std::fabs(p.y - q.y) < kTiny) attempt({});
    attempt({{q.x, p.y}});
    attempt({{p.x, q.y}});
    for (std::size_t i = 0; i < nx; ++i) attempt({{xs[i], p.y}, {xs[i], q.y}});
    for (std::size_t j = 0; j < ny; ++j) attempt({{p.x, ys[j]}, {q.x, ys[j]}});
    if (best.found && best.corners <= 6) return;                      // more corners cannot be better
    for (std::size_t i = 0; i < nx; ++i) for (std::size_t j = 0; j < ny; ++j) {
        attempt({{xs[i], p.y}, {xs[i], ys[j]}, {q.x, ys[j]}});
        attempt({{p.x, ys[j]}, {xs[i], ys[j]}, {xs[i], q.y}});
    }
}

}  // namespace

std::vector<Point> portPoints(const Object& o) {
    std::vector<Point> v;
    for (Port p : {Port::top, Port::right, Port::bottom, Port::left}) { Attachment a; a.port = p; v.push_back(portPoint(o, a)); }
    return v;
}
Point placeIn(const Object& o, Point p) {
    Rect f = o.type == ObjectType::group ? boundary(o) : o.frame;
    Point q = apply(invert(placement(o)), p);
    double x = (q.x - f.x) / std::max(f.width, 1e-6), y = (q.y - f.y) / std::max(f.height, 1e-6);
    return {o.flipH ? 1 - x : x, o.flipV ? 1 - y : y};
}

void route(Segment& s, const Object* from, const Object* to) {
    if (!s.connector) return;
    auto c = std::make_shared<Connector>(*s.connector);
    c->stale = false;
    c->points.clear();
    Shape A, B;
    if (from) A = shapeOf(*from);
    if (to) B = shapeOf(*to);
    if (c->route == Connector::Route::straight) {
        Point a = from ? portPoint(*from, c->from) : s.from, b = to ? portPoint(*to, c->to) : s.to;
        double length = std::hypot(b.x - a.x, b.y - a.y), start = 0, end = 1;
        if (length > kTiny) {
            if (from) { if (c->from.port != Port::custom) start = crossing(A, a, b, false).value_or(0); start += c->from.gap / length; }
            if (to) { if (c->to.port != Port::custom) end = 1 - crossing(B, b, a, false).value_or(0); end -= c->to.gap / length; }
            if (start > end) { start = 0; end = 1; }                  // the objects overlap: centre to centre
        }
        s.from = along(a, b, start);
        s.to = along(a, b, end);
        s.connector = std::move(c);
        return;
    }
    auto ea = exits(from, A, c->from, s.from), eb = exits(to, B, c->to, s.to);
    Best best, fallback;
    for (const Exit& a : ea) for (const Exit& b : eb) elbow(a, b, from ? &A.box : nullptr, to ? &B.box : nullptr, c->bend, best, fallback);
    const Best& k = best.found ? best : fallback;
    s.from = k.from->end;
    s.to = k.to->end;
    if (c->route == Connector::Route::elbow) {
        Line2 l;
        l.add(k.from->end);
        for (int i = 0; i < k.line.n; ++i) l.add(k.line.p[std::size_t(i)]);
        l.add(k.to->end);
        c->points.assign(l.p.begin(), l.p.begin() + l.n);
        if (l.n < 2) c->points = {s.from, s.to};
    } else {
        double d = std::max(kStub, std::hypot(s.to.x - s.from.x, s.to.y - s.from.y) / 2);
        Point na = kNormal[k.from->side], nb = kNormal[k.to->side];
        Point one = k.from->free ? along(s.from, s.to, 1.0 / 3) : Point{s.from.x + na.x * d, s.from.y + na.y * d};
        Point two = k.to->free ? along(s.to, s.from, 1.0 / 3) : Point{s.to.x + nb.x * d, s.to.y + nb.y * d};
        c->points = {s.from, one, two, s.to};
    }
    s.connector = std::move(c);
}

}  // namespace dr
