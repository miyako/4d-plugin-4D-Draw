// The plugin's own SVG writer. The same document always gives the same bytes.
#include "Skia.h"
#include "../core/Geometry.h"
#include "../core/Patterns.h"
#include "../core/Text.h"
#include "include/core/SkPathIter.h"
#include <cmath>
#include <map>

namespace dr::render {

std::vector<Rect> patternRects(int pattern);

namespace {

std::string n4(double v) {                                       // at most four decimals, no exponent, no locale
    if (!std::isfinite(v)) v = 0;
    long long k = std::llround(v * 10000);
    std::string s = k < 0 ? "-" : "";
    unsigned long long u = k < 0 ? 0ull - (unsigned long long)k : (unsigned long long)k;
    s += std::to_string(u / 10000);
    if (unsigned f = unsigned(u % 10000)) {
        std::string d = std::to_string(10000 + f).substr(1);
        while (d.back() == '0') d.pop_back();
        s += "." + d;
    }
    return s;
}
std::string escape(std::string_view t) {
    std::string s;
    for (char c : t) {
        if (c == '&') s += "&amp;"; else if (c == '<') s += "&lt;"; else if (c == '>') s += "&gt;"; else if (c == '"') s += "&quot;";
        else if (std::uint8_t(c) >= 0x20 || c == '\n' || c == '\t') s += c;
    }
    return s;
}
std::string hex(std::int32_t rgb) {
    char b[8];
    const char* d = "0123456789ABCDEF";
    b[0] = '#';
    for (int i = 0; i < 6; ++i) b[i + 1] = d[rgb >> (20 - 4 * i) & 15];
    return std::string(b, 7);
}
std::string matrixOf(const Matrix& m) { return "matrix(" + n4(m.a) + " " + n4(m.b) + " " + n4(m.c) + " " + n4(m.d) + " " + n4(m.tx) + " " + n4(m.ty) + ")"; }
bool identity(const Matrix& m) { return m.a == 1 && m.b == 0 && m.c == 0 && m.d == 1 && m.tx == 0 && m.ty == 0; }
std::string data(const std::vector<PathVerb>& path) {
    std::string s;
    auto p = [&](Point k) { s += n4(k.x) + " " + n4(k.y); };
    for (const auto& v : path) switch (v.kind) {
        case PathVerb::move: s += "M"; p(v.p); break;
        case PathVerb::line: s += "L"; p(v.p); break;
        case PathVerb::cubic: s += "C"; p(v.c1); s += " "; p(v.c2); s += " "; p(v.p); break;
        case PathVerb::close: s += "Z"; break;
    }
    return s;
}
std::string data(const SkPath& path) {
    std::string s;
    auto p = [&](SkPoint k) { s += n4(k.x()) + " " + n4(k.y()); };
    SkPathIter it = path.iter();
    while (auto r = it.next()) switch (r->fVerb) {
        case SkPathVerb::kMove: s += "M"; p(r->fPoints[0]); break;
        case SkPathVerb::kLine: s += "L"; p(r->fPoints[1]); break;
        case SkPathVerb::kQuad: s += "Q"; p(r->fPoints[1]); s += " "; p(r->fPoints[2]); break;
        case SkPathVerb::kConic: s += "Q"; p(r->fPoints[1]); s += " "; p(r->fPoints[2]); break;
        case SkPathVerb::kCubic: s += "C"; p(r->fPoints[1]); s += " "; p(r->fPoints[2]); s += " "; p(r->fPoints[3]); break;
        case SkPathVerb::kClose: s += "Z"; break;
    }
    return s;
}

struct Writer {
    std::string defs, body;
    std::map<std::string, std::string> patterns;                  // definition -> id
    std::map<const Bytes*, std::string> images;
    int clips = 0;

    std::string paintOf(int pattern, std::int32_t rgb, const Matrix& m) {
        if (pattern == 2) return "#FFFFFF";
        if (pattern == 3 || !patternBits(pattern)) return hex(rgb);
        std::string t = " width=\"8\" height=\"8\" patternUnits=\"userSpaceOnUse\"";
        if (!identity(m)) t += " patternTransform=\"" + matrixOf(invert(m)) + "\"";
        t += "><path fill=\"#FFFFFF\" d=\"M0 0H8V8H0Z\"/><path fill=\"" + hex(rgb) + "\" d=\"";
        for (const Rect& r : patternRects(pattern)) t += "M" + n4(r.x) + " " + n4(r.y) + "h" + n4(r.width) + "v" + n4(r.height) + "h" + n4(-r.width) + "Z";
        t += "\"/></pattern>\n";
        auto [it, added] = patterns.try_emplace(t, "p" + std::to_string(patterns.size() + 1));
        if (added) defs += "<pattern id=\"" + it->second + "\"" + t;
        return "url(#" + it->second + ")";
    }
    std::string gradient(const Fill& f, const Path& p) {
        Rect b = pathBounds(p, {});
        std::string t;
        if (f.gradient->radial) t = "<radialGradient gradientUnits=\"userSpaceOnUse\" cx=\"" + n4(b.center().x) + "\" cy=\"" + n4(b.center().y) + "\" r=\"" + n4(std::max(0.01, std::hypot(b.width, b.height) / 2)) + "\"";
        else { GradientLine l = gradientLine(*f.gradient, b); t = "<linearGradient gradientUnits=\"userSpaceOnUse\" x1=\"" + n4(l.from.x) + "\" y1=\"" + n4(l.from.y) + "\" x2=\"" + n4(l.to.x) + "\" y2=\"" + n4(l.to.y) + "\""; }
        std::string id = "g" + std::to_string(++clips);
        t += " id=\"" + id + "\">";
        for (const Stop& s : f.gradient->stops) t += "<stop offset=\"" + n4(s.at) + "\" stop-color=\"" + hex(stopColor(f, s)) + "\"/>";
        defs += t + (f.gradient->radial ? "</radialGradient>\n" : "</linearGradient>\n");
        return "url(#" + id + ")";
    }
    void blurred(const SceneItem& i, const std::string& t, bool outlines) {
        const Shadow& s = *i.shadow;
        std::string look = " transform=\"translate(" + n4(s.dx) + " " + n4(s.dy) + ")\" opacity=\"" + n4(s.opacity) + "\"";
        if (s.blur > 0) {
            Rect b = i.kind == SceneItem::Kind::path ? pathBounds(i.path, i.matrix) : pathBounds(rectanglePath(i.box, 0), i.matrix);
            double g = s.blur * 1.5 + (i.line ? i.line->width : 0) + 1;
            std::string id = "s" + std::to_string(++clips);
            defs += "<filter id=\"" + id + "\" filterUnits=\"userSpaceOnUse\" x=\"" + n4(b.x - g) + "\" y=\"" + n4(b.y - g) + "\" width=\"" + n4(b.width + 2 * g) + "\" height=\"" + n4(b.height + 2 * g) + "\"><feGaussianBlur stdDeviation=\"" + n4(s.blur / 2) + "\"/></filter>\n";
            look += " filter=\"url(#" + id + ")\"";
        }
        if (i.outside) {                                           // everything but the shape
            Rect b = pathBounds(i.path, i.matrix);
            double g = s.blur * 1.5 + std::max(std::fabs(s.dx), std::fabs(s.dy)) + 2;
            Path hole = rectanglePath({b.x - g, b.y - g, b.width + 2 * g, b.height + 2 * g}, 0);
            for (PathVerb v : i.path) { v.p = apply(i.matrix, v.p); v.c1 = apply(i.matrix, v.c1); v.c2 = apply(i.matrix, v.c2); hole.push_back(v); }
            std::string id = "c" + std::to_string(++clips);
            defs += "<clipPath id=\"" + id + "\"><path clip-rule=\"evenodd\" d=\"" + data(std::as_const(hole)) + "\"/></clipPath>\n";
            body += "<g clip-path=\"url(#" + id + ")\">\n";
        }
        body += "<g" + look + ">\n";
        SceneItem k = i;
        k.shadow = nullptr;
        if (k.kind == SceneItem::Kind::text) {
            Text x = *k.text;
            x.style.color = s.color;
            for (Run& r : x.runs) r.style.color = s.color;
            k.text = std::make_shared<const Text>(std::move(x));
            text(k, t, outlines);
        } else {
            if (k.fill) { k.fill = Fill{3, s.color, 1}; k.line.reset(); }
            else if (k.line) { k.line->pattern = 3; k.line->color = s.color; k.line->opacity = 1; }
            path(k, t);
        }
        body += i.outside ? "</g>\n</g>\n" : "</g>\n";
    }
    std::string clip(const std::string& d) {
        std::string id = "c" + std::to_string(++clips);
        defs += "<clipPath id=\"" + id + "\"><path d=\"" + d + "\"/></clipPath>\n";
        return " clip-path=\"url(#" + id + ")\"";
    }
    void path(const SceneItem& i, const std::string& t) {
        body += "<path" + t;
        if (i.clipToBox) body += clip(data(rectanglePath(i.box, 0)));
        if (i.fill) { body += " fill=\"" + (i.fill->gradient && i.fill->pattern == 3 ? gradient(*i.fill, i.path) : paintOf(i.fill->pattern, i.fill->color, i.matrix)) + "\""; if (i.fill->opacity < 1) body += " fill-opacity=\"" + n4(i.fill->opacity) + "\""; }
        else body += " fill=\"none\"";
        if (i.line && i.line->width > 0) {
            body += " stroke=\"" + paintOf(i.line->pattern, i.line->color, i.matrix) + "\" stroke-width=\"" + n4(i.line->width) + "\"";
            if (i.line->opacity < 1) body += " stroke-opacity=\"" + n4(i.line->opacity) + "\"";
            if (i.line->style) {
                if (!i.line->style->dash.empty()) { body += " stroke-dasharray=\""; for (double d : i.line->style->dash) body += n4(d) + " "; body.back() = '"'; }
                if (i.line->style->roundCap) body += " stroke-linecap=\"round\"";
                if (i.line->style->roundJoin) body += " stroke-linejoin=\"round\"";
            }
        }
        body += " d=\"" + data(i.path) + "\"/>\n";
    }
    void text(const SceneItem& i, const std::string& t, bool outlines) {
        body += "<g" + t;
        if (i.clipToBox) body += clip(data(rectanglePath(i.box, 0)));
        body += ">\n";
        for (const TextPiece& p : textPieces(*i.text, i.box.width, outlines)) {
            const TextStyle& s = p.style;
            std::string color = hex(s.color), ink = s.style & outline ? " fill=\"none\" stroke=\"" + color + "\" stroke-width=\"" + n4(std::max(0.5, s.size / 24)) + "\"" : " fill=\"" + color + "\"";
            double drop = std::max(1.0, s.size / 14), x = i.box.x + p.x, y = i.box.y + p.baseline;
            if (outlines && !p.outline.isEmpty()) {
                std::string d = data(p.outline);
                auto put = [&](double dx, const std::string& look) { body += "<path" + look + " transform=\"translate(" + n4(i.box.x + dx) + " " + n4(i.box.y + dx) + ")\" d=\"" + d + "\"/>\n"; };
                if (s.style & shadow) put(drop, " fill=\"" + color + "\" fill-opacity=\"0.35\"");
                put(0, ink);
                if (s.style & underline) body += "<path fill=\"" + color + "\" d=\"" + data(rectanglePath({x, y + s.size * 0.1, p.width, std::max(0.5, s.size / 18)}, 0)) + "\"/>\n";
                continue;
            }
            std::u16string content = i.text->content.substr(std::size_t(p.start), std::size_t(p.length));
            if (content.find_first_not_of(u" \t") == std::u16string::npos) continue;
            std::string font = " font-family=\"" + escape(s.font) + "\" font-size=\"" + n4(s.size) + "\"";
            if (s.style & bold) font += " font-weight=\"bold\"";
            if (s.style & italic) font += " font-style=\"italic\"";
            std::string end = " xml:space=\"preserve\">" + escape(toUtf8(content)) + "</text>\n";
            if (s.style & shadow) body += "<text x=\"" + n4(x + drop) + "\" y=\"" + n4(y + drop) + "\"" + font + " fill=\"" + color + "\" fill-opacity=\"0.35\"" + end;
            body += "<text x=\"" + n4(x) + "\" y=\"" + n4(y) + "\"" + font + ink + (s.style & underline ? " text-decoration=\"underline\"" : "") + end;
        }
        body += "</g>\n";
    }
    void picture(const SceneItem& i, const std::string& t) {
        if (i.adjust) {
            auto b = adjusted(i);
            if (!b) return;
            SceneItem k = i;
            k.adjust = nullptr;
            k.image = b;
            k.mime = "image/png";
            k.box = adjustedBox(i);
            picture(k, t);
            return;
        }
        body += "<image" + t + " x=\"" + n4(i.box.x) + "\" y=\"" + n4(i.box.y) + "\" width=\"" + n4(i.box.width) + "\" height=\"" + n4(i.box.height) + "\" preserveAspectRatio=\"none\"";
        if (i.clipToBox) body += clip(data(i.path));
        body += " xlink:href=\"data:" + i.mime + ";base64," + base64(*i.image) + "\"/>\n";
    }
};

}  // namespace

Bytes svg(const Scene& s, const ExportOptions& o, const Bytes* document) {
    Writer w;
    if (o.background) w.body += "<path fill=\"" + hex(*o.background) + "\" d=\"" + data(rectanglePath(s.area, 0)) + "\"/>\n";
    ObjectId open = 0;
    for (const SceneItem& i : s.items) {
        if (i.object != open) {
            if (open) w.body += "</g>\n";
            open = i.object;
            w.body += "<g id=\"dr-" + std::to_string(open) + "\">\n";
            if (!i.name.empty()) w.body += "<title>" + escape(i.name) + "</title>\n";
        }
        std::string t = identity(i.matrix) ? "" : " transform=\"" + matrixOf(i.matrix) + "\"";
        if (i.shadow) w.blurred(i, t, o.textAsPaths);
        else if (i.kind == SceneItem::Kind::path) w.path(i, t);
        else if (i.kind == SceneItem::Kind::text) w.text(i, t, o.textAsPaths);
        else w.picture(i, t);
    }
    if (open) w.body += "</g>\n";
    std::string out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" version=\"1.1\" width=\"" +
        n4(s.area.width) + "\" height=\"" + n4(s.area.height) + "\" viewBox=\"" + n4(s.area.x) + " " + n4(s.area.y) + " " + n4(s.area.width) + " " + n4(s.area.height) + "\">\n";
    if (document && o.embedDocument) out += "<metadata id=\"com.4d.draw.document\">" + escape(std::string_view(reinterpret_cast<const char*>(document->data()), document->size())) + "</metadata>\n";
    if (!w.defs.empty()) out += "<defs>\n" + w.defs + "</defs>\n";
    out += w.body + "</svg>\n";
    return {out.begin(), out.end()};
}

}  // namespace dr::render
