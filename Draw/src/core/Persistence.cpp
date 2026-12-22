#include "Persistence.h"
#include "Geometry.h"
#include "Live.h"
#include "Text.h"
#include "Version.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <unordered_set>

namespace dr {

using json::Value;
namespace {

const char* const kTypes[] = {"", "text", "", "picture", "bitmap", "rectangle", "polygon", "oval", "arc", "line", "group"};
const char* const kJustify[] = {"left", "center", "right"};
const char* const kKinds[] = {"", "arrow", "bar"};
const char* const kAt[] = {"none", "start", "end", "both"};
const char* const kDisplay[] = {"scaled", "truncatedCentered", "truncated"};

std::string rgb(std::int32_t c) {
    static const char hex[] = "0123456789ABCDEF";
    std::string s = "#";
    for (int k = 20; k >= 0; k -= 4) s += hex[c >> k & 15];
    return s;
}
Value fillJson(const Fill& f) {
    Value v = Value::object();
    v.append("pattern", f.pattern);
    v.append("color", rgb(f.color));
    if (f.opacity != 1) v.append("opacity", f.opacity);
    if (f.gradient) {
        Value g = Value::object(), a = Value::array();
        g.append("kind", f.gradient->radial ? "radial" : "linear");
        if (!f.gradient->radial) g.append("angle", f.gradient->angle);
        for (const Stop& s : f.gradient->stops) {
            Value k = Value::object();
            k.append("at", s.at);
            if (s.color) k.append("color", rgb(*s.color)); else k.append("shade", s.shade);
            a.push(std::move(k));
        }
        g.append("stops", std::move(a));
        v.append("gradient", std::move(g));
    }
    return v;
}
Value lineJson(const Line& l) {
    Value v = Value::object();
    v.append("pattern", l.pattern);
    v.append("color", rgb(l.color));
    v.append("width", l.width);
    if (l.opacity != 1) v.append("opacity", l.opacity);
    if (l.style) {
        if (!l.style->dash.empty()) { Value a = Value::array(); for (double d : l.style->dash) a.push(d); v.append("dash", std::move(a)); }
        if (l.style->roundCap) v.append("cap", "round");
        if (l.style->roundJoin) v.append("join", "round");
    }
    return v;
}
const char* const kPorts[] = {"auto", "top", "right", "bottom", "left", "center"};
const char* const kRoutes[] = {"straight", "elbow", "curve"};
const char* const kOps[] = {"=", "#", "<", "<=", ">", ">=", "in", "empty"};
const char* const kSets[] = {"fill.color", "fill.pattern", "fill.opacity", "line.color", "line.pattern", "line.opacity", "line.width", "text.color", "text", "level", "hidden", "shadow.color", "shadow.opacity"};
Value shadowJson(const Shadow& s) {
    Value v = Value::object();
    v.append("dx", s.dx);
    v.append("dy", s.dy);
    v.append("blur", s.blur);
    v.append("color", rgb(s.color));
    v.append("opacity", s.opacity);
    return v;
}
Value adjustJson(const Adjust& a) {
    Value v = Value::object();
    if (a.brightness != 0) v.append("brightness", a.brightness);
    if (a.contrast != 0) v.append("contrast", a.contrast);
    if (a.saturation != 0) v.append("saturation", a.saturation);
    if (a.blur != 0) v.append("blur", a.blur);
    if (a.tint) v.append("tint", rgb(*a.tint));
    return v;
}
Value connectorJson(const Connector& c) {
    Value v = Value::object();
    auto end = [&](const char* name, const Attachment& a) {
        if (!a.object) return;
        Value e = Value::object();
        e.append("object", a.object);
        if (a.port == Attachment::Port::custom) { Value p = Value::object(); p.append("x", a.x); p.append("y", a.y); e.append("port", std::move(p)); }
        else if (a.port != Attachment::Port::automatic) e.append("port", kPorts[int(a.port)]);
        if (a.gap != 0) e.append("gap", a.gap);
        v.append(name, std::move(e));
    };
    end("from", c.from);
    end("to", c.to);
    v.append("route", kRoutes[int(c.route)]);
    if (c.bend != 0.5) v.append("bend", c.bend);
    if (!c.points.empty()) {
        Value a = Value::array();
        for (Point p : c.points) { Value k = Value::object(); k.append("x", p.x); k.append("y", p.y); a.push(std::move(k)); }
        v.append("points", std::move(a));
    }
    return v;
}
Value dataJson(const DataLink& d) {
    Value v = Value::object();
    if (!d.source.empty()) v.append("source", d.source);
    if (!d.key.isNull()) v.append("key", d.key);
    if (d.rules.empty()) return v;
    Value a = Value::array();
    for (const Rule& r : d.rules) {
        Value k = Value::object();
        k.append("set", kSets[int(r.set)]);
        if (!r.when.empty()) {
            Value w = Value::array();
            for (const Condition& c : r.when) {
                Value e = Value::object();
                e.append("field", c.field);
                e.append("op", kOps[int(c.op)]);
                if (c.op != Condition::Op::empty) e.append("value", c.value);
                w.push(std::move(e));
            }
            k.append("when", std::move(w));
        }
        if (r.field.empty()) k.append("value", r.value);
        else {
            k.append("field", r.field);
            if (!r.scale.empty()) {
                Value s = Value::object(), from = Value::array(), to = Value::array();
                for (const auto& [x, y] : r.scale) { from.push(x); to.push(y); }
                s.append("from", std::move(from));
                s.append("to", std::move(to));
                k.append("scale", std::move(s));
            }
        }
        a.push(std::move(k));
    }
    v.append("rules", std::move(a));
    return v;
}
bool hasEffects(const Fill* f, const Line* l) { return (f && f->gradient) || (l && l->style); }
bool needsVersion2(const Object& o) {
    if (o.shadow || o.data || hasEffects(fillOf(o), lineOf(o))) return true;
    if (auto* s = std::get_if<Segment>(&o.shape)) return s->connector != nullptr;
    if (auto* p = std::get_if<Picture>(&o.shape)) return p->adjust || p->cornerRadius != 0;
    if (auto* g = std::get_if<Group>(&o.shape)) return std::any_of(g->children.begin(), g->children.end(), [](const ObjectPtr& c) { return needsVersion2(*c); });
    return false;
}
Value endmarksJson(const Endmarks& e) {
    Value v = Value::object();
    v.append("kind", kKinds[int(e.kind)]);
    v.append("at", kAt[int(e.at)]);
    return v;
}
Value styleJson(const TextStyle& s) {
    Value v = Value::object();
    v.append("font", s.font);
    v.append("size", s.size);
    if (s.style & bold) v.append("bold", true);
    if (s.style & italic) v.append("italic", true);
    if (s.style & underline) v.append("underline", true);
    if (s.style & outline) v.append("outline", true);
    if (s.style & shadow) v.append("shadow", true);
    v.append("color", rgb(s.color));
    return v;
}
Value referenceJson(const Reference& r) {
    Value v = Value::object();
    v.append("at", r.at);
    if (r.kind == Reference::Kind::field) {
        v.append("kind", "field");
        v.append("table", r.table);
        v.append("field", r.field);
        if (!r.tableName.empty()) v.append("tableName", r.tableName);
        if (!r.fieldName.empty()) v.append("fieldName", r.fieldName);
    } else {
        v.append("kind", "expression");
        v.append("expression", r.expression);
    }
    if (!r.format.empty()) v.append("format", r.format);
    return v;
}
Value textJson(const Text& t) {
    Value v = Value::object();
    v.append("content", toUtf8(t.content));
    v.append("style", styleJson(t.style));
    v.append("justification", kJustify[int(t.justify)]);
    v.append("fixedFrame", t.fixedFrame);
    v.append("expandUp", t.expandUp);
    if (!t.runs.empty()) {
        Value a = Value::array();
        for (const Run& r : t.runs) {
            Value o = Value::object();
            o.append("start", r.start);
            o.append("length", r.length);
            o.append("style", styleJson(r.style));
            a.push(std::move(o));
        }
        v.append("runs", std::move(a));
    }
    if (!t.references.empty()) {
        Value a = Value::array();
        for (const Reference& r : t.references) a.push(referenceJson(r));
        v.append("references", std::move(a));
    }
    return v;
}
Value pointsObject(std::initializer_list<std::pair<const char*, double>> l) {
    Value v = Value::object();
    for (const auto& [k, n] : l) v.append(k, n);
    return v;
}

void collectResources(const Object& o, std::unordered_set<std::string>& used) {
    if (auto* p = std::get_if<Picture>(&o.shape)) { if (!p->resource.empty()) used.insert(p->resource); }
    else if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) collectResources(*c, used);
}

}  // namespace

std::string generatorName() { return std::string("4D Draw ") + kVersion; }

Value toJson(const Object& o) {
    Value v = Value::object();
    v.append("id", o.id);
    v.append("type", kTypes[int(o.type)]);
    if (!o.name.empty()) v.append("name", o.name);
    if (o.refnum) v.append("refnum", o.refnum);
    v.append("frame", pointsObject({{"x", o.frame.x}, {"y", o.frame.y}, {"width", o.frame.width}, {"height", o.frame.height}}));
    if (o.rotation != 0) v.append("rotation", o.rotation);
    if (o.flipH) v.append("flipH", true);
    if (o.flipV) v.append("flipV", true);
    if (o.hidden) v.append("hidden", true);
    if (o.background) v.append("background", true);
    if (!o.handles) v.append("handles", false);
    if (o.locks) v.append("locks", o.locks);
    if (o.shadow) v.append("shadow", shadowJson(*o.shadow));
    if (o.data) v.append("data", dataJson(*o.data));
    if (const Fill* f = fillOf(o)) v.append("fill", fillJson(*f));
    if (const Line* l = lineOf(o)) v.append("line", lineJson(*l));
    if (auto* r = std::get_if<Rectangle>(&o.shape)) v.append("cornerRadius", r->cornerRadius);
    else if (auto* a = std::get_if<Arc>(&o.shape)) v.append("arc", pointsObject({{"start", a->start}, {"length", a->length}}));
    else if (auto* s = std::get_if<Segment>(&o.shape)) {
        v.append("endpoints", pointsObject({{"x1", s->from.x}, {"y1", s->from.y}, {"x2", s->to.x}, {"y2", s->to.y}}));
        v.append("endmarks", endmarksJson(s->endmarks));
        if (s->connector) v.append("connector", connectorJson(*s->connector));
    } else if (auto* p = std::get_if<Polygon>(&o.shape)) {
        Value a = Value::array();
        for (const Vertex& x : p->vertices) {
            Value k = pointsObject({{"x", x.x}, {"y", x.y}});
            if (x.control) k.append("control", true);
            a.push(std::move(k));
        }
        v.append("vertices", std::move(a));
        v.append("closed", p->closed);
        v.append("smooth", p->smooth);
    } else if (auto* t = std::get_if<Text>(&o.shape)) v.append("text", textJson(*t));
    else if (auto* q = std::get_if<Picture>(&o.shape)) {
        Value k = Value::object();
        if (!q->resource.empty()) k.append("resource", q->resource);
        k.append("display", kDisplay[int(q->display)]);
        if (q->reference) k.append("reference", referenceJson(*q->reference));
        if (q->adjust) k.append("adjust", adjustJson(*q->adjust));
        if (q->cornerRadius != 0) k.append("cornerRadius", q->cornerRadius);
        v.append("picture", std::move(k));
    } else if (auto* g = std::get_if<Group>(&o.shape)) {
        Value a = Value::array();
        for (const auto& c : g->children) a.push(toJson(*c));
        v.append("children", std::move(a));
    }
    return v;
}

Value toJson(const Snapshot& s) {
    const Settings& t = s.settings;
    Value v = Value::object(), g = Value::object(), k;
    v.append("format", kFormatName);
    // The lowest version that can hold the drawing, so that older plug-ins can open it.
    bool effects = hasEffects(&t.defaults.fill, &t.defaults.line) || std::any_of(s.objects.begin(), s.objects.end(), [](const ObjectPtr& o) { return needsVersion2(*o); });
    v.append("version", effects ? 2 : 1);
    v.append("generator", generatorName());
    v.append("nextId", s.nextId);
    g.append("width", t.width);
    g.append("height", t.height);
    k = pointsObject({{"paperWidth", t.page.paperWidth}, {"paperHeight", t.page.paperHeight}, {"left", t.page.left}, {"top", t.page.top}, {"right", t.page.right}, {"bottom", t.page.bottom}});
    k.append("landscape", t.page.landscape);
    g.append("page", std::move(k));
    g.append("origin", pointsObject({{"x", t.origin.x}, {"y", t.origin.y}}));
    k = Value::object();
    k.append("baseUnit", t.ruler.baseUnit);
    k.append("scaleUnit", t.ruler.scaleUnit);
    k.append("baseValue", t.ruler.baseValue);
    k.append("scaleValue", t.ruler.scaleValue);
    k.append("divisions", t.ruler.divisions);
    k.append("linesThroughObjects", t.ruler.linesThroughObjects);
    k.append("fractions", t.ruler.fractions);
    k.append("grid", t.ruler.grid);
    k.append("snap", t.ruler.snap);
    g.append("ruler", std::move(k));
    g.append("display", t.display);
    g.append("coordinatePanel", t.coordinatePanel);
    g.append("drawFromCenter", t.drawFromCenter);
    g.append("showValues", t.showValues);
    k = Value::object();
    k.append("printLeftToRight", t.preferences.leftToRight);
    k.append("openAsObjects", t.preferences.openAsObjects);
    k.append("lockAlerts", t.preferences.lockAlerts);
    k.append("autoScroll", t.preferences.autoScroll);
    k.append("variableFrame", t.preferences.variableFrame);
    k.append("confirm", t.preferences.confirm);
    k.append("saveMethod", t.preferences.saveMethod);
    g.append("preferences", std::move(k));
    k = Value::object();
    k.append("name", t.defaults.name);
    k.append("refnum", t.defaults.refnum);
    k.append("fill", fillJson(t.defaults.fill));
    k.append("line", lineJson(t.defaults.line));
    k.append("cornerRadius", t.defaults.cornerRadius);
    k.append("endmarks", endmarksJson(t.defaults.endmarks));
    k.append("textStyle", styleJson(t.defaults.textStyle));
    k.append("justification", kJustify[int(t.defaults.justify)]);
    k.append("fixedFrame", t.defaults.fixedFrame);
    k.append("expandUp", t.defaults.expandUp);
    g.append("defaults", std::move(k));
    v.append("settings", std::move(g));
    Value a = Value::array();
    std::unordered_set<std::string> used;
    for (const auto& o : s.objects) { a.push(toJson(*o)); collectResources(*o, used); }
    v.append("objects", std::move(a));
    if (!used.empty()) {
        Value r = Value::object();
        for (const auto& [key, res] : s.resources) {
            if (!used.count(key) || !res.bytes) continue;
            Value e = Value::object();
            e.append("mime", res.mime);
            e.append("width", res.width);
            e.append("height", res.height);
            e.append("sha256", sha256(*res.bytes));
            e.append("data", base64(*res.bytes));
            r.append(key, std::move(e));
        }
        if (r.size()) v.append("resources", std::move(r));
    }
    return v;
}

// ---- reading ---------------------------------------------------------------------------------

namespace {

struct Reader {
    std::vector<Issue> issues;
    std::unordered_set<ObjectId> ids;
    std::unordered_map<std::string, std::string> keys;        // file key -> resource key
    std::int32_t count = 0;
    std::int32_t highest = 0;
    int version = kFormatVersion;

    bool bad(const std::string& at, std::string message) {
        if (issues.size() < 100) issues.push_back({at, std::move(message)});
        return false;
    }
    bool isObject(const Value& v, const std::string& at, std::initializer_list<const char*> required, const std::vector<const char*>& optional) {
        if (!v.isObject()) return bad(at, "must be an object");
        bool ok = true;
        for (const char* k : required) if (!v.has(k)) ok = bad(at, std::string("missing property '") + k + "'");
        for (const auto& m : v.members()) {
            auto is = [&](const char* k) { return m.first == k; };
            if (!std::any_of(required.begin(), required.end(), is) && !std::any_of(optional.begin(), optional.end(), is)) ok = bad(at + "/" + m.first, "unknown property");
        }
        return ok;
    }
    void number(const Value& p, const char* k, const std::string& at, double& out, double lo = -1e9, double hi = 1e9, bool openLow = false, bool openHigh = false) {
        const Value* v = p.find(k);
        if (!v) return;
        double n = v->number();
        if (!v->isNumber()) { bad(at + "/" + k, "must be a number"); return; }
        if (n < lo || n > hi || (openLow && n == lo) || (openHigh && n == hi)) { bad(at + "/" + k, "out of range"); return; }
        out = n;
    }
    void integer(const Value& p, const char* k, const std::string& at, std::int32_t& out, double lo = -2147483648.0, double hi = 2147483647.0) {
        const Value* v = p.find(k);
        if (!v) return;
        if (!v->isInteger()) { bad(at + "/" + k, "must be an integer"); return; }
        if (v->number() < lo || v->number() > hi) { bad(at + "/" + k, "out of range"); return; }
        out = std::int32_t(v->number());
    }
    void boolean(const Value& p, const char* k, const std::string& at, bool& out) {
        const Value* v = p.find(k);
        if (!v) return;
        if (!v->isBool()) { bad(at + "/" + k, "must be true or false"); return; }
        out = v->boolean();
    }
    void string(const Value& p, const char* k, const std::string& at, std::string& out) {
        const Value* v = p.find(k);
        if (!v) return;
        if (!v->isString()) { bad(at + "/" + k, "must be a string"); return; }
        out = v->string();
    }
    template <std::size_t N> void choice(const Value& p, const char* k, const std::string& at, int& out, const char* const (&names)[N]) {
        const Value* v = p.find(k);
        if (!v) return;
        if (v->isString() && !v->string().empty())
            for (std::size_t i = 0; i < N; ++i) if (v->string() == names[i]) { out = int(i); return; }
        bad(at + "/" + k, "is not one of the allowed values");
    }
    void color(const Value& p, const std::string& at, std::int32_t& out) {
        rgbAt(p, "color", at, out);
    }
    void rgbAt(const Value& p, const char* k, const std::string& at, std::int32_t& out) {
        const Value& v = p[k];
        const std::string& s = v.string();
        std::int32_t c = 0;
        bool ok = v.isString() && s.size() == 7 && s[0] == '#';
        for (std::size_t i = 1; ok && i < 7; ++i) {
            char h = s[i];
            if (h >= '0' && h <= '9') c = c << 4 | (h - '0');
            else if (h >= 'A' && h <= 'F') c = c << 4 | (h - 'A' + 10);
            else ok = false;
        }
        if (ok) out = c; else bad(at + "/" + k, "must match #RRGGBB");
    }
    void fill(const Value& v, const std::string& at, Fill& f) {
        if (!isObject(v, at, {"pattern", "color"}, version >= 2 ? std::vector<const char*>{"opacity", "gradient"} : std::vector<const char*>{"opacity"})) return;
        integer(v, "pattern", at, f.pattern, 1, 36);
        color(v, at, f.color);
        number(v, "opacity", at, f.opacity, 0, 1);
        if (v.has("gradient")) gradient(v["gradient"], at + "/gradient", f);
    }
    void gradient(const Value& v, const std::string& at, Fill& f) {
        if (!isObject(v, at, {"kind", "stops"}, {"angle"})) return;
        static const char* const kinds[] = {"linear", "radial"};
        Gradient g;
        int k = 0;
        choice(v, "kind", at, k, kinds);
        g.radial = k == 1;
        number(v, "angle", at, g.angle, 0, 360, false, true);
        const Value& a = v["stops"];
        if (!a.isArray() || a.size() < 2 || a.size() > 8) { bad(at + "/stops", "must be an array of 2 to 8 stops"); return; }
        for (std::size_t i = 0; i < a.size(); ++i) {
            std::string p = at + "/stops/" + std::to_string(i);
            const Value& e = a.items()[i];
            Stop s;
            if (!isObject(e, p, {"at"}, {"color", "shade"})) continue;
            if (e.has("color") == e.has("shade")) bad(p, "needs either a color or a shade");
            number(e, "at", p, s.at, 0, 1);
            number(e, "shade", p, s.shade, -1, 1);
            if (e.has("color")) { std::int32_t c = 0; rgbAt(e, "color", p, c); s.color = c; }
            if (!g.stops.empty() && s.at < g.stops.back().at) bad(p + "/at", "must not be less than the stop before");
            g.stops.push_back(s);
        }
        f.gradient = std::make_shared<const Gradient>(std::move(g));
    }
    void shadowOf(const Value& v, const std::string& at, Object& o) {
        if (!isObject(v, at, {}, {"dx", "dy", "blur", "color", "opacity"})) return;
        Shadow s;
        number(v, "dx", at, s.dx, -1000, 1000);
        number(v, "dy", at, s.dy, -1000, 1000);
        number(v, "blur", at, s.blur, 0, 200);
        if (v.has("color")) rgbAt(v, "color", at, s.color);
        number(v, "opacity", at, s.opacity, 0, 1);
        o.shadow = std::make_shared<const Shadow>(s);
    }
    void attachment(const Value& p, const char* k, const std::string& at, Attachment& a) {
        const Value* v = p.find(k);
        if (!v) return;
        std::string q = at + "/" + k;
        if (!isObject(*v, q, {"object"}, {"port", "gap"})) return;
        integer(*v, "object", q, a.object, 1);
        number(*v, "gap", q, a.gap, 0, 1000);
        const Value& r = (*v)["port"];
        if (r.isObject()) {
            a.port = Attachment::Port::custom;
            if (isObject(r, q + "/port", {"x", "y"}, {})) { number(r, "x", q + "/port", a.x, 0, 1); number(r, "y", q + "/port", a.y, 0, 1); }
        } else { int n = 0; choice(*v, "port", q, n, kPorts); a.port = Attachment::Port(n); }
    }
    void connector(const Value& v, const std::string& at, Segment& s) {
        if (!isObject(v, at, {}, {"from", "to", "route", "bend", "points"})) return;
        Connector c;
        attachment(v, "from", at, c.from);
        attachment(v, "to", at, c.to);
        if (c.from.object && c.from.object == c.to.object) bad(at + "/to/object", "must be another object");
        int r = 0;
        choice(v, "route", at, r, kRoutes);
        c.route = Connector::Route(r);
        number(v, "bend", at, c.bend, 0, 1);
        const Value& a = v["points"];
        if (v.has("points")) {
            if (!a.isArray() || a.size() < 2 || a.size() > 12 || (r == 2 && a.size() != 4)) bad(at + "/points", "is not a route");
            else for (std::size_t i = 0; i < a.size(); ++i) {
                std::string p = at + "/points/" + std::to_string(i);
                Point k;
                if (isObject(a.items()[i], p, {"x", "y"}, {})) { number(a.items()[i], "x", p, k.x); number(a.items()[i], "y", p, k.y); }
                c.points.push_back(k);
            }
            if (r == 0) c.points.clear();
        }
        // The ends win over a route that disagrees.
        if (!c.points.empty()) { c.points.front() = s.from; c.points.back() = s.to; }
        else if (r) c.stale = true;
        s.connector = std::make_shared<const Connector>(std::move(c));
    }
    void data(const Value& v, const std::string& at, Object& o) {
        if (!isObject(v, at, {}, {"source", "key", "rules"})) return;
        DataLink d;
        string(v, "source", at, d.source);
        if (v.has("key")) { d.key = v["key"]; if (rowKey(d.key).empty()) bad(at + "/key", "must be a number or a string"); }
        if (const Value* a = v.find("rules")) {
            if (!a->isArray() || a->size() > kMaxRules) { bad(at + "/rules", "must be an array of at most 64 rules"); return; }
            for (std::size_t i = 0; i < a->size(); ++i) {
                Rule r;
                rule(a->items()[i], at + "/rules/" + std::to_string(i), r);
                d.rules.push_back(std::move(r));
            }
        }
        o.data = std::make_shared<const DataLink>(std::move(d));
    }
    void rule(const Value& v, const std::string& at, Rule& r) {
        if (!isObject(v, at, {"set"}, {"when", "value", "field", "scale"})) return;
        int k = 0;
        choice(v, "set", at, k, kSets);
        r.set = Rule::Set(k);
        if (v.has("value") == v.has("field")) bad(at, "needs either a value or a field");
        r.value = v["value"];
        if (v.has("value") && (r.value.isNull() || r.value.isArray() || r.value.isObject())) bad(at + "/value", "must be a text, a number or a boolean");
        string(v, "field", at, r.field);
        if (v.has("field") && r.field.empty()) bad(at + "/field", "must not be empty");
        const Value& w = v["when"];
        if (v.has("when") && (!w.isArray() || w.size() > 16)) bad(at + "/when", "must be an array of at most 16 conditions");
        else for (std::size_t i = 0; i < w.items().size(); ++i) {
            std::string p = at + "/when/" + std::to_string(i);
            const Value& e = w.items()[i];
            Condition c;
            if (!isObject(e, p, {"field", "op"}, {"value"})) continue;
            string(e, "field", p, c.field);
            int op = 0;
            choice(e, "op", p, op, kOps);
            c.op = Condition::Op(op);
            c.value = e["value"];
            bool list = c.op == Condition::Op::in;
            if (c.op == Condition::Op::empty ? e.has("value") : !e.has("value") || c.value.isNull() || c.value.isObject() || c.value.isArray() != list) bad(p + "/value", "does not fit the operator");
            r.when.push_back(std::move(c));
        }
        if (!v.has("scale")) return;
        const Value &s = v["scale"], &from = s["from"], &to = s["to"];
        std::string p = at + "/scale";
        if (!isObject(s, p, {"from", "to"}, {})) return;
        if (r.field.empty() || !from.isArray() || !to.isArray() || from.size() < 2 || from.size() > 16 || from.size() != to.size()) { bad(p, "needs a field and 2 to 16 stops in both arrays"); return; }
        for (std::size_t i = 0; i < from.size(); ++i) {
            const Value &x = from.items()[i], &y = to.items()[i];
            std::int32_t c = 0;
            if (!x.isNumber() || (i && x.number() <= from.items()[i - 1].number())) bad(p + "/from", "must be rising numbers");
            if (y.type() != to.items()[0].type() || !(y.isNumber() || (y.isString() && parseColor(y.string(), c)))) bad(p + "/to", "must be colors or numbers");
            r.scale.push_back({x.number(), y});
        }
    }
    void line(const Value& v, const std::string& at, Line& l) {
        if (!isObject(v, at, {"pattern", "color", "width"}, version >= 2 ? std::vector<const char*>{"opacity", "dash", "cap", "join"} : std::vector<const char*>{"opacity"})) return;
        integer(v, "pattern", at, l.pattern, 1, 36);
        color(v, at, l.color);
        number(v, "width", at, l.width, 0, 1000);
        number(v, "opacity", at, l.opacity, 0, 1);
        LineStyle s;
        if (const Value* a = v.find("dash")) {
            double sum = 0;
            if (!a->isArray() || a->size() < 2 || a->size() > 8) bad(at + "/dash", "must be an array of 2 to 8 lengths");
            else for (const Value& d : a->items()) { if (!d.isNumber() || d.number() < 0 || d.number() > 1000) bad(at + "/dash", "lengths must be from 0 to 1000"); s.dash.push_back(d.number()); sum += d.number(); }
            if (!s.dash.empty() && sum < 0.1) bad(at + "/dash", "is too short");
        }
        static const char* const caps[] = {"butt", "round"};
        static const char* const joins[] = {"miter", "round"};
        int c = 0, j = 0;
        choice(v, "cap", at, c, caps);
        choice(v, "join", at, j, joins);
        s.roundCap = c == 1;
        s.roundJoin = j == 1;
        if (!(s == LineStyle{})) l.style = std::make_shared<const LineStyle>(std::move(s));
    }
    void endmarks(const Value& v, const std::string& at, Endmarks& e) {
        if (!isObject(v, at, {"kind", "at"}, {})) return;
        int k = int(e.kind), a = int(e.at);
        choice(v, "kind", at, k, kKinds);
        choice(v, "at", at, a, kAt);
        e.kind = EndmarkKind(k);
        e.at = EndmarkAt(a);
    }
    void style(const Value& v, const std::string& at, TextStyle& s) {
        if (!isObject(v, at, {"font", "size", "color"}, {"bold", "italic", "underline", "outline", "shadow"})) return;
        string(v, "font", at, s.font);
        if (s.font.empty()) bad(at + "/font", "must not be empty");
        number(v, "size", at, s.size, 1, 32767);
        color(v, at, s.color);
        static const std::pair<const char*, int> bits[] = {{"bold", bold}, {"italic", italic}, {"underline", underline}, {"outline", outline}, {"shadow", shadow}};
        s.style = 0;
        for (const auto& [k, bit] : bits) { bool on = false; boolean(v, k, at, on); if (on) s.style |= bit; }
    }
    void reference(const Value& v, const std::string& at, Reference& r) {
        if (!isObject(v, at, {"at", "kind"}, {"table", "field", "tableName", "fieldName", "expression", "format"})) return;
        integer(v, "at", at, r.at, 0);
        static const char* const kinds[] = {"field", "expression"};
        int k = 0;
        choice(v, "kind", at, k, kinds);
        r.kind = k ? Reference::Kind::expression : Reference::Kind::field;
        for (const char* need : k ? std::initializer_list<const char*>{"expression"} : std::initializer_list<const char*>{"table", "field"})
            if (!v.has(need)) bad(at, std::string("missing property '") + need + "'");
        integer(v, "table", at, r.table);
        integer(v, "field", at, r.field);
        string(v, "tableName", at, r.tableName);
        string(v, "fieldName", at, r.fieldName);
        string(v, "expression", at, r.expression);
        string(v, "format", at, r.format);
    }
    void text(const Value& v, const std::string& at, Text& t) {
        if (!isObject(v, at, {"content", "style", "justification", "fixedFrame", "expandUp"}, {"runs", "references"})) return;
        std::string content;
        string(v, "content", at, content);
        t.content = toUtf16(content);
        style(v["style"], at + "/style", t.style);
        int j = 0;
        choice(v, "justification", at, j, kJustify);
        t.justify = Justify(j);
        boolean(v, "fixedFrame", at, t.fixedFrame);
        boolean(v, "expandUp", at, t.expandUp);
        std::int32_t n = std::int32_t(t.content.size());
        if (const Value* a = v.find("runs")) {
            if (!a->isArray()) bad(at + "/runs", "must be an array");
            std::int32_t end = 0;
            for (std::size_t i = 0; i < a->items().size(); ++i) {
                std::string p = at + "/runs/" + std::to_string(i);
                const Value& e = a->items()[i];
                Run r;
                if (!isObject(e, p, {"start", "length", "style"}, {})) continue;
                integer(e, "start", p, r.start, 0);
                integer(e, "length", p, r.length, 1);
                style(e["style"], p + "/style", r.style);
                if (r.start < end || std::int64_t(r.start) + r.length > n) { bad(p, "runs must be sorted, separate and inside the text"); continue; }
                end = r.start + r.length;
                t.runs.push_back(std::move(r));
            }
            normalizeRuns(t);
        }
        if (const Value* a = v.find("references")) {
            if (!a->isArray()) bad(at + "/references", "must be an array");
            std::int32_t last = -1;
            for (std::size_t i = 0; i < a->items().size(); ++i) {
                std::string p = at + "/references/" + std::to_string(i);
                Reference r;
                std::size_t before = issues.size();
                reference(a->items()[i], p, r);
                if (issues.size() != before) continue;
                if (r.at <= last || r.at >= n || t.content[std::size_t(r.at)] != kReferenceChar) { bad(p + "/at", "must be the position of a U+FFFC character, in order"); continue; }
                last = r.at;
                t.references.push_back(std::move(r));
            }
        }
        std::size_t marks = std::size_t(std::count(t.content.begin(), t.content.end(), kReferenceChar));
        if (marks != t.references.size() && issues.empty()) bad(at + "/content", "every U+FFFC character needs a reference");
    }

    std::shared_ptr<Object> object(const Value& v, const std::string& at, int depth, const std::map<std::string, Resource>& resources) {
        auto o = std::make_shared<Object>();
        std::size_t before = issues.size();
        if (!v.isObject()) { bad(at, "must be an object"); return nullptr; }
        if (++count > std::int32_t(kMaxObjects)) { if (count == std::int32_t(kMaxObjects) + 1) bad(at, "too many objects"); return nullptr; }
        int type = 0;
        choice(v, "type", at, type, kTypes);
        o->type = ObjectType(type);
        // The new properties are unknown in version 1.
        std::vector<const char*> common{"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"};
        if (version >= 2) { common.push_back("data"); if (o->type != ObjectType::group) common.push_back("shadow"); if (o->type == ObjectType::line) common.push_back("connector"); }
        switch (o->type) {
            using enum ObjectType;
            case text: isObject(v, at, {"id", "type", "frame", "text"}, common); break;
            case picture: case bitmap: isObject(v, at, {"id", "type", "frame", "picture"}, common); break;
            case rectangle: isObject(v, at, {"id", "type", "frame", "fill", "line", "cornerRadius"}, common); break;
            case oval: isObject(v, at, {"id", "type", "frame", "fill", "line"}, common); break;
            case arc: isObject(v, at, {"id", "type", "frame", "fill", "line", "arc"}, common); break;
            case polygon: isObject(v, at, {"id", "type", "frame", "fill", "line", "vertices", "closed", "smooth"}, common); break;
            case line: isObject(v, at, {"id", "type", "frame", "line", "endpoints", "endmarks"}, common); break;
            case group: isObject(v, at, {"id", "type", "frame", "children"}, common); break;
            default: return nullptr;
        }
        integer(v, "id", at, o->id, 1);
        if (o->id && !ids.insert(o->id).second) bad(at + "/id", "is used twice");
        highest = std::max(highest, o->id);
        string(v, "name", at, o->name);
        if (toUtf16(o->name).size() > 255) bad(at + "/name", "is longer than 255 characters");
        integer(v, "refnum", at, o->refnum);
        const Value& f = v["frame"];
        if (isObject(f, at + "/frame", {"x", "y", "width", "height"}, {})) {
            number(f, "x", at + "/frame", o->frame.x);
            number(f, "y", at + "/frame", o->frame.y);
            number(f, "width", at + "/frame", o->frame.width, 0);
            number(f, "height", at + "/frame", o->frame.height, 0);
        }
        number(v, "rotation", at, o->rotation, 0, 360, false, true);
        boolean(v, "flipH", at, o->flipH);
        boolean(v, "flipV", at, o->flipV);
        boolean(v, "hidden", at, o->hidden);
        boolean(v, "background", at, o->background);
        boolean(v, "handles", at, o->handles);
        std::int32_t locks = 0;
        integer(v, "locks", at, locks, 0, 67108863);
        o->locks = std::uint32_t(locks);
        Fill fl;
        Line ln;
        if (v.has("fill")) fill(v["fill"], at + "/fill", fl);
        if (v.has("line")) line(v["line"], at + "/line", ln);
        if (version >= 2 && v.has("shadow")) shadowOf(v["shadow"], at + "/shadow", *o);
        if (version >= 2 && v.has("data")) data(v["data"], at + "/data", *o);
        switch (o->type) {
            case ObjectType::text: { Text t; text(v["text"], at + "/text", t); o->shape = std::move(t); break; }
            case ObjectType::rectangle: { Rectangle r{fl, ln, 0}; number(v, "cornerRadius", at, r.cornerRadius, 0); o->shape = r; break; }
            case ObjectType::oval: o->shape = Oval{fl, ln}; break;
            case ObjectType::arc: {
                Arc a{fl, ln, 0, 90};
                std::string p = at + "/arc";
                if (isObject(v["arc"], p, {"start", "length"}, {})) {
                    number(v["arc"], "start", p, a.start, 0, 360, false, true);
                    number(v["arc"], "length", p, a.length, 0, 360, true, true);
                }
                o->shape = a;
                break;
            }
            case ObjectType::line: {
                Segment s;
                s.line = ln;
                std::string p = at + "/endpoints";
                const Value& e = v["endpoints"];
                if (isObject(e, p, {"x1", "y1", "x2", "y2"}, {})) { number(e, "x1", p, s.from.x); number(e, "y1", p, s.from.y); number(e, "x2", p, s.to.x); number(e, "y2", p, s.to.y); }
                endmarks(v["endmarks"], at + "/endmarks", s.endmarks);
                // The geometry wins over a frame that disagrees.
                o->frame = {std::min(s.from.x, s.to.x), std::min(s.from.y, s.to.y), std::fabs(s.from.x - s.to.x), std::fabs(s.from.y - s.to.y)};
                if (version >= 2 && v.has("connector")) {
                    connector(v["connector"], at + "/connector", s);
                    o->rotation = 0;
                    o->flipH = o->flipV = false;
                    o->frame = pathBounds(segmentPath(s), {});
                }
                o->shape = s;
                break;
            }
            case ObjectType::polygon: {
                Polygon g;
                g.fill = fl;
                g.line = ln;
                boolean(v, "closed", at, g.closed);
                boolean(v, "smooth", at, g.smooth);
                const Value& a = v["vertices"];
                std::string p = at + "/vertices";
                if (!a.isArray() || a.size() < 3) bad(p, "must be an array of at least 3 vertices");
                g.vertices.reserve(a.items().size());
                for (std::size_t i = 0; i < a.items().size(); ++i) {
                    const Value& e = a.items()[i];
                    std::string q = p + "/" + std::to_string(i);
                    Vertex x;
                    if (!isObject(e, q, {"x", "y"}, {"control"})) continue;
                    number(e, "x", q, x.x);
                    number(e, "y", q, x.y);
                    boolean(e, "control", q, x.control);
                    g.vertices.push_back(x);
                }
                if (issues.size() == before && !validVertices(g.vertices, g.closed)) bad(p, "control points must come in pairs between two vertices");
                o->frame = vertexBounds(g.vertices);
                o->shape = std::move(g);
                break;
            }
            case ObjectType::picture: case ObjectType::bitmap: {
                Picture k;
                const Value& e = v["picture"];
                std::string p = at + "/picture";
                if (isObject(e, p, {"display"}, version >= 2 ? std::vector<const char*>{"resource", "reference", "adjust", "cornerRadius"} : std::vector<const char*>{"resource", "reference"})) {
                    string(e, "resource", p, k.resource);
                    int d = 0;
                    choice(e, "display", p, d, kDisplay);
                    k.display = Picture::Display(d);
                    number(e, "cornerRadius", p, k.cornerRadius, 0);
                    if (e.has("adjust") && isObject(e["adjust"], p + "/adjust", {}, {"brightness", "contrast", "saturation", "blur", "tint"})) {
                        Adjust a;
                        const Value& j = e["adjust"];
                        number(j, "brightness", p + "/adjust", a.brightness, -1, 1);
                        number(j, "contrast", p + "/adjust", a.contrast, -1, 1);
                        number(j, "saturation", p + "/adjust", a.saturation, -1, 1);
                        number(j, "blur", p + "/adjust", a.blur, 0, 200);
                        if (j.has("tint")) { std::int32_t c = 0; rgbAt(j, "tint", p + "/adjust", c); a.tint = c; }
                        if (!(a == Adjust{})) k.adjust = std::make_shared<const Adjust>(a);
                    }
                    if (e.has("reference")) { Reference r; reference(e["reference"], p + "/reference", r); k.reference = std::move(r); }
                    if (!k.resource.empty()) {
                        auto it = keys.find(k.resource);
                        if (it == keys.end() || !resources.count(it->second)) bad(p + "/resource", "names a resource that does not exist");
                        else k.resource = it->second;
                    } else if (!k.reference) bad(p, "needs a resource or a reference");
                }
                o->shape = std::move(k);
                break;
            }
            default: {
                Group g;
                const Value& a = v["children"];
                std::string p = at + "/children";
                if (!a.isArray() || a.size() < 2) bad(p, "must be an array of at least 2 objects");
                if (depth >= kMaxGroupDepth) bad(p, "groups are nested too deep");
                else for (std::size_t i = 0; i < a.items().size(); ++i)
                    if (auto c = object(a.items()[i], p + "/" + std::to_string(i), depth + 1, resources)) g.children.push_back(std::move(c));
                o->shape = std::move(g);
                o->flipH = o->flipV = false;
                if (issues.size() == before) refreshGroup(*o);
            }
        }
        return issues.size() == before ? o : nullptr;
    }

    void settings(const Value& v, const std::string& at, Settings& s) {
        if (!isObject(v, at, {"width", "height", "page", "origin", "ruler", "display", "coordinatePanel", "drawFromCenter", "showValues", "preferences", "defaults"}, {})) return;
        number(v, "width", at, s.width, 0, kMaxDocument, true);
        number(v, "height", at, s.height, 0, kMaxDocument, true);
        std::string p = at + "/page";
        const Value& g = v["page"];
        if (isObject(g, p, {"paperWidth", "paperHeight", "left", "top", "right", "bottom", "landscape"}, {})) {
            number(g, "paperWidth", p, s.page.paperWidth);
            number(g, "paperHeight", p, s.page.paperHeight);
            number(g, "left", p, s.page.left);
            number(g, "top", p, s.page.top);
            number(g, "right", p, s.page.right);
            number(g, "bottom", p, s.page.bottom);
            boolean(g, "landscape", p, s.page.landscape);
        }
        p = at + "/origin";
        if (isObject(v["origin"], p, {"x", "y"}, {})) { number(v["origin"], "x", p, s.origin.x); number(v["origin"], "y", p, s.origin.y); }
        p = at + "/ruler";
        const Value& r = v["ruler"];
        if (isObject(r, p, {"baseUnit", "scaleUnit", "baseValue", "scaleValue", "divisions", "linesThroughObjects", "fractions", "grid", "snap"}, {})) {
            integer(r, "baseUnit", p, s.ruler.baseUnit);
            if (s.ruler.baseUnit != 1 && s.ruler.baseUnit != 6 && s.ruler.baseUnit != 11) bad(p + "/baseUnit", "must be 1, 6 or 11");
            integer(r, "scaleUnit", p, s.ruler.scaleUnit, 1, 11);
            number(r, "baseValue", p, s.ruler.baseValue, 0, 1e12, true);
            number(r, "scaleValue", p, s.ruler.scaleValue, 0, 1e12, true);
            integer(r, "divisions", p, s.ruler.divisions, 1, 64);
            boolean(r, "linesThroughObjects", p, s.ruler.linesThroughObjects);
            boolean(r, "fractions", p, s.ruler.fractions);
            number(r, "grid", p, s.ruler.grid, 0, 1e12, true);
            boolean(r, "snap", p, s.ruler.snap);
        }
        std::int32_t n = std::int32_t(s.display);
        integer(v, "display", at, n, 0, 4095);
        s.display = std::uint32_t(n);
        n = std::int32_t(s.coordinatePanel);
        integer(v, "coordinatePanel", at, n, 0, 255);
        s.coordinatePanel = std::uint32_t(n);
        boolean(v, "drawFromCenter", at, s.drawFromCenter);
        boolean(v, "showValues", at, s.showValues);
        p = at + "/preferences";
        const Value& f = v["preferences"];
        if (isObject(f, p, {"printLeftToRight", "openAsObjects", "lockAlerts", "autoScroll", "variableFrame", "confirm", "saveMethod"}, {})) {
            boolean(f, "printLeftToRight", p, s.preferences.leftToRight);
            boolean(f, "openAsObjects", p, s.preferences.openAsObjects);
            boolean(f, "lockAlerts", p, s.preferences.lockAlerts);
            boolean(f, "autoScroll", p, s.preferences.autoScroll);
            boolean(f, "variableFrame", p, s.preferences.variableFrame);
            boolean(f, "confirm", p, s.preferences.confirm);
            integer(f, "saveMethod", p, s.preferences.saveMethod, 0, 2);
        }
        p = at + "/defaults";
        const Value& d = v["defaults"];
        if (isObject(d, p, {"name", "refnum", "fill", "line", "cornerRadius", "endmarks", "textStyle", "justification", "fixedFrame", "expandUp"}, {})) {
            string(d, "name", p, s.defaults.name);
            integer(d, "refnum", p, s.defaults.refnum);
            fill(d["fill"], p + "/fill", s.defaults.fill);
            line(d["line"], p + "/line", s.defaults.line);
            number(d, "cornerRadius", p, s.defaults.cornerRadius, 0);
            endmarks(d["endmarks"], p + "/endmarks", s.defaults.endmarks);
            style(d["textStyle"], p + "/textStyle", s.defaults.textStyle);
            int j = 0;
            choice(d, "justification", p, j, kJustify);
            s.defaults.justify = Justify(j);
            boolean(d, "fixedFrame", p, s.defaults.fixedFrame);
            boolean(d, "expandUp", p, s.defaults.expandUp);
        }
    }
    void resources(const Value& v, const std::string& at, std::map<std::string, Resource>& out) {
        if (!v.isObject()) { bad(at, "must be an object"); return; }
        static const char* const mimes[] = {"image/png", "image/jpeg", "image/svg+xml", "image/webp", "image/gif"};
        for (const auto& [key, e] : v.members()) {
            std::string p = at + "/" + key;
            if (!isObject(e, p, {"mime", "width", "height", "sha256", "data"}, {})) continue;
            Resource r;
            int m = -1;
            choice(e, "mime", p, m, mimes);
            if (m < 0) continue;
            r.mime = mimes[m];
            number(e, "width", p, r.width, 0);
            number(e, "height", p, r.height, 0);
            auto bytes = std::make_shared<Bytes>();
            if (!e["data"].isString() || !fromBase64(e["data"].string(), *bytes)) { bad(p + "/data", "must be base64"); continue; }
            std::string hash = sha256(*bytes);
            if (!e["sha256"].isString() || e["sha256"].string() != hash) { bad(p + "/sha256", "does not match the data"); continue; }
            r.bytes = std::move(bytes);
            keys[key] = hash;
            out[hash] = std::move(r);
        }
    }
};

}  // namespace

static void checkAttachments(const Snapshot& s, Reader& r) {
    std::unordered_set<ObjectId> connectors;
    std::function<void(const Object&, const std::function<void(const Object&)>&)> each = [&](const Object& o, const std::function<void(const Object&)>& f) {
        f(o);
        if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) each(*c, f);
    };
    auto connector = [](const Object& o) { auto* l = std::get_if<Segment>(&o.shape); return l ? l->connector.get() : nullptr; };
    for (const auto& o : s.objects) each(*o, [&](const Object& k) { if (connector(k)) connectors.insert(k.id); });
    if (connectors.empty()) return;
    for (std::size_t i = 0; i < s.objects.size(); ++i) each(*s.objects[i], [&](const Object& k) {
        if (auto* c = connector(k)) for (const Attachment* a : {&c->from, &c->to})
            if (a->object && (!r.ids.count(a->object) || connectors.count(a->object))) r.bad("/objects/" + std::to_string(i), "connector " + std::to_string(k.id) + " is attached to an object that does not exist or is a connector");
    });
}

// Merges the properties that DR SET OBJECT accepts into an object, through the reader above.
Err setProperties(Object& o, const Value& properties, std::string& why) {
    static const std::pair<const char*, std::vector<const char*>> allowed[] = {
        {"data", {}}, {"connector", {}}, {"shadow", {}}, {"fill", {"opacity", "gradient"}}, {"line", {"opacity", "dash", "cap", "join"}}, {"picture", {"adjust", "cornerRadius"}}};
    bool isGroup = o.type == ObjectType::group;
    Value v = isGroup ? Value::object() : toJson(o);
    for (const auto& [name, x] : properties.members()) {
        auto a = std::find_if(std::begin(allowed), std::end(allowed), [&, &n = name](const auto& k) { return n == k.first; });
        if (a == std::end(allowed)) { why = "Unknown property: " + name; return Err::outOfRange; }
        if (a->second.empty()) {
            if (x.isNull()) v.set(name, Value());
            else if (!x.isObject()) { why = name + " must be an object"; return Err::outOfRange; }
            else v.set(name, x);
            continue;
        }
        if (!x.isObject()) { why = name + " must be an object"; return Err::outOfRange; }
        Value whole = v[name];
        if (!whole.isObject()) continue;                       // this object has none
        for (const auto& [k, y] : x.members()) {
            if (std::none_of(a->second.begin(), a->second.end(), [&, &n = k](const char* c) { return n == c; })) { why = "Unknown property: " + name + "." + k; return Err::outOfRange; }
            whole.set(k, y);
        }
        v.set(name, std::move(whole));
    }
    // A null removes a property.
    std::function<Value(const Value&, int)> clean = [&](const Value& k, int depth) {
        Value n = Value::object();
        for (const auto& [name, x] : k.members()) if (!x.isNull()) n.append(name, depth < 1 && (name == "fill" || name == "line" || name == "picture") ? clean(x, depth + 1) : x);
        return n;
    };
    v = clean(v, 0);
    Reader r;
    if (isGroup) {                                             // its members get the other properties one by one
        if (!properties.has("data")) return Err::ok;
        Object k;
        if (v.has("data")) r.data(v["data"], "/data", k);
        if (!r.issues.empty()) { why = r.issues[0].pointer + " " + r.issues[0].message; return Err::outOfRange; }
        o.data = k.data;
        return Err::ok;
    }
    std::map<std::string, Resource> resources;
    if (auto* p = std::get_if<Picture>(&o.shape)) if (!p->resource.empty()) { resources[p->resource]; r.keys[p->resource] = p->resource; }
    auto n = r.object(v, "", 0, resources);
    if (!n) { why = r.issues.empty() ? "" : r.issues[0].pointer + " " + r.issues[0].message; return Err::outOfRange; }
    // Only the new parts are taken over: the rest may hold values that are never saved.
    o.shadow = n->shadow;
    o.data = n->data;
    if (Fill* f = fillOf(o)) *f = *fillOf(std::as_const(*n));
    if (Line* l = lineOf(o)) *l = *lineOf(std::as_const(*n));
    if (auto* p = std::get_if<Picture>(&o.shape)) { auto& q = std::get<Picture>(n->shape); p->adjust = q.adjust; p->cornerRadius = q.cornerRadius; }
    if (properties.has("connector")) if (auto* s = std::get_if<Segment>(&o.shape)) {
        if (properties["connector"].isNull() || !s->connector) { double turn = o.rotation; Matrix m = placement(o); if (turn != 0) { s->from = apply(m, s->from); s->to = apply(m, s->to); o.rotation = 0; } }
        s->connector = std::get<Segment>(n->shape).connector;
        if (s->connector) { auto c = std::make_shared<Connector>(*s->connector); c->stale = true; c->points.clear(); s->connector = std::move(c); }
        o.flipH = o.flipV = false;
        o.frame = pathBounds(segmentPath(*s), {});
    }
    return Err::ok;
}

Result<Snapshot> fromJson(const Value& v, std::vector<Issue>* issues) {
    Result<Snapshot> out;
    Reader r;
    auto finish = [&](Err e) {
        if (issues) *issues = std::move(r.issues);
        if (e != Err::ok) out.value = Snapshot{};
        out.error = e;
        return std::move(out);
    };
    if (!v.isObject() || v["format"].string() != kFormatName) { r.bad("/format", "is not a 4D Draw document"); return finish(Err::badFileType); }
    if (!v["version"].isInteger() || v["version"].number() < 1) { r.bad("/version", "must be 1 or 2"); return finish(Err::badFileType); }
    if (v["version"].number() > kFormatVersion) { r.bad("/version", "was created with a later version"); return finish(Err::newerVersion); }
    r.version = v["version"].integer();
    r.isObject(v, "", {"format", "version", "nextId", "settings", "objects"}, {"generator", "resources"});
    std::string generator;
    r.string(v, "generator", "", generator);
    r.integer(v, "nextId", "", out.value.nextId, 1);
    r.settings(v["settings"], "/settings", out.value.settings);
    if (v.has("resources")) r.resources(v["resources"], "/resources", out.value.resources);
    const Value& a = v["objects"];
    if (!a.isArray()) r.bad("/objects", "must be an array");
    out.value.objects.reserve(a.items().size());
    for (std::size_t i = 0; i < a.items().size(); ++i)
        if (auto o = r.object(a.items()[i], "/objects/" + std::to_string(i), 0, out.value.resources)) out.value.objects.push_back(std::move(o));
    if (r.version >= 2 && r.issues.empty()) checkAttachments(out.value, r);
    if (r.highest >= out.value.nextId) r.bad("/nextId", "must be greater than every object ID");
    return finish(r.count > std::int32_t(kMaxObjects) ? Err::tooManyObjects : r.issues.empty() ? Err::ok : Err::badFileType);
}

Bytes Document::serialize() const {
    std::string s = toJson(state_).dump();
    return {s.begin(), s.end()};
}
Result<Snapshot> Document::parse(const Bytes& b) {
    Result<Snapshot> r;
    r.error = Err::badFileType;
    if (b.size() > kMaxFile) return r;
    std::string_view text(reinterpret_cast<const char*>(b.data()), b.size());
    if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);
    std::size_t at = text.find_first_not_of(" \t\r\n");
    if (at == std::string_view::npos || text[at] != '{') { r.error = Err::oldVersion; return r; }
    Value v;
    if (!json::parse(text, v)) return r;
    return fromJson(v);
}

}  // namespace dr
