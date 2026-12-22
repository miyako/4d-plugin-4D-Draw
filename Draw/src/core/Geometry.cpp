#include "Geometry.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace dr {

namespace {
double rad(double d) { return d * kPi / 180; }
// Sine and cosine that are exact at multiples of 90 degrees.
void sincosDegrees(double d, double& s, double& c) {
    d = normalizeAngle(d);
    if (d == 0) { s = 0; c = 1; } else if (d == 90) { s = 1; c = 0; } else if (d == 180) { s = 0; c = -1; } else if (d == 270) { s = -1; c = 0; }
    else { s = std::sin(rad(d)); c = std::cos(rad(d)); }
}
double hypot2(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }
Point cubicAt(Point p0, Point c1, Point c2, Point p, double t) {
    double u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
    return {a * p0.x + b * c1.x + c * c2.x + d * p.x, a * p0.y + b * c1.y + c * c2.y + d * p.y};
}
template <class F> double integrate(F f, double a, double b, int depth = 0) {      // adaptive 7-point Gauss-Legendre
    static const double x[] = {0, 0.4058451513773972, 0.7415311855993945, 0.9491079123427585};
    static const double w[] = {0.4179591836734694, 0.3818300505051189, 0.2797053914892766, 0.1294849661688697};
    auto rule = [&](double lo, double hi) {
        double m = (lo + hi) / 2, h = (hi - lo) / 2, s = w[0] * f(m);
        for (int i = 1; i < 4; ++i) s += w[i] * (f(m - h * x[i]) + f(m + h * x[i]));
        return s * h;
    };
    double m = (a + b) / 2, whole = rule(a, b), halves = rule(a, m) + rule(m, b);
    if (depth > 24 || std::fabs(whole - halves) <= 1e-13 * (1 + std::fabs(halves))) return halves;
    return integrate(f, a, m, depth + 1) + integrate(f, m, b, depth + 1);
}
struct Bounds {
    double l = std::numeric_limits<double>::infinity(), t = l, r = -l, b = -l;
    void add(Point p) { l = std::min(l, p.x); t = std::min(t, p.y); r = std::max(r, p.x); b = std::max(b, p.y); }
    Rect rect() const { return l > r ? Rect{} : Rect{l, t, r - l, b - t}; }
};
void cubicExtremes(double a, double b, double c, double d, std::vector<double>& ts) {
    double A = -a + 3 * b - 3 * c + d, B = 2 * (a - 2 * b + c), C = b - a;       // derivative / 3
    if (std::fabs(A) < 1e-12) { if (std::fabs(B) > 1e-12) ts.push_back(-C / B); return; }
    double q = B * B - 4 * A * C;
    if (q < 0) return;
    q = std::sqrt(q);
    ts.push_back((-B + q) / (2 * A));
    ts.push_back((-B - q) / (2 * A));
}
}  // namespace

Point apply(const Matrix& m, Point p) { return {m.a * p.x + m.c * p.y + m.tx, m.b * p.x + m.d * p.y + m.ty}; }
Matrix multiply(const Matrix& o, const Matrix& i) {
    return {o.a * i.a + o.c * i.b, o.b * i.a + o.d * i.b, o.a * i.c + o.c * i.d, o.b * i.c + o.d * i.d,
            o.a * i.tx + o.c * i.ty + o.tx, o.b * i.tx + o.d * i.ty + o.ty};
}
Matrix invert(const Matrix& m) {
    double q = m.a * m.d - m.b * m.c;
    if (q == 0) return {};
    Matrix r{m.d / q, -m.b / q, -m.c / q, m.a / q, 0, 0};
    r.tx = -(r.a * m.tx + r.c * m.ty);
    r.ty = -(r.b * m.tx + r.d * m.ty);
    return r;
}
Matrix rotationAbout(Point c, double degrees) {
    double s, k;
    sincosDegrees(degrees, s, k);
    if (s == 0 && k == 1) return {};
    return {k, -s, s, k, c.x - k * c.x - s * c.y, c.y + s * c.x - k * c.y};
}
double normalizeAngle(double d) {
    d = std::fmod(d, 360);
    if (d < 0) d += 360;
    return d >= 360 ? 0 : d;
}
Rect unite(const Rect& a, const Rect& b) {
    double l = std::min(a.x, b.x), t = std::min(a.y, b.y);
    return {l, t, std::max(a.right(), b.right()) - l, std::max(a.bottom(), b.bottom()) - t};
}
bool contains(const Rect& o, const Rect& i) {
    const double e = 1e-9;
    return i.x >= o.x - e && i.y >= o.y - e && i.right() <= o.right() + e && i.bottom() <= o.bottom() + e;
}
bool intersects(const Rect& a, const Rect& b) { return a.x <= b.right() && b.x <= a.right() && a.y <= b.bottom() && b.y <= a.bottom(); }

double cornerRadius(const Rect& f, double wanted) { return std::clamp(wanted, 0.0, std::min(f.width, f.height) / 2); }

Path rectanglePath(const Rect& f, double radius) {
    double r = cornerRadius(f, radius), k = r * (1 - kArcControl), x = f.x, y = f.y, X = f.right(), Y = f.bottom();
    if (r <= 0) return {{PathVerb::move, {x, y}, {}, {}}, {PathVerb::line, {X, y}, {}, {}}, {PathVerb::line, {X, Y}, {}, {}}, {PathVerb::line, {x, Y}, {}, {}}, {PathVerb::close, {}, {}, {}}};
    return {{PathVerb::move, {x + r, y}, {}, {}}, {PathVerb::line, {X - r, y}, {}, {}}, {PathVerb::cubic, {X, y + r}, {X - k, y}, {X, y + k}},
            {PathVerb::line, {X, Y - r}, {}, {}}, {PathVerb::cubic, {X - r, Y}, {X, Y - k}, {X - k, Y}},
            {PathVerb::line, {x + r, Y}, {}, {}}, {PathVerb::cubic, {x, Y - r}, {x + k, Y}, {x, Y - k}},
            {PathVerb::line, {x, y + r}, {}, {}}, {PathVerb::cubic, {x + r, y}, {x, y + k}, {x + k, y}}, {PathVerb::close, {}, {}, {}}};
}
static void addArc(Path& p, const Rect& f, double start, double length) {
    int n = std::max(1, int(std::ceil(length / 45)));
    double step = length / n, k = 4.0 / 3 * std::tan(rad(step) / 4), rx = f.width / 2, ry = f.height / 2;
    Point c = f.center();
    for (int i = 0; i < n; ++i) {
        double s0, c0, s1, c1;
        sincosDegrees(start + i * step, s0, c0);
        sincosDegrees(start + (i + 1) * step, s1, c1);
        p.push_back({PathVerb::cubic, {c.x + rx * c1, c.y - ry * s1}, {c.x + rx * (c0 - k * s0), c.y - ry * (s0 + k * c0)}, {c.x + rx * (c1 + k * s1), c.y - ry * (s1 - k * c1)}});
    }
}
Path ovalPath(const Rect& f) {
    Path p{{PathVerb::move, {f.right(), f.y + f.height / 2}, {}, {}}};
    addArc(p, f, 0, 360);
    p.push_back({PathVerb::close, {}, {}, {}});
    return p;
}
Path wedgePath(const Rect& f, double start, double length, bool curveOnly) {
    double s, c;
    sincosDegrees(start, s, c);
    Point m = f.center(), first{m.x + f.width / 2 * c, m.y - f.height / 2 * s};
    Path p;
    if (curveOnly) p.push_back({PathVerb::move, first, {}, {}});
    else { p.push_back({PathVerb::move, m, {}, {}}); p.push_back({PathVerb::line, first, {}, {}}); }
    addArc(p, f, start, length);
    if (!curveOnly) p.push_back({PathVerb::close, {}, {}, {}});
    return p;
}
bool validVertices(const std::vector<Vertex>& v, bool closed) {
    std::size_t n = v.size(), anchors = 0;
    for (std::size_t i = 0; i < n;) {
        if (!v[i].control) { ++anchors; ++i; continue; }
        if (i == 0 || i + 1 >= n || !v[i + 1].control) return false;
        if (i + 2 >= n ? !closed : v[i + 2].control) return false;
        i += 2;
    }
    return n >= 3 && anchors >= 1;
}
Path polygonPath(const Polygon& g, bool closeOpen) {
    const auto& v = g.vertices;
    Path p;
    if (v.empty()) return p;
    auto pt = [](const Vertex& a) { return Point{a.x, a.y}; };
    bool curved = std::any_of(v.begin(), v.end(), [](const Vertex& a) { return a.control; });
    std::size_t n = v.size();
    if (g.smooth && !curved && n >= 3) {                     // quadratic B-spline through the edge midpoints
        auto mid = [&](std::size_t a, std::size_t b) { return Point{(v[a].x + v[b].x) / 2, (v[a].y + v[b].y) / 2}; };
        Point at = g.closed ? mid(n - 1, 0) : pt(v[0]);
        p.push_back({PathVerb::move, at, {}, {}});
        auto quad = [&](Point c, Point to) {
            p.push_back({PathVerb::cubic, to, {at.x + 2.0 / 3 * (c.x - at.x), at.y + 2.0 / 3 * (c.y - at.y)}, {to.x + 2.0 / 3 * (c.x - to.x), to.y + 2.0 / 3 * (c.y - to.y)}});
            at = to;
        };
        if (g.closed) for (std::size_t i = 0; i < n; ++i) quad(pt(v[i]), mid(i, (i + 1) % n));
        else for (std::size_t i = 1; i + 1 < n; ++i) quad(pt(v[i]), i + 2 == n ? pt(v[n - 1]) : mid(i, i + 1));
    } else {
        p.push_back({PathVerb::move, pt(v[0]), {}, {}});
        for (std::size_t i = 1; i < n;) {
            if (v[i].control && i + 1 < n) { p.push_back({PathVerb::cubic, pt(i + 2 < n ? v[i + 2] : v[0]), pt(v[i]), pt(v[i + 1])}); i += 3; }
            else p.push_back({PathVerb::line, pt(v[i++]), {}, {}});
        }
    }
    if (g.closed || closeOpen) p.push_back({PathVerb::close, {}, {}, {}});
    return p;
}
std::int32_t stopColor(const Fill& f, const Stop& s) {
    if (s.color) return *s.color;
    double to = s.shade > 0 ? 255 : 0, k = std::fabs(s.shade);
    std::int32_t out = 0;
    for (int b = 16; b >= 0; b -= 8) { double c = f.color >> b & 255; out |= std::int32_t(std::lround(c + (to - c) * k)) << b; }
    return out;
}
GradientLine gradientLine(const Gradient& g, const Rect& b) {
    double s, c;
    sincosDegrees(g.angle, s, c);
    double r = (std::fabs(b.width * c) + std::fabs(b.height * s)) / 2;
    Point m = b.center();
    return {{m.x - c * r, m.y + s * r}, {m.x + c * r, m.y - s * r}};
}
Path segmentPath(const Segment& s) {
    Path p{{PathVerb::move, s.from, {}, {}}};
    if (s.connector && s.connector->points.size() >= 2) {
        const auto& v = s.connector->points;
        if (s.connector->route == Connector::Route::curve && v.size() == 4) p.push_back({PathVerb::cubic, s.to, v[1], v[2]});
        else { for (std::size_t i = 1; i + 1 < v.size(); ++i) p.push_back({PathVerb::line, v[i], {}, {}}); p.push_back({PathVerb::line, s.to, {}, {}}); }
    } else p.push_back({PathVerb::line, s.to, {}, {}});
    return p;
}
// The points of a line: both ends and, for a connector, its route.
template <class F> static void eachPoint(Segment& s, F f) {
    f(s.from.x, s.from.y);
    f(s.to.x, s.to.y);
    if (!s.connector || s.connector->points.empty()) return;
    auto c = std::make_shared<Connector>(*s.connector);
    for (Point& p : c->points) f(p.x, p.y);
    s.connector = std::move(c);
}
Path outlinePath(const Object& o) {
    Path p;
    if (auto* r = std::get_if<Rectangle>(&o.shape)) p = rectanglePath(o.frame, r->cornerRadius);
    else if (std::holds_alternative<Oval>(o.shape)) p = ovalPath(o.frame);
    else if (auto* a = std::get_if<Arc>(&o.shape)) p = wedgePath(o.frame, a->start, a->length, false);
    else if (auto* s = std::get_if<Segment>(&o.shape)) return segmentPath(*s);
    else if (auto* g = std::get_if<Polygon>(&o.shape)) return polygonPath(*g, false);
    else if (std::holds_alternative<Group>(o.shape)) return p;
    else return rectanglePath(o.frame, 0);
    if (o.flipH || o.flipV) {
        Point c = o.frame.center();
        auto f = [&](Point q) { return Point{o.flipH ? 2 * c.x - q.x : q.x, o.flipV ? 2 * c.y - q.y : q.y}; };
        for (auto& v : p) { v.p = f(v.p); v.c1 = f(v.c1); v.c2 = f(v.c2); }
    }
    return p;
}
Matrix placement(const Object& o) { return o.type == ObjectType::group ? Matrix{} : rotationAbout(o.frame.center(), o.rotation); }

Rect pathBounds(const Path& path, const Matrix& m) {
    Bounds b;
    Point at;
    for (const auto& v : path) {
        if (v.kind == PathVerb::close) continue;
        Point p = apply(m, v.p);
        if (v.kind == PathVerb::cubic) {
            Point c1 = apply(m, v.c1), c2 = apply(m, v.c2);
            std::vector<double> ts;
            cubicExtremes(at.x, c1.x, c2.x, p.x, ts);
            cubicExtremes(at.y, c1.y, c2.y, p.y, ts);
            for (double t : ts) if (t > 0 && t < 1) b.add(cubicAt(at, c1, c2, p, t));
        }
        b.add(p);
        at = p;
    }
    return b.rect();
}
double pathArea(const Path& path) {
    double sum = 0;
    Point at, start;
    auto cross = [](Point a, Point b) { return a.x * b.y - b.x * a.y; };
    for (const auto& v : path) {
        switch (v.kind) {
            case PathVerb::move: sum += cross(at, start); at = start = v.p; break;
            case PathVerb::line: sum += cross(at, v.p); at = v.p; break;
            case PathVerb::cubic:
                sum += (6 * cross(at, v.c1) + 3 * cross(at, v.c2) + cross(at, v.p) + 3 * cross(v.c1, v.c2) + 3 * cross(v.c1, v.p) + 6 * cross(v.c2, v.p)) / 10;
                at = v.p;
                break;
            case PathVerb::close: sum += cross(at, start); at = start; break;
        }
    }
    return (sum + cross(at, start)) / 2;
}
double pathLength(const Path& path) {
    double sum = 0;
    Point at, start;
    for (const auto& v : path) {
        switch (v.kind) {
            case PathVerb::move: at = start = v.p; break;
            case PathVerb::line: sum += hypot2(at, v.p); at = v.p; break;
            case PathVerb::cubic: {
                Point a{v.c1.x - at.x, v.c1.y - at.y}, b{v.c2.x - v.c1.x, v.c2.y - v.c1.y}, c{v.p.x - v.c2.x, v.p.y - v.c2.y};
                sum += integrate([&](double t) { double u = 1 - t; return 3 * std::hypot(u * u * a.x + 2 * u * t * b.x + t * t * c.x, u * u * a.y + 2 * u * t * b.y + t * t * c.y); }, 0, 1);
                at = v.p;
                break;
            }
            case PathVerb::close: sum += hypot2(at, start); at = start; break;
        }
    }
    return sum;
}
std::vector<Point> flatten(const Path& path, double tolerance) {
    std::vector<Point> out;
    Point at, start;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (const auto& v : path) {
        switch (v.kind) {
            case PathVerb::move: if (!out.empty()) out.push_back({nan, nan}); out.push_back(v.p); at = start = v.p; break;
            case PathVerb::line: out.push_back(v.p); at = v.p; break;
            case PathVerb::cubic: {
                double d = std::max(std::hypot(at.x - 2 * v.c1.x + v.c2.x, at.y - 2 * v.c1.y + v.c2.y), std::hypot(v.c1.x - 2 * v.c2.x + v.p.x, v.c1.y - 2 * v.c2.y + v.p.y));
                int n = std::clamp(int(std::ceil(std::sqrt(0.75 * d / std::max(tolerance, 1e-6)))), 1, 200);
                for (int i = 1; i <= n; ++i) out.push_back(cubicAt(at, v.c1, v.c2, v.p, double(i) / n));
                at = v.p;
                break;
            }
            case PathVerb::close: out.push_back(start); at = start; break;
        }
    }
    return out;
}
bool insidePath(const Path& path, Point p) {
    auto pts = flatten(path, 0.05);
    bool in = false;
    std::size_t first = 0;
    for (std::size_t i = 0; i <= pts.size(); ++i) {
        if (i < pts.size() && !std::isnan(pts[i].x)) continue;
        for (std::size_t a = first, b = i ? i - 1 : 0; a < i; b = a++)
            if ((pts[a].y > p.y) != (pts[b].y > p.y) && p.x < (pts[b].x - pts[a].x) * (p.y - pts[a].y) / (pts[b].y - pts[a].y) + pts[a].x) in = !in;
        first = i + 1;
    }
    return in;
}
double distanceToPath(const Path& path, Point p) {
    auto pts = flatten(path, 0.05);
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < pts.size(); ++i) {
        if (std::isnan(pts[i].x)) continue;
        best = std::min(best, hypot2(pts[i], p));
        if (i + 1 >= pts.size() || std::isnan(pts[i + 1].x)) continue;
        double dx = pts[i + 1].x - pts[i].x, dy = pts[i + 1].y - pts[i].y, q = dx * dx + dy * dy;
        if (q == 0) continue;
        double t = std::clamp(((p.x - pts[i].x) * dx + (p.y - pts[i].y) * dy) / q, 0.0, 1.0);
        best = std::min(best, hypot2({pts[i].x + t * dx, pts[i].y + t * dy}, p));
    }
    return best;
}

// ---- object queries --------------------------------------------------------------------------

const Fill* fillOf(const Object& o) {
    if (auto* r = std::get_if<Rectangle>(&o.shape)) return &r->fill;
    if (auto* v = std::get_if<Oval>(&o.shape)) return &v->fill;
    if (auto* a = std::get_if<Arc>(&o.shape)) return &a->fill;
    if (auto* p = std::get_if<Polygon>(&o.shape)) return &p->fill;
    return nullptr;
}
const Line* lineOf(const Object& o) {
    if (auto* r = std::get_if<Rectangle>(&o.shape)) return &r->line;
    if (auto* v = std::get_if<Oval>(&o.shape)) return &v->line;
    if (auto* a = std::get_if<Arc>(&o.shape)) return &a->line;
    if (auto* p = std::get_if<Polygon>(&o.shape)) return &p->line;
    if (auto* s = std::get_if<Segment>(&o.shape)) return &s->line;
    return nullptr;
}
Fill* fillOf(Object& o) { return const_cast<Fill*>(fillOf(std::as_const(o))); }
Line* lineOf(Object& o) { return const_cast<Line*>(lineOf(std::as_const(o))); }

Rect boundary(const Object& o) {
    if (auto* g = std::get_if<Group>(&o.shape)) {
        Rect r;
        bool first = true;
        for (const auto& c : g->children) { Rect b = boundary(*c); r = first ? b : unite(r, b); first = false; }
        return r;
    }
    double s, c;
    sincosDegrees(o.rotation, s, c);
    Point m = o.frame.center();
    double w = o.frame.width / 2, h = o.frame.height / 2;
    if (std::holds_alternative<Oval>(o.shape)) {             // exact, not through the cubic approximation
        double ex = std::hypot(w * c, h * s), ey = std::hypot(w * s, h * c);
        return {m.x - ex, m.y - ey, 2 * ex, 2 * ey};
    }
    if (auto* r = std::get_if<Rectangle>(&o.shape)) {
        if (s == 0 || c == 0) { if (c == 0) std::swap(w, h); return {m.x - w, m.y - h, 2 * w, 2 * h}; }
        double q = cornerRadius(o.frame, r->cornerRadius), ex = std::fabs((w - q) * c) + std::fabs((h - q) * s) + q, ey = std::fabs((w - q) * s) + std::fabs((h - q) * c) + q;
        return {m.x - ex, m.y - ey, 2 * ex, 2 * ey};
    }
    if (auto* a = std::get_if<Arc>(&o.shape)) {
        // A point is (w cos t, -h sin t); its rotated extremes lie at two known angles, plus the ends.
        Matrix k = placement(o);
        Bounds b;
        double fx = o.flipH ? -1 : 1, fy = o.flipV ? -1 : 1;
        auto at = [&](double deg) { double st, ct; sincosDegrees(deg, st, ct); return apply(k, {m.x + fx * w * ct, m.y - fy * h * st}); };
        b.add(m);
        b.add(at(a->start));
        b.add(at(a->start + a->length));
        double tx = std::atan2(-k.c * fy * h, k.a * fx * w) * 180 / kPi, ty = std::atan2(-k.d * fy * h, k.b * fx * w) * 180 / kPi;
        for (double t : {tx, tx + 180, ty, ty + 180}) if (normalizeAngle(t - a->start) < a->length) b.add(at(t));
        return b.rect();
    }
    return pathBounds(outlinePath(o), placement(o));
}
double surface(const Object& o) {
    if (auto* g = std::get_if<Group>(&o.shape)) { double s = 0; for (const auto& c : g->children) s += surface(*c); return s; }
    double w = o.frame.width, h = o.frame.height;
    if (std::holds_alternative<Oval>(o.shape)) return kPi * w * h / 4;
    if (auto* a = std::get_if<Arc>(&o.shape)) return w * h / 8 * rad(a->length);
    if (auto* r = std::get_if<Rectangle>(&o.shape)) { double q = cornerRadius(o.frame, r->cornerRadius); return w * h - (4 - kPi) * q * q; }
    if (std::holds_alternative<Segment>(o.shape)) return 0;
    if (auto* p = std::get_if<Polygon>(&o.shape)) {          // measured from the first vertex, for precision
        Path path = polygonPath(*p, true);
        Point z = path.empty() ? Point{} : path[0].p;
        for (auto& v : path) for (Point* q : {&v.p, &v.c1, &v.c2}) { q->x -= z.x; q->y -= z.y; }
        return std::fabs(pathArea(path));
    }
    return w * h;
}
double perimeter(const Object& o) {
    if (auto* g = std::get_if<Group>(&o.shape)) { double s = 0; for (const auto& c : g->children) s += perimeter(*c); return s; }
    double w = o.frame.width, h = o.frame.height, a = w / 2, b = h / 2;
    auto curve = [&](double from, double to) { return integrate([&](double t) { return std::hypot(a * std::sin(t), b * std::cos(t)); }, from, to); };
    if (std::holds_alternative<Oval>(o.shape)) return a == b ? 2 * kPi * a : 4 * curve(0, kPi / 2);
    if (auto* r = std::get_if<Arc>(&o.shape)) {
        double s = rad(r->start), e = rad(r->start + r->length);
        return curve(s, e) + std::hypot(a * std::cos(s), b * std::sin(s)) + std::hypot(a * std::cos(e), b * std::sin(e));
    }
    if (auto* r = std::get_if<Rectangle>(&o.shape)) { double q = cornerRadius(o.frame, r->cornerRadius); return 2 * (w + h) - (8 - 2 * kPi) * q; }
    if (auto* s = std::get_if<Segment>(&o.shape)) return s->connector ? pathLength(segmentPath(*s)) : hypot2(s->from, s->to);
    if (auto* p = std::get_if<Polygon>(&o.shape)) return pathLength(polygonPath(*p, false));
    return 2 * (w + h);
}
bool hitTest(const Object& o, Point p, double tolerance) {
    if (o.hidden) return false;
    Rect b = boundary(o);
    const Line* line = lineOf(o);
    double reach = tolerance + (line && line->pattern != 1 ? line->width / 2 : 0);
    if (p.x < b.x - reach || p.y < b.y - reach || p.x > b.right() + reach || p.y > b.bottom() + reach) return false;
    if (auto* g = std::get_if<Group>(&o.shape)) {
        for (const auto& c : g->children) if (hitTest(*c, p, tolerance)) return true;
        return false;
    }
    Point q = apply(invert(placement(o)), p);
    if (std::holds_alternative<Text>(o.shape) || std::holds_alternative<Picture>(o.shape))
        return q.x >= o.frame.x - tolerance && q.y >= o.frame.y - tolerance && q.x <= o.frame.right() + tolerance && q.y <= o.frame.bottom() + tolerance;
    Path path = outlinePath(o);
    const Fill* fill = fillOf(o);
    if (fill && fill->pattern != 1 && insidePath(path, q)) return true;
    return distanceToPath(path, q) <= reach;
}
Rect vertexBounds(const std::vector<Vertex>& v) {
    Bounds b;
    for (const auto& p : v) b.add({p.x, p.y});
    return b.rect();
}
std::int32_t countObjects(const Object& o) {
    std::int32_t n = 1;
    if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) n += countObjects(*c);
    return n;
}
int groupDepth(const Object& o) {
    int d = 0;
    if (auto* g = std::get_if<Group>(&o.shape)) { for (const auto& c : g->children) d = std::max(d, groupDepth(*c)); ++d; }
    return d;
}

// ---- edits -----------------------------------------------------------------------------------

template <class F> static void editChildren(Object& o, F f) {
    auto& g = std::get<Group>(o.shape);
    for (auto& c : g.children) { auto n = std::make_shared<Object>(*c); f(*n); c = std::move(n); }
    refreshGroup(o);
}
void refreshGroup(Object& o) { if (o.type == ObjectType::group) o.frame = boundary(o); }

// The frame of a line or polygon is always computed from its points, as when a drawing is opened.
static void refit(Object& o) {
    if (auto* s = std::get_if<Segment>(&o.shape); s && s->connector) o.frame = pathBounds(segmentPath(*s), {});
    else if (s) o.frame = {std::min(s->from.x, s->to.x), std::min(s->from.y, s->to.y), std::fabs(s->from.x - s->to.x), std::fabs(s->from.y - s->to.y)};
    if (auto* p = std::get_if<Polygon>(&o.shape)) o.frame = vertexBounds(p->vertices);
}
void translate(Object& o, double dx, double dy) {
    if (o.type == ObjectType::group) { editChildren(o, [&](Object& c) { translate(c, dx, dy); }); return; }
    o.frame.x += dx;
    o.frame.y += dy;
    if (auto* s = std::get_if<Segment>(&o.shape)) eachPoint(*s, [&](double& x, double& y) { x += dx; y += dy; });
    if (auto* p = std::get_if<Polygon>(&o.shape)) for (auto& v : p->vertices) { v.x += dx; v.y += dy; }
    refit(o);
}
void rotateAround(Object& o, Point c, double degrees) {
    if (o.type == ObjectType::group) {
        o.rotation = normalizeAngle(o.rotation + degrees);
        editChildren(o, [&](Object& k) { rotateAround(k, c, degrees); });
        return;
    }
    if (auto* s = std::get_if<Segment>(&o.shape); s && s->connector) {   // turning a connector turns its points
        Matrix k = rotationAbout(c, degrees);
        eachPoint(*s, [&](double& x, double& y) { Point p = apply(k, {x, y}); x = p.x; y = p.y; });
        refit(o);
        return;
    }
    Point m = o.frame.center(), to = apply(rotationAbout(c, degrees), m);
    translate(o, to.x - m.x, to.y - m.y);
    o.rotation = normalizeAngle(o.rotation + degrees);
}
void rotateBy(Object& o, double degrees) { rotateAround(o, o.frame.center(), degrees); }

// The rotation centre moved from c to n while the unrotated geometry changed: shift so that
// points of the unrotated geometry that did not change are drawn where they were.
static void keepPlace(Object& o, Point c) {
    if (o.rotation == 0 || o.type == ObjectType::group) return;
    Point n = o.frame.center(), r = apply(rotationAbout(c, o.rotation), n);
    translate(o, r.x - n.x, r.y - n.y);
}
void scaleAround(Object& o, Point z, double sx, double sy) {
    if (o.type == ObjectType::group) { editChildren(o, [&](Object& c) { scaleAround(c, z, sx, sy); }); return; }
    if (o.rotation == 0) {
        auto f = [&](double& x, double& y) { x = z.x + (x - z.x) * sx; y = z.y + (y - z.y) * sy; };
        f(o.frame.x, o.frame.y);
        o.frame.width *= sx;
        o.frame.height *= sy;
        if (auto* s = std::get_if<Segment>(&o.shape)) eachPoint(*s, f);
        if (auto* p = std::get_if<Polygon>(&o.shape)) for (auto& v : p->vertices) f(v.x, v.y);
        refit(o);
        return;
    }
    // A rotated member keeps its angle; its axes take the scale of the direction they point in.
    double s, c;
    sincosDegrees(o.rotation, s, c);
    double kx = std::hypot(sx * c, sy * s), ky = std::hypot(sx * s, sy * c), angle = o.rotation;
    Point m = o.frame.center(), to{z.x + (m.x - z.x) * sx, z.y + (m.y - z.y) * sy};
    o.rotation = 0;
    scaleAround(o, m, kx, ky);
    o.rotation = angle;
    translate(o, to.x - m.x, to.y - m.y);
}
void setFrame(Object& o, const Rect& f) {
    Rect old = o.frame;
    double sx = old.width > 0 ? f.width / old.width : 1, sy = old.height > 0 ? f.height / old.height : 1;
    if (o.type == ObjectType::group) {
        scaleAround(o, {old.x, old.y}, sx, sy);
        translate(o, f.x - o.frame.x, f.y - o.frame.y);
        return;
    }
    Point c = old.center();
    auto map = [&](double& x, double& y) { x = f.x + (x - old.x) * sx; y = f.y + (y - old.y) * sy; };
    if (auto* s = std::get_if<Segment>(&o.shape)) eachPoint(*s, map);
    if (auto* p = std::get_if<Polygon>(&o.shape)) for (auto& v : p->vertices) map(v.x, v.y);
    o.frame = f;
    refit(o);
    keepPlace(o, c);
}
void mirror(Object& o, bool horizontal, double axis) {
    if (o.type == ObjectType::group) {
        o.rotation = normalizeAngle(-o.rotation);
        editChildren(o, [&](Object& c) { mirror(c, horizontal, axis); });
        return;
    }
    Point c = o.frame.center();
    auto flip = [&](double& x, double& y) { if (horizontal) x = 2 * c.x - x; else y = 2 * c.y - y; };
    if (auto* s = std::get_if<Segment>(&o.shape)) eachPoint(*s, flip);
    else if (auto* p = std::get_if<Polygon>(&o.shape)) for (auto& v : p->vertices) flip(v.x, v.y);
    else if (horizontal) o.flipH = !o.flipH;
    else o.flipV = !o.flipV;
    o.rotation = normalizeAngle(-o.rotation);
    if (horizontal) translate(o, 2 * (axis - c.x), 0); else translate(o, 0, 2 * (axis - c.y));
}
void setVertices(Object& o, std::vector<Vertex> v) {
    Point c = o.frame.center();
    o.frame = vertexBounds(v);
    std::get<Polygon>(o.shape).vertices = std::move(v);
    keepPlace(o, c);
}
void setEndpoints(Object& o, Point a, Point b) {
    Point c = o.frame.center();
    auto& s = std::get<Segment>(o.shape);
    if (s.connector) {                                       // an end that is moved directly comes loose
        auto k = std::make_shared<Connector>(*s.connector);
        if (hypot2(a, s.from) > 1e-9) k->from = {};
        if (hypot2(b, s.to) > 1e-9) k->to = {};
        k->points.clear();
        k->stale = true;
        s.connector = std::move(k);
    }
    s.from = a;
    s.to = b;
    refit(o);
    keepPlace(o, c);
}

}  // namespace dr
