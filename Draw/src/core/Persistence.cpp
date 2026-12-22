#include "Persistence.h"
#include "Geometry.h"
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
    return v;
}
Value lineJson(const Line& l) {
    Value v = Value::object();
    v.append("pattern", l.pattern);
    v.append("color", rgb(l.color));
    v.append("width", l.width);
    if (l.opacity != 1) v.append("opacity", l.opacity);
    return v;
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
    if (const Fill* f = fillOf(o)) v.append("fill", fillJson(*f));
    if (const Line* l = lineOf(o)) v.append("line", lineJson(*l));
    if (auto* r = std::get_if<Rectangle>(&o.shape)) v.append("cornerRadius", r->cornerRadius);
    else if (auto* a = std::get_if<Arc>(&o.shape)) v.append("arc", pointsObject({{"start", a->start}, {"length", a->length}}));
    else if (auto* s = std::get_if<Segment>(&o.shape)) {
        v.append("endpoints", pointsObject({{"x1", s->from.x}, {"y1", s->from.y}, {"x2", s->to.x}, {"y2", s->to.y}}));
        v.append("endmarks", endmarksJson(s->endmarks));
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
    v.append("version", 1);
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

    bool bad(const std::string& at, std::string message) {
        if (issues.size() < 100) issues.push_back({at, std::move(message)});
        return false;
    }
    bool isObject(const Value& v, const std::string& at, std::initializer_list<const char*> required, std::initializer_list<const char*> optional) {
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
        const Value& v = p["color"];
        const std::string& s = v.string();
        std::int32_t c = 0;
        bool ok = v.isString() && s.size() == 7 && s[0] == '#';
        for (std::size_t i = 1; ok && i < 7; ++i) {
            char h = s[i];
            if (h >= '0' && h <= '9') c = c << 4 | (h - '0');
            else if (h >= 'A' && h <= 'F') c = c << 4 | (h - 'A' + 10);
            else ok = false;
        }
        if (ok) out = c; else bad(at + "/color", "must match #RRGGBB");
    }
    void fill(const Value& v, const std::string& at, Fill& f) {
        if (!isObject(v, at, {"pattern", "color"}, {"opacity"})) return;
        integer(v, "pattern", at, f.pattern, 1, 36);
        color(v, at, f.color);
        number(v, "opacity", at, f.opacity, 0, 1);
    }
    void line(const Value& v, const std::string& at, Line& l) {
        if (!isObject(v, at, {"pattern", "color", "width"}, {"opacity"})) return;
        integer(v, "pattern", at, l.pattern, 1, 36);
        color(v, at, l.color);
        number(v, "width", at, l.width, 0, 1000);
        number(v, "opacity", at, l.opacity, 0, 1);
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
        switch (o->type) {
            using enum ObjectType;
            case text: isObject(v, at, {"id", "type", "frame", "text"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
            case picture: case bitmap: isObject(v, at, {"id", "type", "frame", "picture"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
            case rectangle: isObject(v, at, {"id", "type", "frame", "fill", "line", "cornerRadius"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
            case oval: isObject(v, at, {"id", "type", "frame", "fill", "line"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
            case arc: isObject(v, at, {"id", "type", "frame", "fill", "line", "arc"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
            case polygon: isObject(v, at, {"id", "type", "frame", "fill", "line", "vertices", "closed", "smooth"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
            case line: isObject(v, at, {"id", "type", "frame", "line", "endpoints", "endmarks"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
            case group: isObject(v, at, {"id", "type", "frame", "children"}, {"name", "refnum", "rotation", "flipH", "flipV", "hidden", "background", "handles", "locks"}); break;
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
                if (isObject(e, p, {"display"}, {"resource", "reference"})) {
                    string(e, "resource", p, k.resource);
                    int d = 0;
                    choice(e, "display", p, d, kDisplay);
                    k.display = Picture::Display(d);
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
    if (!v["version"].isInteger() || v["version"].number() < 1) { r.bad("/version", "must be 1"); return finish(Err::badFileType); }
    if (v["version"].number() > 1) { r.bad("/version", "was created with a later version"); return finish(Err::newerVersion); }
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
