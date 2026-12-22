// Turns simple SVG drawings into native objects. Anything unusual: the picture stays one object.
#include "Skia.h"
#include "../core/Geometry.h"
#include "../core/Json.h"
#include "../core/Text.h"
#include <cctype>
#include <cmath>
#include <map>

namespace dr::render {
namespace {

struct Unsupported {};
using Attributes = std::map<std::string, std::string>;

struct Style { std::string fill = "#000000", stroke = "none", family; double width = 1, fillOpacity = 1, strokeOpacity = 1, size = 16; int text = 0; int anchor = 0; };

std::int32_t color(const std::string& s) {
    static const std::map<std::string, std::int32_t> names{{"black", 0}, {"white", 0xFFFFFF}, {"red", 0xFF0000}, {"green", 0x008000}, {"blue", 0x0000FF}, {"yellow", 0xFFFF00},
        {"gray", 0x808080}, {"grey", 0x808080}, {"orange", 0xFFA500}, {"purple", 0x800080}, {"cyan", 0x00FFFF}, {"magenta", 0xFF00FF}, {"lime", 0x00FF00}, {"navy", 0x000080}, {"silver", 0xC0C0C0}};
    if (auto it = names.find(lower(s)); it != names.end()) return it->second;
    if (s.size() == 7 && s[0] == '#' && s.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos) return std::int32_t(std::stoul(s.substr(1), nullptr, 16));
    if (s.size() == 4 && s[0] == '#' && s.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos) { std::string f{s[1], s[1], s[2], s[2], s[3], s[3]}; return std::int32_t(std::stoul(f, nullptr, 16)); }
    if (s.rfind("rgb(", 0) == 0) { int r = 0, g = 0, b = 0; if (std::sscanf(s.c_str(), "rgb(%d ,%d ,%d )", &r, &g, &b) == 3 && (r | g | b) >= 0 && r < 256 && g < 256 && b < 256) return r << 16 | g << 8 | b; }
    throw Unsupported{};
}
struct Numbers {                                              // commas, spaces, signs and packed decimals
    const std::string& s;
    std::size_t i = 0;
    void skip() { while (i < s.size() && (std::isspace(std::uint8_t(s[i])) || s[i] == ',')) ++i; }
    bool more() { skip(); return i < s.size() && (std::isdigit(std::uint8_t(s[i])) || s[i] == '-' || s[i] == '+' || s[i] == '.'); }
    double next() {
        skip();
        std::size_t a = i;
        bool dot = false;
        if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i;
        while (i < s.size() && (std::isdigit(std::uint8_t(s[i])) || (s[i] == '.' && !dot))) dot |= s[i++] == '.';
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) { ++i; if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i; while (i < s.size() && std::isdigit(std::uint8_t(s[i]))) ++i; }
        std::string t = s.substr(a, i - a);
        if (!t.empty() && t[0] == '+') t.erase(0, 1);
        if (!t.empty() && t[0] == '.') t = "0" + t;
        if (t.rfind("-.", 0) == 0) t = "-0" + t.substr(1);
        if (!t.empty() && t.back() == '.') t.pop_back();
        std::size_t k = t[0] == '-';
        while (t.size() > k + 1 && t[k] == '0' && std::isdigit(std::uint8_t(t[k + 1]))) t.erase(k, 1);
        double v = 0;
        if (!json::parseNumber(t, v)) throw Unsupported{};
        return v;
    }
};
double length(const Attributes& a, const char* k, double fallback = 0) {
    auto it = a.find(k);
    if (it == a.end()) return fallback;
    Numbers n{it->second};
    double v = n.next();
    std::string u = it->second.substr(n.i);
    while (!u.empty() && u.back() == ' ') u.pop_back();
    if (u.empty() || u == "px") return v;
    if (u == "pt") return v * 96 / 72;
    if (u == "in") return v * 96;
    if (u == "cm") return v * 96 / 2.54;
    if (u == "mm") return v * 96 / 25.4;
    throw Unsupported{};
}

struct Importer {
    std::string_view s{};
    std::size_t i = 0;
    std::vector<Object> out;

    static std::string entities(std::string_view t) {
        std::string r;
        for (std::size_t k = 0; k < t.size(); ++k) {
            if (t[k] != '&') { r += t[k]; continue; }
            std::size_t e = t.find(';', k);
            if (e == std::string_view::npos || e - k > 10) throw Unsupported{};
            std::string n(t.substr(k + 1, e - k - 1));
            if (n == "lt") r += '<'; else if (n == "gt") r += '>'; else if (n == "amp") r += '&'; else if (n == "quot") r += '"'; else if (n == "apos") r += '\'';
            else if (n.size() > 1 && n[0] == '#') { bool x = n[1] == 'x' || n[1] == 'X'; std::string d = n.substr(x ? 2 : 1); if (d.empty() || d.find_first_not_of(x ? "0123456789abcdefABCDEF" : "0123456789") != std::string::npos) throw Unsupported{}; appendUtf8(r, std::uint32_t(std::stoul(d, nullptr, x ? 16 : 10))); }
            else throw Unsupported{};
            k = e;
        }
        return r;
    }
    void apply(Style& st, const Attributes& a) {
        auto one = [&](const std::string& k, const std::string& v) {
            auto num = [&] { Numbers n{v}; return n.next(); };
            if (k == "fill") st.fill = v; else if (k == "stroke") st.stroke = v; else if (k == "stroke-width") st.width = length({{"w", v}}, "w");
            else if (k == "fill-opacity") st.fillOpacity = num(); else if (k == "stroke-opacity") st.strokeOpacity = num();
            else if (k == "opacity") { double o = num(); st.fillOpacity *= o; st.strokeOpacity *= o; }
            else if (k == "font-size") st.size = length({{"w", v}}, "w");
            else if (k == "font-family") { st.family = v.substr(0, v.find(',')); std::erase_if(st.family, [](char c) { return c == '"' || c == '\''; }); }
            else if (k == "font-weight") st.text = v == "bold" || v == "700" || v == "800" || v == "900" ? st.text | bold : st.text & ~bold;
            else if (k == "font-style") st.text = v == "italic" || v == "oblique" ? st.text | italic : st.text & ~italic;
            else if (k == "text-anchor") st.anchor = v == "middle" ? 1 : v == "end" ? 2 : 0;
            else if (k == "text-decoration") { if (v == "underline") st.text |= underline; else if (v != "none") throw Unsupported{}; }
            else if (k == "stroke-dasharray" && v != "none") throw Unsupported{};
            else if (k == "clip-path" || k == "mask" || k == "filter" || k == "class" || k == "marker-end" || k == "marker-start") throw Unsupported{};
            else if (k == "display" && v == "none") throw Unsupported{};
        };
        for (const auto& [k, v] : a) if (k != "style") one(k, v);
        if (auto it = a.find("style"); it != a.end()) {
            std::size_t p = 0;
            const std::string& t = it->second;
            while (p < t.size()) {
                std::size_t e = std::min(t.find(';', p), t.size()), c = t.find(':', p);
                if (c < e) {
                    auto trim = [](std::string x) { while (!x.empty() && std::isspace(std::uint8_t(x.front()))) x.erase(0, 1); while (!x.empty() && std::isspace(std::uint8_t(x.back()))) x.pop_back(); return x; };
                    one(trim(t.substr(p, c - p)), trim(t.substr(c + 1, e - c - 1)));
                }
                p = e + 1;
            }
        }
    }
    static Matrix transform(const Attributes& a, Matrix m) {
        auto it = a.find("transform");
        if (it == a.end()) return m;
        const std::string& t = it->second;
        std::size_t p = 0;
        while ((p = t.find_first_not_of(" ,\t\n\r", p)) != std::string::npos) {
            std::size_t b = t.find('(', p), e = t.find(')', p);
            if (b == std::string::npos || e == std::string::npos) throw Unsupported{};
            std::string name = t.substr(p, b - p), args = t.substr(b + 1, e - b - 1);
            while (!name.empty() && name.back() == ' ') name.pop_back();
            std::vector<double> v;
            for (Numbers n{args}; n.more();) v.push_back(n.next());
            Matrix k;
            if (name == "translate" && !v.empty()) k = {1, 0, 0, 1, v[0], v.size() > 1 ? v[1] : 0};
            else if (name == "scale" && !v.empty()) k = {v[0], 0, 0, v.size() > 1 ? v[1] : v[0], 0, 0};
            else if (name == "matrix" && v.size() == 6) k = {v[0], v[1], v[2], v[3], v[4], v[5]};
            else throw Unsupported{};
            m = multiply(m, k);
            p = e + 1;
        }
        if (std::fabs(m.b) > 1e-9 || std::fabs(m.c) > 1e-9 || m.a <= 0 || m.d <= 0) throw Unsupported{};      // upright only
        return m;
    }
    void add(Object o, const Style& st, const Matrix& m, const Attributes& a) {
        if (Fill* f = fillOf(o)) {
            *f = {1, 0, 1};
            if (st.fill != "none") *f = {3, color(st.fill), std::clamp(st.fillOpacity, 0.0, 1.0)};
        }
        if (Line* l = lineOf(o)) {
            *l = {1, 0, 0.25, 1};
            if (st.stroke != "none") *l = {3, color(st.stroke), std::min(1000.0, st.width * std::sqrt(m.a * m.d)), std::clamp(st.strokeOpacity, 0.0, 1.0)};
        }
        if (auto it = a.find("id"); it != a.end()) o.name = it->second.substr(0, 255);
        out.push_back(std::move(o));
        if (out.size() > 20000) throw Unsupported{};
    }
    static Object box(ObjectType t, Rect r, const Matrix& m) {
        Object o;
        o.type = t;
        o.frame = {r.x * m.a + m.tx, r.y * m.d + m.ty, r.width * m.a, r.height * m.d};
        if (!(o.frame.width > 0 && o.frame.height > 0)) throw Unsupported{};
        return o;
    }
    void polygon(std::vector<Vertex> v, bool closed, const Style& st, const Matrix& m, const Attributes& a) {
        for (auto& k : v) { k.x = k.x * m.a + m.tx; k.y = k.y * m.d + m.ty; }
        if (closed && v.size() > 3 && !v[v.size() - 2].control && std::hypot(v.front().x - v.back().x, v.front().y - v.back().y) < 1e-6) v.pop_back();
        if (v.size() < 2) throw Unsupported{};
        if (v.size() == 2) { line(v[0].x, v[0].y, v[1].x, v[1].y, st, {}, a); return; }
        Object o;
        o.type = ObjectType::polygon;
        o.frame = vertexBounds(v);
        o.shape = Polygon{{}, {}, std::move(v), closed, false};
        add(std::move(o), st, m, a);
    }
    void line(double x1, double y1, double x2, double y2, const Style& st, const Matrix& m, const Attributes& a) {
        Object o;
        o.type = ObjectType::line;
        Point p = dr::apply(m, {x1, y1}), q = dr::apply(m, {x2, y2});
        o.frame = {std::min(p.x, q.x), std::min(p.y, q.y), std::fabs(p.x - q.x), std::fabs(p.y - q.y)};
        o.shape = Segment{{}, p, q, {}};
        add(std::move(o), st, m, a);
    }
    void path(const std::string& d, const Style& st, const Matrix& m, const Attributes& a) {
        std::vector<Vertex> v;
        Numbers n{d};
        char c = 0;
        Point at, start, ctrl;
        bool closed = false;
        auto put = [&](double x, double y, bool k) { if (closed) throw Unsupported{}; v.push_back({x, y, k}); };
        for (;;) {
            n.skip();
            if (n.i >= d.size()) break;
            if (std::isalpha(std::uint8_t(d[n.i]))) c = d[n.i++];
            else if (!c) throw Unsupported{};
            bool r = std::islower(std::uint8_t(c));
            double ox = r ? at.x : 0, oy = r ? at.y : 0;
            switch (std::toupper(c)) {
                case 'M': if (!v.empty()) throw Unsupported{}; at = {ox + n.next(), 0}; at.y = oy + n.next(); start = at; put(at.x, at.y, false); c = r ? 'l' : 'L'; break;
                case 'L': at.x = ox + n.next(); at.y = oy + n.next(); put(at.x, at.y, false); break;
                case 'H': at.x = ox + n.next(); put(at.x, at.y, false); break;
                case 'V': at.y = oy + n.next(); put(at.x, at.y, false); break;
                case 'C': case 'S': {
                    Point p1{2 * at.x - ctrl.x, 2 * at.y - ctrl.y};
                    if (std::toupper(c) == 'C') { p1.x = ox + n.next(); p1.y = oy + n.next(); }
                    ctrl.x = ox + n.next(); ctrl.y = oy + n.next();
                    at.x = ox + n.next(); at.y = oy + n.next();
                    put(p1.x, p1.y, true); put(ctrl.x, ctrl.y, true); put(at.x, at.y, false);
                    continue;
                }
                case 'Q': { Point q; q.x = ox + n.next(); q.y = oy + n.next(); Point b = at; at.x = ox + n.next(); at.y = oy + n.next(); put(b.x + (q.x - b.x) * 2 / 3, b.y + (q.y - b.y) * 2 / 3, true); put(at.x + (q.x - at.x) * 2 / 3, at.y + (q.y - at.y) * 2 / 3, true); put(at.x, at.y, false); break; }
                case 'Z': closed = true; at = start; break;
                default: throw Unsupported{};
            }
            ctrl = at;
        }
        polygon(std::move(v), closed, st, m, a);
    }
    void textAt(const std::string& t, const Style& st, const Matrix& m, const Attributes& a) {
        Text k;
        k.content = plainText(toUtf16(t));
        if (k.content.find_first_not_of(u" \n\t") == std::u16string::npos) return;
        k.style = {st.family.empty() || !installed(st.family) ? families().empty() ? "Arial" : installed("Helvetica") ? "Helvetica" : "Arial" : st.family, std::max(1.0, st.size * m.a), st.text, st.fill == "none" ? 0 : color(st.fill)};
        auto l = textEngine().lines(k, 1e6);
        double w = std::ceil(l[0].width) + 1, x = length(a, "x") * m.a + m.tx, y = length(a, "y") * m.d + m.ty;
        k.justify = Justify(st.anchor);
        Object o;
        o.type = ObjectType::text;
        o.frame = {x - (st.anchor == 1 ? w / 2 : st.anchor == 2 ? w : 0), y - l[0].baseline, w, textEngine().height(k, w)};
        o.shape = std::move(k);
        add(std::move(o), st, m, a);
    }
    // Reads elements until the end tag of the parent.
    void content(const Style& parent, const Matrix& m, int depth, const std::string& tag, std::string* text) {
        if (depth > 60) throw Unsupported{};
        while (i < s.size()) {
            std::size_t lt = s.find('<', i);
            if (lt == std::string_view::npos) { i = s.size(); return; }
            if (text) *text += entities(s.substr(i, lt - i));
            i = lt;
            if (s.substr(i, 4) == "<!--") { i = s.find("-->", i); if (i == std::string_view::npos) throw Unsupported{}; i += 3; continue; }
            if (s.substr(i, 2) == "<?") { i = s.find("?>", i); if (i == std::string_view::npos) throw Unsupported{}; i += 2; continue; }
            if (s.substr(i, 2) == "<!") { std::size_t e = s.find('>', i); if (e == std::string_view::npos || s.substr(i, e - i).find('[') != std::string_view::npos) throw Unsupported{}; i = e + 1; continue; }
            if (s.substr(i, 2) == "</") { std::size_t e = s.find('>', i); if (e == std::string_view::npos || tag.empty()) throw Unsupported{}; i = e + 1; return; }
            element(parent, m, depth);
        }
    }
    void element(const Style& parent, const Matrix& m0, int depth) {
        ++i;
        auto name = [&] { std::size_t b = i; while (i < s.size() && !std::isspace(std::uint8_t(s[i])) && s[i] != '>' && s[i] != '/' && s[i] != '=') ++i; return std::string(s.substr(b, i - b)); };
        std::string tag = name();
        Attributes a;
        bool empty = false;
        for (;;) {
            while (i < s.size() && std::isspace(std::uint8_t(s[i]))) ++i;
            if (i >= s.size()) throw Unsupported{};
            if (s[i] == '>') { ++i; break; }
            if (s[i] == '/') { empty = true; ++i; continue; }
            std::string k = name();
            while (i < s.size() && (std::isspace(std::uint8_t(s[i])) || s[i] == '=')) ++i;
            if (k.empty() || i >= s.size() || (s[i] != '"' && s[i] != '\'')) throw Unsupported{};
            std::size_t e = s.find(s[i], i + 1);
            if (e == std::string_view::npos) throw Unsupported{};
            a[k] = entities(s.substr(i + 1, e - i - 1));
            i = e + 1;
        }
        auto skip = [&] { if (!empty) { std::size_t e = s.find("</" + tag, i); if (e == std::string_view::npos) throw Unsupported{}; i = s.find('>', e); if (i == std::string_view::npos) throw Unsupported{}; ++i; } };
        if (tag == "title" || tag == "desc" || tag == "metadata") { skip(); return; }
        Style st = parent;
        apply(st, a);
        Matrix m = transform(a, m0);
        if (tag == "svg") {
            if (depth) throw Unsupported{};
            double w = a.count("width") ? length(a, "width") : 0, h = a.count("height") ? length(a, "height") : 0;
            if (a.count("viewBox")) {
                Numbers n{a["viewBox"]};
                double x = n.next(), y = n.next(), vw = n.next(), vh = n.next();
                if (!(vw > 0 && vh > 0)) throw Unsupported{};
                double k = w > 0 && h > 0 ? std::min(w / vw, h / vh) : 1;
                m = {k, 0, 0, k, -x * k, -y * k};
            }
            if (!empty) content(st, m, depth + 1, tag, nullptr);
        } else if (tag == "g") { if (!empty) content(st, m, depth + 1, tag, nullptr); }
        else if (tag == "defs") { if (!empty) { std::size_t e = s.find("</defs", i); if (e == std::string_view::npos || s.substr(i, e - i).find('<') != std::string_view::npos) throw Unsupported{}; skip(); } }
        else if (tag == "rect") { double r = std::max(length(a, "rx"), length(a, "ry")); Object o = box(ObjectType::rectangle, {length(a, "x"), length(a, "y"), length(a, "width"), length(a, "height")}, m); o.shape = Rectangle{{}, {}, r * m.a}; add(std::move(o), st, m, a); if (!empty) skip(); }
        else if (tag == "circle" || tag == "ellipse") { double rx = tag == "circle" ? length(a, "r") : length(a, "rx"), ry = tag == "circle" ? rx : length(a, "ry"); Object o = box(ObjectType::oval, {length(a, "cx") - rx, length(a, "cy") - ry, 2 * rx, 2 * ry}, m); o.shape = Oval{}; add(std::move(o), st, m, a); if (!empty) skip(); }
        else if (tag == "line") { line(length(a, "x1"), length(a, "y1"), length(a, "x2"), length(a, "y2"), st, m, a); if (!empty) skip(); }
        else if (tag == "polygon" || tag == "polyline") { std::vector<Vertex> v; for (Numbers n{a["points"]}; n.more();) { double x = n.next(), y = n.next(); v.push_back({x, y, false}); } polygon(std::move(v), tag == "polygon", st, m, a); if (!empty) skip(); }
        else if (tag == "path") { path(a["d"], st, m, a); if (!empty) skip(); }
        else if (tag == "text") { std::string t; if (!empty) { std::size_t b = s.find('<', i); if (b == std::string_view::npos || s.substr(b, 2) != "</") throw Unsupported{}; content(st, m, depth + 1, tag, &t); } textAt(t, st, m, a); }
        else throw Unsupported{};
    }
};

}  // namespace

std::vector<Object> svgObjects(const Bytes& b) {
    Importer k;
    k.s = std::string_view(reinterpret_cast<const char*>(b.data()), b.size());
    if (k.s.substr(0, 3) == "\xEF\xBB\xBF") k.i = 3;
    try { k.content({}, {}, 0, "", nullptr); } catch (...) { return {}; }
    return std::move(k.out);
}

}  // namespace dr::render
