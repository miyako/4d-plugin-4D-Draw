// The 29 attributes and the Get/Set Attributes, selection and array commands.
#include "Internal.h"
#include "Json.h"
#include "Patterns.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace dr {

std::string applicationFont() {
#if defined(_WIN32)
    return "Arial";
#elif defined(__APPLE__)
    return "Geneva";
#else
    return "Liberation Sans";
#endif
}

namespace detail {

// ---- fonts --------------------------------------------------------------------------------------

namespace {

// Text for 4D: lines end with a carriage return there, and with a line feed in a drawing.
std::string hostText(std::u16string_view text) {
    std::string out = toUtf8(text);
    std::replace(out.begin(), out.end(), '\n', '\r');
    return out;
}

struct Fonts { std::map<std::string, std::int32_t> numbers; std::vector<std::string> names; };
Fonts& fonts() { static Fonts f; return f; }
std::int32_t fixedNumber(const std::string& low) { return low == "geneva" ? 3 : low == "arial" ? 21 : -1; }
}  // namespace
std::int32_t fontNumberOf(const std::string& family) {
    std::string low = lower(family);
    if (int n = fixedNumber(low); n >= 0) return n;
    std::lock_guard g(globalMutex());
    auto& f = fonts();
    auto [it, added] = f.numbers.try_emplace(low, 1024 + std::int32_t(f.names.size()));
    if (added) f.names.push_back(family);
    return it->second;
}
std::int32_t fontNumber(const std::string& family) {
    if (family.empty() || !services().installed(family)) return -1;
    return fontNumberOf(family);
}
std::string fontName(std::int32_t n) {
    if (n == 1) return applicationFont();
    if (n == 3) return services().installed("Geneva") ? "Geneva" : "";
    if (n == 21) return services().installed("Arial") ? "Arial" : "";
    if (n == 0) {
#if defined(_WIN32)
        return "Segoe UI";
#elif defined(__APPLE__)
        return "Lucida Grande";
#else
        return "DejaVu Sans";
#endif
    }
    std::lock_guard g(globalMutex());
    auto& f = fonts();
    return n >= 1024 && n - 1024 < std::int32_t(f.names.size()) ? f.names[std::size_t(n - 1024)] : "";
}

// ---- attribute access ---------------------------------------------------------------------------

Units units(const Settings& s, bool scaleUnits) {
    return {s.ruler.pointsPerBase(), s.origin, scaleUnits ? s.ruler.scaleValue / s.ruler.baseValue : 1};
}
bool textAttribute(int c) { return c == 3 || c == 23; }
Value mixedValue(int c) { return textAttribute(c) ? Value{std::string("*****")} : Value{kUndefined}; }
bool same(const Value& a, const Value& b) {
    if (std::holds_alternative<std::string>(a.v) || std::holds_alternative<std::string>(b.v)) return a.v.index() == b.v.index() && std::get<std::string>(a.v) == std::get<std::string>(b.v);
    double x = number(a), y = number(b);
    return std::fabs(x - y) <= 1e-9 * std::max({1.0, std::fabs(x), std::fabs(y)});
}
int lockOf(int c) {
    switch (c) {
        case 3: return 3;
        case 5: case 6: return 5;
        case 7: case 8: case 9: case 10: return 7;
        case 17: case 18: return 17;
        case 11: case 12: case 13: case 14: case 15: case 16: case 19: case 20: case 21: case 22: case 23: case 24: return c;
        default: return -1;
    }
}

std::optional<Value> attribute(const Document& d, const Object& o, int c, const Units& u) {
    double k = u.scale / u.unit;
    const Fill* f = fillOf(o);
    const Line* l = lineOf(o);
    auto* t = std::get_if<Text>(&o.shape);
    auto* s = std::get_if<Segment>(&o.shape);
    auto style = [&](auto get) -> std::optional<Value> {      // of all characters, when they agree
        if (!t) return {};
        Value first = get(t->style);
        if (t->runs.empty()) return first;
        std::int32_t covered = 0;
        bool have = false, equal = true;
        Value v = first;
        for (const Run& r : t->runs) { Value x = get(r.style); if (have) equal &= same(v, x); else v = x; have = true; covered += r.length; }
        if (covered < std::int32_t(t->content.size())) equal &= same(v, first);
        return equal ? v : Value{kUndefined};
    };
    switch (c) {
        case 0: return Value{o.id};
        case 1: return Value{std::int32_t(o.type)};
        case 2: return Value{o.refnum};
        case 3: return Value{o.name};
        case 4: return Value{std::int32_t(o.locks)};
        case 5: return Value{o.frame.width * k};
        case 6: return Value{o.frame.height * k};
        case 7: return Value{(boundary(o).x - u.origin.x) * k};
        case 8: return Value{(boundary(o).right() - u.origin.x) * k};
        case 9: return Value{(boundary(o).y - u.origin.y) * k};
        case 10: return Value{(boundary(o).bottom() - u.origin.y) * k};
        case 11: return Value{std::int32_t(std::lround(o.rotation)) % 360};
        case 12: if (f) return Value{f->pattern}; return {};
        case 13: if (f) return Value{f->color}; return style([](const TextStyle& x) { return Value{x.color}; });
        case 14: if (l) return Value{l->pattern}; return {};
        case 15: if (l) return Value{l->color}; return {};
        case 16: if (l) return Value{l->width}; return {};
        case 17: if (s) return Value{std::int32_t(s->endmarks.kind)}; return {};
        case 18: if (s) return Value{std::int32_t(s->endmarks.at)}; return {};
        case 19: return style([](const TextStyle& x) { return Value{fontNumberOf(x.font)}; });
        case 20: return style([](const TextStyle& x) { return Value{x.size}; });
        case 21: return style([](const TextStyle& x) { return Value{x.style}; });
        case 22: if (t) return Value{std::int32_t(t->justify)}; return {};
        case 23: if (t) return Value{hostText(shown(d, *t).text.content)}; return {};
        case 24: if (auto* r = std::get_if<Rectangle>(&o.shape)) return Value{r->cornerRadius * k}; return {};
        case 25: return Value{surface(o) * k * k};
        case 26: return Value{perimeter(o) * k};
        case 27: return Value{std::int32_t(!o.hidden)};
        case 28: return Value{std::int32_t(o.background)};
        default: return {};
    }
}

static bool plainNumber(double n) { return n > -2147483649.0 && n < 2147483648.0; }   // fits a Longint

static Err setFillLine(Fill* f, Line* l, int c, double n) {
    std::int32_t i = plainNumber(n) ? std::int32_t(n) : -1;
    if (c == 12 || c == 14) { if (i < 1 || i > kPatternCount) return Err::badPattern; (c == 12 ? f->pattern : l->pattern) = i; }
    else if (c == 13 || c == 15) { if (n < 0 || n > 0xFFFFFF) return Err::badColor; (c == 13 ? f->color : l->color) = i; }
    else { if (!(n >= 0 && n <= 1000)) return Err::badLineWidth; l->width = n; }
    return Err::ok;
}
static Err styleSetter(int c, double n, std::function<void(TextStyle&)>& fn) {
    std::int32_t i = plainNumber(n) ? std::int32_t(n) : -1;
    switch (c) {
        case 13: if (n < 0 || n > 0xFFFFFF) return Err::badColor; fn = [=](TextStyle& s) { s.color = i; }; break;
        case 19: { std::string name = fontName(i); if (name.empty()) return Err::badFont; fn = [=](TextStyle& s) { s.font = name; }; break; }
        case 20: if (!(n >= 1 && n <= 32767)) return Err::outOfRange; fn = [=](TextStyle& s) { s.size = n; }; break;
        default: if (i < 0 || i > 31) return Err::outOfRange; fn = [=](TextStyle& s) { s.style = i; }; break;
    }
    return Err::ok;
}

// Err::noAttribute when the object does not have the attribute. Locks are the caller's business.
Err setAttribute(Document& d, Object& o, int c, const Value& v, const Units& u) {
    double n = number(v), k = u.unit / u.scale;
    std::int32_t i = plainNumber(n) ? std::int32_t(n) : 0;
    if (!textAttribute(c) && !plainNumber(n)) return Err::outOfRange;
    Fill* f = fillOf(o);
    Line* l = lineOf(o);
    auto* t = std::get_if<Text>(&o.shape);
    auto* s = std::get_if<Segment>(&o.shape);
    auto relayout = [&] { layout(o, d.state().settings.showValues); };
    switch (c) {
        case 2: o.refnum = i; return Err::ok;
        case 3: {
            std::u16string name = toUtf16(textOf(v));
            if (name.size() > 255) name.resize(name[254] >= 0xD800 && name[254] < 0xDC00 ? 254 : 255);
            o.name = toUtf8(name);
            return Err::ok;
        }
        case 4: if (i & ~std::int32_t(lockMask())) return Err::outOfRange; o.locks = std::uint32_t(i); return Err::ok;
        case 5: case 6: {
            if (!(n * k > 0) || n * k > 1e6) return Err::badObjectSize;
            Rect r = o.frame;
            (c == 5 ? r.width : r.height) = n * k;
            setFrame(o, r);
            relayout();
            return Err::ok;
        }
        case 7: case 8: case 9: case 10: {
            if (std::fabs(n * k) > 1e6) return Err::badCoordinates;
            Rect b = boundary(o);
            if (c == 7) translate(o, u.origin.x + n * k - b.x, 0);
            else if (c == 8) translate(o, u.origin.x + n * k - b.right(), 0);
            else if (c == 9) translate(o, 0, u.origin.y + n * k - b.y);
            else translate(o, 0, u.origin.y + n * k - b.bottom());
            return Err::ok;
        }
        case 11: if (std::fabs(n) >= 360) return Err::badAngle; rotateBy(o, i - o.rotation); if (o.type != ObjectType::group) o.rotation = normalizeAngle(i); return Err::ok;
        case 12: if (!f) return Err::noAttribute; return setFillLine(f, l, c, n);
        case 13: if (f) return setFillLine(f, l, c, n); [[fallthrough]];
        case 19: case 20: case 21: {
            if (!t) return Err::noAttribute;
            std::function<void(TextStyle&)> fn;
            Err e = styleSetter(c, n, fn);
            if (e != Err::ok) return e;
            changeStyle(*t, 0, std::int32_t(t->content.size()), fn);
            relayout();
            return Err::ok;
        }
        case 14: case 15: case 16: if (!l) return Err::noAttribute; return setFillLine(f, l, c, n);
        case 17: if (!s) return Err::noAttribute; if (i < 1 || i > 2) return Err::badEndmarkType; s->endmarks.kind = EndmarkKind(i); return Err::ok;
        case 18: if (!s) return Err::noAttribute; if (i < 0 || i > 3) return Err::badEndmarkEnd; s->endmarks.at = EndmarkAt(i); return Err::ok;
        case 22: if (!t) return Err::noAttribute; if (i < 0 || i > 2) return Err::badJustification; t->justify = Justify(i); return Err::ok;
        case 23:
            if (!t) return Err::noAttribute;
            replaceText(*t, 0, std::int32_t(t->content.size()), plainText(toUtf16(textOf(v))));
            relayout();
            return Err::ok;
        case 24: {
            auto* r = std::get_if<Rectangle>(&o.shape);
            if (!r) return Err::noAttribute;
            if (!(n >= 0) || n * k > 1e6) return Err::badCorner;
            r->cornerRadius = n * k;
            return Err::ok;
        }
        case 27: o.hidden = i == 0; return Err::ok;
        case 28: o.background = i != 0; return Err::ok;
        default: return Err::badAttribute;
    }
}
Err setDefault(Settings& s, int c, const Value& v, const Units& u) {
    Defaults& d = s.defaults;
    double n = number(v);
    std::int32_t i = plainNumber(n) ? std::int32_t(n) : -1;
    switch (c) {
        case 2: d.refnum = i; return Err::ok;
        case 3: d.name = toUtf8(std::u16string_view(toUtf16(textOf(v))).substr(0, 255)); return Err::ok;
        case 12: case 13: case 14: case 15: case 16: return setFillLine(&d.fill, &d.line, c, n);
        case 17: if (i < 1 || i > 2) return Err::badEndmarkType; d.endmarks.kind = EndmarkKind(i); return Err::ok;
        case 18: if (i < 0 || i > 3) return Err::badEndmarkEnd; d.endmarks.at = EndmarkAt(i); return Err::ok;
        case 19: case 20: case 21: { std::function<void(TextStyle&)> fn; Err e = styleSetter(c, n, fn); if (e == Err::ok) fn(d.textStyle); return e; }
        case 22: if (i < 0 || i > 2) return Err::badJustification; d.justify = Justify(i); return Err::ok;
        case 24: if (!(n >= 0) || n * u.unit / u.scale > 1e6) return Err::badCorner; d.cornerRadius = n * u.unit / u.scale; return Err::ok;
        default: return modifiable(c) ? Err::noDefault : Err::badAttribute;
    }
}
static std::optional<Value> defaultValue(const Settings& s, int c, const Units& u) {
    const Defaults& d = s.defaults;
    switch (c) {
        case 2: return Value{d.refnum};
        case 3: return Value{d.name};
        case 12: return Value{d.fill.pattern};
        case 13: return Value{d.fill.color};
        case 14: return Value{d.line.pattern};
        case 15: return Value{d.line.color};
        case 16: return Value{d.line.width};
        case 17: return Value{std::int32_t(d.endmarks.kind)};
        case 18: return Value{std::int32_t(d.endmarks.at)};
        case 19: return Value{fontNumberOf(d.textStyle.font)};
        case 20: return Value{d.textStyle.size};
        case 21: return Value{d.textStyle.style};
        case 22: return Value{std::int32_t(d.justify)};
        case 24: return Value{d.cornerRadius * u.scale / u.unit};
        default: return {};
    }
}

}  // namespace detail

using namespace detail;
namespace {

bool onObject(int c) { return c <= 11 || c >= 25; }         // of the object itself, not of a group's members

// Reads attributes over a scope into outputs. Mixed: -32000 for that output, error 29.
void readInto(Ctx& c, std::int32_t scope, std::initializer_list<std::pair<int, int>> outputs) {   // {parameter, code}
    Units u = units(c.set(), false);
    if (scope == -2) {
        for (auto [p, code] : outputs) { auto v = defaultValue(c.set(), code, u); require(v.has_value(), Err::badScope); if (p < 0) c.result(*v); else c.out(p, *v); }
        return;
    }
    Ids ids = c.scope(scope);
    bool any = false, mixed = false;
    std::vector<std::pair<int, Value>> found;
    for (auto [p, code] : outputs) {
        std::optional<Value> value;
        bool equal = true;
        for (ObjectId id : onObject(code) ? ids : leaves(c.doc(), ids)) {
            auto v = attribute(c.doc(), *c.doc().find(id), code, u);
            if (!v) continue;
            if (!textAttribute(code) && number(*v) == kUndefined) equal = false;
            if (!value) value = v; else equal &= same(*value, *v);
        }
        if (!value) { found.push_back({p, mixedValue(code)}); continue; }
        any = true;
        mixed |= !equal;
        found.push_back({p, equal ? *value : mixedValue(code)});
    }
    require(any, Err::noAttribute);
    for (auto& [p, v] : found) if (p < 0) c.result(v); else c.out(p, v);
    if (mixed) c.r.error = Err::multipleValues;
}

// Writes attributes over a scope. -1 values were removed by the caller. One undo step.
void writeFrom(Ctx& c, std::int32_t scope, const std::vector<std::pair<int, Value>>& values, std::initializer_list<int> family) {
    if (scope == -2) {
        Settings s = c.set();
        for (const auto& [code, v] : values) check(setDefault(s, code, v, units(s, false)));
        c.edit([&](Document& d) { d.setSettings(s); });
        return;
    }
    Ids ids = c.scope(scope);
    if (!onObject(*family.begin())) ids = leaves(c.doc(), ids);
    Units u = units(c.set(), false);
    bool has = false;
    for (ObjectId id : ids) for (int code : family) has |= attribute(c.doc(), *c.doc().find(id), code, u).has_value();
    require(has, Err::noAttribute);
    bool applicable = false, changed = false;
    c.edit([&](Document& d) {
        for (ObjectId id : ids) {
            Object o = object(d, id);
            bool touched = false;
            for (const auto& [code, v] : values) {
                Object trial = o;
                Err e = setAttribute(d, trial, code, v, u);
                if (e == Err::noAttribute) continue;
                check(e);
                applicable = true;
                if (locked(d, id, lockOf(code))) continue;
                o = std::move(trial);
                touched = changed = true;
            }
            if (touched) put(d, std::move(o));
        }
        require(applicable || values.empty(), Err::noAttribute);
        require(changed || !applicable, Err::allLocked);
    });
}
std::vector<std::pair<int, Value>> chosen(Ctx& c, std::initializer_list<std::pair<int, int>> p) {     // {parameter, code}, -1 = leave alone
    std::vector<std::pair<int, Value>> v;
    for (auto [arg, code] : p) if (c.d(std::size_t(arg)) != -1) v.push_back({code, {c.d(std::size_t(arg))}});
    return v;
}

// The first object of a kind, from the back, looking into groups. 47 when there is none.
template <class T> Object first(Ctx& c, std::int32_t scope) {
    for (ObjectId id : leaves(c.doc(), c.scope(scope))) { Object o = object(c.doc(), id); if (std::holds_alternative<T>(o.shape)) return o; }
    fail(Err::wrongType);
}

// ---- Get Attributes ------------------------------------------------------------------------------

void getArcSpecs(Ctx& c) {
    c.undefinedOutputs();
    c.open();
    Object o = first<Arc>(c, c.i(1));
    const Arc& a = std::get<Arc>(o.shape);
    c.out(2, {std::int32_t(std::lround(a.start)) % 360});
    c.out(3, {std::int32_t(std::lround(a.length))});
    c.out(4, {o.frame.width / 2 / c.unit()});
    c.out(5, {o.frame.height / 2 / c.unit()});
    c.out(6, {c.fromX(o.frame.center().x)});
    c.out(7, {c.fromY(o.frame.center().y)});
}
void getAttributeLock(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    int n = c.i(2);
    require(n >= 0 && n < 32 && (lockMask() >> n & 1), Err::badAttribute);
    int value = -1;
    for (ObjectId id : ids) {
        int v = int(c.doc().find(id)->locks >> n & 1);
        if (value >= 0 && v != value) fail(Err::multipleValues);
        value = v;
    }
    c.result({value});
}
void getBoundary(Ctx& c) {
    c.undefinedOutputs();
    c.open();
    Rect b = unionBounds(c.doc(), c.scope(c.i(1)));
    c.out(2, {c.fromX(b.x)});
    c.out(3, {c.fromY(b.y)});
    c.out(4, {c.fromX(b.right())});
    c.out(5, {c.fromY(b.bottom())});
}
void getCorner(Ctx& c) { c.open(); readInto(c, c.i(1), {{-1, 24}}); }
void getEndmarks(Ctx& c) { c.undefinedOutputs(); c.open(); readInto(c, c.i(1), {{2, 17}, {3, 18}}); }
void getFill(Ctx& c) { c.undefinedOutputs(); c.open(); readInto(c, c.i(1), {{2, 12}, {3, 13}}); }
void getLine(Ctx& c) { c.undefinedOutputs(); c.open(); readInto(c, c.i(1), {{2, 14}, {3, 15}, {4, 16}}); }
void getHandle(Ctx& c) {
    c.open();
    int value = -1;
    for (ObjectId id : c.scope(c.i(1))) {
        int v = c.doc().find(id)->handles;
        if (value >= 0 && v != value) fail(Err::multipleValues);
        value = v;
    }
    c.result({value});
}
void getHighlight(Ctx& c) {
    c.undefinedOutputs();
    c.open();
    auto e = currentEdit(*c.area);
    require(e.has_value(), Err::notEditing);
    ObjectPtr o = c.doc().find(e->object);
    Displayed s = shown(c.doc(), std::get<Text>(o->shape));
    c.out(1, {s.fromContent(e->first)});
    c.out(2, {s.fromContent(e->last)});
}
void getId(Ctx& c) {
    c.open();
    auto ids = c.doc().children(c.i(1));
    if (ids.error == Err::wrongType) fail(Err::badScope);
    check(ids.error);
    std::int32_t n = c.i(2);
    require(n >= 1 && n <= std::int32_t(ids.value.size()), Err::badIndex);
    c.result({ids.value[std::size_t(n - 1)]});
}
void getLineSpecs(Ctx& c) {
    c.undefinedOutputs();
    c.open();
    Object o = first<Segment>(c, c.i(1));
    const Segment& s = std::get<Segment>(o.shape);
    c.out(2, {c.fromX(s.from.x)});
    c.out(3, {c.fromY(s.from.y)});
    c.out(4, {c.fromX(s.to.x)});
    c.out(5, {c.fromY(s.to.y)});
}
void getName(Ctx& c) {
    c.result({std::string()});
    c.open();
    readInto(c, c.i(1), {{-1, 3}});
}
void getType(Ctx& c) { c.open(); readInto(c, c.i(1), {{-1, 1}}); }
void getRefnum(Ctx& c) { c.open(); readInto(c, c.i(1), {{-1, 2}}); }
void getRotation(Ctx& c) { c.open(); readInto(c, c.i(1), {{-1, 11}}); }
void getVertex(Ctx& c) {
    c.undefinedOutputs();
    c.open();
    Object o = first<Polygon>(c, c.i(1));
    const auto& v = std::get<Polygon>(o.shape).vertices;
    std::int32_t n = c.i(2);
    require(n >= 1 && n <= std::int32_t(v.size()), Err::badVertex);
    c.out(3, {c.fromX(v[std::size_t(n - 1)].x)});
    c.out(4, {c.fromY(v[std::size_t(n - 1)].y)});
}
void getText(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1);
    if (scope == -3) {
        auto e = currentEdit(*c.area);
        require(e.has_value(), Err::notEditing);
        ObjectPtr o = c.doc().find(e->object);
        Displayed s = shown(c.doc(), std::get<Text>(o->shape));
        std::int32_t a = s.fromContent(e->first), b = s.fromContent(e->last);
        c.result({hostText(std::u16string_view(s.text.content).substr(std::size_t(a), std::size_t(b - a)))});
        return;
    }
    if (scope > 0) c.result({std::string("*****")});
    Object o = first<Text>(c, scope);
    c.result({hostText(shown(c.doc(), std::get<Text>(o.shape)).text.content)});
}
void getTextAttributes(Ctx& c) {
    c.undefinedOutputs();
    c.open();
    std::int32_t scope = c.i(1);
    const Defaults& d = c.set().defaults;
    auto put4 = [&](const TextStyle& s) { c.out(2, {fontNumberOf(s.font)}); c.out(3, {std::int32_t(std::lround(s.size))}); c.out(4, {s.style}); };
    if (scope == -2) {
        put4(d.textStyle);
        c.out(5, {std::int32_t(d.justify)});
        c.out(6, {std::int32_t(d.fixedFrame)});
        c.out(7, {std::int32_t(d.expandUp)});
        return;
    }
    if (scope == -3) {
        auto e = currentEdit(*c.area);
        require(e.has_value(), Err::notEditing);
        ObjectPtr o = c.doc().find(e->object);
        const Text& t = std::get<Text>(o->shape);
        c.out(5, {std::int32_t(t.justify)});
        c.out(6, {std::int32_t(t.fixedFrame)});
        c.out(7, {std::int32_t(t.expandUp)});
        if (e->first == e->last) { put4(c.area->typing ? *c.area->typing : styleAt(t, std::max(0, e->first - 1))); return; }
        TextStyle s = styleAt(t, e->first);
        put4(s);
        bool mixed = false;
        for (std::int32_t i = e->first; i < e->last; ++i) {
            TextStyle x = styleAt(t, i);
            if (x.font != s.font) { c.out(2, {kUndefined}); mixed = true; }
            if (x.size != s.size) { c.out(3, {kUndefined}); mixed = true; }
            if (x.style != s.style) { c.out(4, {kUndefined}); mixed = true; }
        }
        if (mixed) c.r.error = Err::multipleValues;
        return;
    }
    readInto(c, scope, {{2, 19}, {3, 20}, {4, 21}, {5, 22}});
    for (auto& o : c.r.outputs) if (o.first == 3) o.second = Value{std::int32_t(std::lround(number(o.second)))};
    std::int32_t frame = -1, up = -1;
    for (ObjectId id : leaves(c.doc(), c.scope(scope))) {
        ObjectPtr o = c.doc().find(id);
        auto* t = std::get_if<Text>(&o->shape);
        if (!t) continue;
        for (auto [now, value] : {std::pair<std::int32_t*, std::int32_t>{&frame, t->fixedFrame}, {&up, t->expandUp}}) {
            if (*now == -1) *now = value;
            else if (*now != value) { *now = kUndefined; c.r.error = Err::multipleValues; }
        }
    }
    c.out(6, {frame});
    c.out(7, {up});
}
void getTextWidth(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1);
    double widest = 0;
    bool any = false;
    auto measureText = [&](const Text& t, double width) {
        any = true;
        for (const auto& l : services().text().lines(t, width)) widest = std::max(widest, l.width);
    };
    if (scope == -3) {
        auto e = currentEdit(*c.area);
        require(e.has_value(), Err::notEditing);
        ObjectPtr o = c.doc().find(e->object);
        Text t = std::get<Text>(o->shape);
        replaceText(t, e->last, std::int32_t(t.content.size()), u"");
        replaceText(t, 0, e->first, u"");
        measureText(shown(c.doc(), t).text, 1e6);
    } else for (ObjectId id : leaves(c.doc(), c.scope(scope))) {
        ObjectPtr o = c.doc().find(id);
        if (auto* t = std::get_if<Text>(&o->shape)) measureText(shown(c.doc(), *t).text, o->frame.width);
    }
    require(any, Err::noAttribute);
    const Ruler& r = c.set().ruler;
    c.result({std::int32_t(std::ceil(r.baseToScale(widest / c.unit()) - 1e-9))});
}

// ---- Set Attributes -------------------------------------------------------------------------------

void setArcSpecs(Ctx& c) {
    c.open();
    Object o = first<Arc>(c, c.i(1));
    std::int32_t s = c.i(2), l = c.i(3);
    require(s >= 0 && s < 360 && l >= 1 && l < 360, Err::badAngle);
    require(!locked(c.doc(), o.id, 25), Err::allLocked);
    auto& a = std::get<Arc>(o.shape);
    a.start = s;
    a.length = l;
    c.edit([&](Document& d) { put(d, o); });
}
void lockObjects(Ctx& c, std::uint32_t mask, std::int32_t action) {
    Ids ids = c.scope(c.i(1));
    c.edit([&](Document& d) {
        for (ObjectId id : ids) {
            Object o = object(d, id);
            std::uint32_t now = action == 0 ? o.locks & ~mask : action == 1 ? o.locks | mask : o.locks ^ mask;
            if (now == o.locks) continue;
            o.locks = now;
            put(d, std::move(o));
        }
    });
}
void setAttributeLock(Ctx& c) {
    c.open();
    c.scope(c.i(1));
    std::int32_t n = c.i(2), a = c.i(3);
    require(n >= 0 && n < 32 && (lockMask() >> n & 1), Err::badAttribute);
    require(a >= 0 && a <= 2, Err::outOfRange);
    lockObjects(c, 1u << n, a);
}
void lock(Ctx& c) {
    c.open();
    c.scope(c.i(1));
    std::int32_t code = c.i(2), a = c.i(3);
    std::uint32_t mask = code == -1 ? lockMask() : std::uint32_t(code);
    require(code != 0 && !(mask & ~lockMask()), Err::badAttribute);
    require(a >= 0 && a <= 2, Err::outOfRange);
    lockObjects(c, mask, a);
}
void setCorner(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1);
    if (scope != -2) c.scope(scope);
    writeFrom(c, scope, {{24, {c.d(2)}}}, {24});
}
void setEndmarks(Ctx& c) { c.open(); writeFrom(c, c.i(1), chosen(c, {{2, 17}, {3, 18}}), {17}); }
void setFill(Ctx& c) { c.open(); writeFrom(c, c.i(1), chosen(c, {{2, 12}, {3, 13}}), {12, 13}); }
void setLine(Ctx& c) { c.open(); writeFrom(c, c.i(1), chosen(c, {{2, 14}, {3, 15}, {4, 16}}), {14}); }
void setHandle(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    std::int32_t a = c.i(2);
    require(a >= 0 && a <= 2, Err::outOfRange);
    c.edit([&](Document& d) { for (ObjectId id : ids) { Object o = object(d, id); o.handles = a == 2 ? !o.handles : a == 1; put(d, std::move(o)); } });
}
void setHighlight(Ctx& c) {
    c.open();
    Object o = first<Text>(c, c.i(1));
    require(o.rotation == 0 && !o.flipH && !o.flipV, Err::rotatedText);
    const Text& t = std::get<Text>(o.shape);
    Displayed s = shown(c.doc(), t);
    std::int32_t a = c.i(2), b = c.i(3), n = std::int32_t(s.text.content.size());
    // Positions are the UTF-16 units before the highlight and before its end: 0 to n.
    require(a >= 0 && b >= a && b <= n, Err::badPositions);
    Area::Edit e{o.id, s.toContent(a, false), s.toContent(b, true)};
    clusterRange(s, t, e.first, e.last);
    c.area->edit = e;
    c.area->typing.reset();
    c.doc().breakTyping();
    c.doc().select({c.doc().topLevel(o.id)});
}
void setLineSpecs(Ctx& c) {
    c.open();
    Object o = first<Segment>(c, c.i(1));
    Point a{c.x(c.d(2)), c.y(c.d(3))}, b{c.x(c.d(4)), c.y(c.d(5))};
    require(!locked(c.doc(), o.id, 25), Err::allLocked);
    setEndpoints(o, a, b);
    c.edit([&](Document& d) { put(d, o); });
}
void setName(Ctx& c) { c.open(); writeFrom(c, c.i(1), {{3, {c.s(2)}}}, {3}); }
void setRefnum(Ctx& c) { c.open(); writeFrom(c, c.i(1), {{2, {c.i(2)}}}, {2}); }
void setVertex(Ctx& c) {
    c.open();
    Object o = first<Polygon>(c, c.i(1));
    auto v = std::get<Polygon>(o.shape).vertices;
    std::int32_t n = c.i(2);
    require(n >= 1 && n <= std::int32_t(v.size()), Err::badVertex);
    v[std::size_t(n - 1)].x = c.x(c.d(3));
    v[std::size_t(n - 1)].y = c.y(c.d(4));
    require(!locked(c.doc(), o.id, 25), Err::allLocked);
    setVertices(o, std::move(v));
    c.edit([&](Document& d) { put(d, o); });
}
void setText(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1);
    std::u16string text = plainText(toUtf16(c.s(2)));
    if (scope == -3) {
        auto e = currentEdit(*c.area);
        require(e.has_value(), Err::notEditing);
        require(!locked(c.doc(), e->object, 23), Err::editingLocked);
        Object o = object(c.doc(), e->object);
        replaceText(std::get<Text>(o.shape), e->first, e->last, text, c.area->typing);
        layout(o, c.set().showValues);
        c.edit([&](Document& d) { put(d, o); });
        c.area->edit->last = e->first + std::int32_t(text.size());
        return;
    }
    Object o = first<Text>(c, scope);
    require(!locked(c.doc(), o.id, 23), Err::editingLocked);
    check(setAttribute(c.doc(), o, 23, {toUtf8(text)}, units(c.set(), false)));
    c.edit([&](Document& d) { put(d, o); });
}
void setTextAttributes(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1), frame = c.i(6), up = c.i(7), just = c.i(5);
    auto values = chosen(c, {{2, 19}, {3, 20}, {4, 21}});
    auto apply = [](Text& t, std::int32_t f, std::int32_t e) { if (f >= 0) t.fixedFrame = f == 1; if (e >= 0) t.expandUp = e == 1; };
    if (scope == -3) {                                      // justification and frame belong to the object
        auto e = currentEdit(*c.area);
        require(e.has_value(), Err::notEditing);
        std::vector<std::pair<int, std::function<void(TextStyle&)>>> fns;
        for (const auto& [code, v] : values) { std::function<void(TextStyle&)> fn; check(styleSetter(code, number(v), fn)); fns.push_back({code, std::move(fn)}); }
        if (fns.empty()) return;
        c.edit([&](Document& d) {
            bool any = false;
            for (auto& [code, fn] : fns) { if (locked(d, e->object, code)) continue; changeText(d, {}, &*e, &c.area->typing, code, fn); any = true; }
            require(any, Err::allLocked);
        });
        return;
    }
    if (just != -1) values.push_back({22, {just}});
    if (scope != -2) {
        bool has = false;
        for (ObjectId id : leaves(c.doc(), c.scope(scope))) has |= c.doc().find(id)->type == ObjectType::text;
        require(has, Err::noAttribute);
    }
    require(frame >= -1 && frame <= 1 && up >= -1 && up <= 1, Err::outOfRange);
    if (scope == -2) {
        Settings s = c.set();
        for (const auto& [code, v] : values) check(setDefault(s, code, v, units(s, false)));
        if (frame >= 0) s.defaults.fixedFrame = frame == 1;
        if (up >= 0) s.defaults.expandUp = up == 1;
        c.edit([&](Document& d) { d.setSettings(s); });
        return;
    }
    c.edit([&](Document& d) {
        Units u = units(d.state().settings, false);
        bool any = values.empty();
        for (ObjectId id : leaves(d, take(d.resolve(scope)))) {
            Object o = object(d, id);
            auto* t = std::get_if<Text>(&o.shape);
            if (!t) continue;
            for (const auto& [code, v] : values) {
                Object trial = o;
                check(setAttribute(d, trial, code, v, u));
                if (locked(d, id, code)) continue;
                o = std::move(trial);
                any = true;
            }
            apply(std::get<Text>(o.shape), frame, up);
            layout(o, d.state().settings.showValues);
            put(d, std::move(o));
        }
        require(any, Err::allLocked);
    });
}

// ---- arrays ---------------------------------------------------------------------------------------

void arrayToAttribute(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1), code = c.i(2);
    Ids ids;
    if (scope != -2) ids = c.scope(scope);
    require(modifiable(code), Err::badAttribute);
    const Array* n = c.args.size() > 3 ? std::get_if<Array>(&c.args[3].v) : nullptr;
    const TextArray* t = c.args.size() > 3 ? std::get_if<TextArray>(&c.args[3].v) : nullptr;
    if (textAttribute(code) ? !t && !(n && n->empty()) : !n && !(t && t->empty())) fail(Err::badArrayType);
    std::size_t count = t ? t->size() : n ? n->size() : 0;
    auto value = [&](std::size_t i) { return t ? Value{(*t)[i]} : Value{(*n)[i]}; };
    if (scope == -2) {
        Settings s = c.set();
        require(count >= 1, Err::badArraySize);
        check(setDefault(s, code, value(0), units(s, false)));
        c.edit([&](Document& d) { d.setSettings(s); });
        return;
    }
    require(count >= ids.size(), Err::badArraySize);
    Units u = units(c.set(), false);
    c.edit([&](Document& d) {
        bool has = false, any = false;
        for (std::size_t i = 0; i < ids.size(); ++i)
            for (ObjectId id : onObject(code) ? Ids{ids[i]} : leaves(d, {ids[i]})) {
                Object o = object(d, id);
                Err e = setAttribute(d, o, code, value(i), u);
                if (e == Err::noAttribute) continue;
                check(e);
                has = true;
                if (locked(d, id, lockOf(code))) continue;
                any = true;
                put(d, std::move(o));
            }
        require(has, Err::noAttribute);
        require(any, Err::allLocked);
    });
}
void attributeToArray(Ctx& c) {
    c.open();
    std::int32_t code = c.i(2);
    Ids ids = c.scope(c.i(1));
    require(code >= 0 && code < attributeCount(), Err::badAttribute);
    Units u = units(c.set(), false);
    Array n;
    TextArray t;
    for (ObjectId id : ids) {
        std::optional<Value> v;
        for (ObjectId k : onObject(code) ? Ids{id} : leaves(c.doc(), {id})) {
            auto x = attribute(c.doc(), *c.doc().find(k), code, u);
            if (!x) continue;
            if (v && !same(*v, *x)) v = mixedValue(code); else if (!v) v = x;
        }
        if (!v) v = mixedValue(code);
        if (textAttribute(code)) t.push_back(textOf(*v)); else n.push_back(number(*v));
    }
    c.out(3, textAttribute(code) ? Value{t} : Value{n});
}
void arrayToPolygon(Ctx& c) {
    c.result({0});
    c.open();
    auto* h = c.args.size() > 1 ? std::get_if<Array>(&c.args[1].v) : nullptr;
    auto* v = c.args.size() > 2 ? std::get_if<Array>(&c.args[2].v) : nullptr;
    require(h && v, Err::badArrayType);
    std::size_t n = std::min(h->size(), v->size());
    require(n >= 1, Err::badArraySize);
    require(n >= 3, Err::fewVertices);
    Polygon p;
    for (std::size_t i = 0; i < n; ++i) p.vertices.push_back({c.x((*h)[i]), c.y((*v)[i]), false});
    if (n > 3 && p.vertices.front().x == p.vertices.back().x && p.vertices.front().y == p.vertices.back().y) { p.vertices.pop_back(); p.closed = true; }
    Object o;
    o.type = ObjectType::polygon;
    o.frame = vertexBounds(p.vertices);
    o.shape = std::move(p);
    applyDefaults(c.set().defaults, o);
    c.edit([&](Document& d) { c.result({d.add(std::move(o))}); });
}
void polygonToArray(Ctx& c) {
    c.open();
    Object o = first<Polygon>(c, c.i(1));
    Array h, v, b;
    for (const Vertex& p : std::get<Polygon>(o.shape).vertices) { h.push_back(c.fromX(p.x)); v.push_back(c.fromY(p.y)); b.push_back(p.control); }
    c.out(2, {h});
    c.out(3, {v});
    c.out(4, {b});
}

// ---- selection ------------------------------------------------------------------------------------

void merge(Ctx& c, const Ids& found, std::int32_t how) {    // 0 only, 1 add, 2 intersect, 3 subtract
    Ids now = c.doc().selection(), out;
    auto in = [](const Ids& v, ObjectId id) { return std::find(v.begin(), v.end(), id) != v.end(); };
    if (how == 0) out = found;
    else if (how == 1) { out = now; out.insert(out.end(), found.begin(), found.end()); }
    else for (ObjectId id : now) if (in(found, id) == (how == 2)) out.push_back(id);
    c.doc().select(out);
}
void select(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1), action = c.i(2);
    Ids ids = c.scope(scope);
    require(action >= 0 && action <= 2, Err::badSelectAction);
    Ids want;
    for (ObjectId id : ids) {
        ObjectId top = c.doc().topLevel(id);
        if (c.doc().find(top)->background && scope == -1) continue;    // the background is not selectable as a whole
        want.push_back(top);
    }
    if (action == 2) {
        Ids now = c.doc().selection(), add, drop;
        for (ObjectId id : want) (std::find(now.begin(), now.end(), id) == now.end() ? add : drop).push_back(id);
        merge(c, drop, 3);
        merge(c, add, 1);
    } else merge(c, want, action ? 1 : 3);
    c.area->edit.reset();
}
void selectByAttribute(Ctx& c) {
    c.open();
    std::int32_t how = c.i(1), code = c.i(2);
    require(how >= 0 && how <= 3, Err::outOfRange);
    require(searchable(code), Err::badAttribute);
    std::string text = c.s(3);
    double n = 0;
    if (!textAttribute(code)) {
        if (c.given(3) && !std::holds_alternative<std::string>(c.args[3].v)) n = c.d(3);
        else require(json::parseNumber(text, n), Err::badSelectValue);
    }
    Units u = units(c.set(), false);
    Ids found;
    for (const auto& o : c.doc().state().objects) {
        if (o->background && code != 28) continue;
        bool match = false;
        for (ObjectId id : onObject(code) ? Ids{o->id} : leaves(c.doc(), {o->id})) {
            auto v = attribute(c.doc(), *c.doc().find(id), code, u);
            if (v) match |= textAttribute(code) ? sameName(textOf(*v), text) : std::fabs(number(*v) - n) <= 1e-6;
        }
        if (match) found.push_back(o->id);
    }
    merge(c, found, how);
    c.area->edit.reset();
}
void selectByRegion(Ctx& c) {
    c.open();
    std::int32_t method = c.i(1), action = c.i(2);
    require(method == 0 || method == 1, Err::outOfRange);
    require(action >= 0 && action <= 2, Err::badSelectAction);
    double a = c.x(c.d(3)), b = c.y(c.d(4)), e = c.x(c.d(5)), f = c.y(c.d(6));
    Rect r{std::min(a, e), std::min(b, f), std::fabs(e - a), std::fabs(f - b)};
    Ids found;
    for (const auto& o : c.doc().state().objects)
        if (!o->background && !o->hidden && (method ? intersects(r, boundary(*o)) : contains(r, boundary(*o)))) found.push_back(o->id);
    if (action == 2) {
        Ids now = c.doc().selection(), add, drop;
        for (ObjectId id : found) (std::find(now.begin(), now.end(), id) == now.end() ? add : drop).push_back(id);
        merge(c, drop, 3);
        merge(c, add, 1);
    } else merge(c, found, action ? 1 : 3);
    c.area->edit.reset();
}

}  // namespace

std::span<const Entry> detail::attributeHandlers() {
    static const Entry e[] = {
        {"DR GET ARC SPECS", getArcSpecs}, {"DR Get attribute lock", getAttributeLock}, {"DR GET BOUNDARY", getBoundary},
        {"DR Get corner rounding", getCorner}, {"DR GET ENDMARKS", getEndmarks}, {"DR GET FILL ATTRIBUTES", getFill},
        {"DR Get handle state", getHandle}, {"DR GET HIGHLIGHT", getHighlight}, {"DR Get ID", getId}, {"DR GET LINE ATTRIBUTES", getLine},
        {"DR GET LINE SPECS", getLineSpecs}, {"DR Get name", getName}, {"DR Get object type", getType}, {"DR GET POLYGON VERTEX", getVertex},
        {"DR Get refnum", getRefnum}, {"DR Get rotation", getRotation}, {"DR Get text", getText}, {"DR GET TEXT ATTRIBUTES", getTextAttributes},
        {"DR Get text width", getTextWidth}, {"DR ARRAY TO ATTRIBUTE", arrayToAttribute}, {"DR Array to polygon", arrayToPolygon},
        {"DR ATTRIBUTE TO ARRAY", attributeToArray}, {"DR POLYGON TO ARRAY", polygonToArray}, {"DR LOCK", lock},
        {"DR SELECT", select}, {"DR SELECT BY ATTRIBUTE", selectByAttribute}, {"DR SELECT BY REGION", selectByRegion},
        {"DR SET ARC SPECS", setArcSpecs}, {"DR SET ATTRIBUTE LOCK", setAttributeLock}, {"DR SET CORNER ROUNDING", setCorner},
        {"DR SET ENDMARKS", setEndmarks}, {"DR SET FILL ATTRIBUTES", setFill}, {"DR SET HANDLE STATE", setHandle},
        {"DR SET HIGHLIGHT", setHighlight}, {"DR SET LINE ATTRIBUTES", setLine}, {"DR SET LINE SPECS", setLineSpecs}, {"DR SET NAME", setName},
        {"DR SET POLYGON VERTEX", setVertex}, {"DR SET REFNUM", setRefnum}, {"DR SET TEXT", setText}, {"DR SET TEXT ATTRIBUTES", setTextAttributes}};
    return e;
}

}  // namespace dr
