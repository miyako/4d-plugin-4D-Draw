// Area Control, Area Options, Rulers, Binding, Utilities and the area options extension.
#include "Internal.h"
#include "Json.h"
#include "Persistence.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace dr {

using namespace detail;

// ---- view -------------------------------------------------------------------------------------------

Rect visibleRect(const Area& a) {
    const Settings& s = a.document.state().settings;
    if (a.viewWidth <= 0 || a.viewHeight <= 0) return {0, 0, s.width, s.height};
    return {a.scroll.x, a.scroll.y, a.viewWidth * 100 / a.zoom, a.viewHeight * 100 / a.zoom};
}
void scrollTo(Area& a, Point p) {
    const Settings& s = a.document.state().settings;
    if (a.viewWidth <= 0) { a.scroll = p; return; }
    Rect v = visibleRect(a);
    auto clamp = [](double at, double before, double size, double after, double visible) {
        double lo = -before - 18, hi = size + after + 18 - visible;
        return hi <= lo ? (lo + hi) / 2 : std::clamp(at, lo, hi);
    };
    a.scroll = {clamp(p.x, s.page.left, s.width, s.page.right, v.width), clamp(p.y, s.page.top, s.height, s.page.bottom, v.height)};
}
void zoomTo(Area& a, double percent, Point keep, bool centre) {
    a.zoom = std::clamp(percent, 5.0, 6400.0);
    Rect v = visibleRect(a);
    scrollTo(a, centre ? Point{keep.x - v.width / 2, keep.y - v.height / 2} : keep);
}

namespace {

std::int32_t choice(Ctx& c, std::size_t i, std::int32_t lo, std::int32_t hi, Err e = Err::outOfRange) {
    std::int32_t v = c.i(i);
    require(v >= lo && v <= hi, e);
    return v;
}

// ---- Area Control ---------------------------------------------------------------------------------------

void doCommand(Ctx& c) {
    c.open();
    auto area = c.area;
    std::int32_t code = c.i(1);
    require((code >= 1 && code <= kToolCount) || menuName(code), Err::badCommand);
    c.unlock();
    check(runMenu(c.host, area, code));
}
void error(Ctx& c) {
    std::int32_t p = c.host.process();
    c.result({std::int32_t(lastError(p))});
    c.out(0, {lastErrorText(p)});
}
void eventFilter(Ctx& c) { c.open(); std::int32_t m = c.i(1); c.area->eventMask = m == -1 ? 0x1FFF : m & 0x1FFF; }
void expertCommand(Ctx& c) {
    c.open();
    std::int32_t code = c.i(1);
    require((code >= 1 && code <= kToolCount) || menuName(code), Err::badCommand);
    std::int32_t off = choice(c, 2, 0, 1);
    auto& v = c.area->expertDisabled;
    v.erase(std::remove(v.begin(), v.end(), code), v.end());
    if (off) v.push_back(code);
}
void expertMode(Ctx& c) {
    c.open();
    std::int32_t m = c.i(1);
    if (m == 666) { queuePrint(c.host.process(), true); return; }
    if (m == 667) { c.unlock(); check(flushPrint(c.host)); return; }
    require(m == 0 || m == 1, Err::outOfRange);
    c.area->expert = m == 1;
}
void getAreaBoundary(Ctx& c) {
    c.open();
    Rect v = visibleRect(*c.area);
    c.out(1, {c.fromX(v.x)});
    c.out(2, {c.fromY(v.y)});
    c.out(3, {c.fromX(v.right())});
    c.out(4, {c.fromY(v.bottom())});
}
void getUpdateMode(Ctx& c) { c.open(); c.result({std::int32_t(c.area->updating)}); }
void getMouse(Ctx& c) {
    c.open();
    auto area = c.area;
    if (area->kind == Area::Kind::offscreen) { c.unlock(); c.host.setOk(false); return; }
    auto p = c.host.mouse(*area);
    if (p) {
        c.out(1, {c.fromX(area->scroll.x + (p->x - area->canvas.x) * 100 / area->zoom)});
        c.out(2, {c.fromY(area->scroll.y + (p->y - area->canvas.y) * 100 / area->zoom)});
    }
    c.unlock();
    c.host.setOk(p.has_value());
}
void getZoom(Ctx& c) { c.open(); c.result({c.area->zoom}); }
void lastClick(Ctx& c) {
    c.open();
    require(c.area->lastClick.has_value(), Err::noLastClick);
    c.out(1, {c.fromX(c.area->lastClick->x)});
    c.out(2, {c.fromY(c.area->lastClick->y)});
}
void lastEvent(Ctx& c) { c.open(); c.result({c.area->lastEvent}); }
void menuStatus(Ctx& c) {
    c.open();
    std::int32_t code = c.i(1);
    MenuState s = menuState(*c.area, code);
    require(s.known, Err::badCommand);
    c.out(2, {std::int32_t(s.checked)});
    c.out(3, {std::int32_t(s.enabled)});
    std::string language = c.area->options.language == "auto" ? c.host.language() : c.area->options.language;
    c.out(4, {menuText(code, language, *c.area)});
}
void onError(Ctx& c) { setErrorMethod(c.host.process(), c.s(0)); }
void onEvent(Ctx& c) { setEventMethod(c.s(0)); }
void onMenu(Ctx& c) { c.open(); c.area->menuMethod = c.s(1); }
void redraw(Ctx& c) { c.open(); ++c.area->redraws; }
void setBackground(Ctx& c, const Ids& ids, bool on) {
    c.edit([&](Document& d) {
        for (ObjectId id : ids) {
            Object o = object(d, id);
            if (o.background == on) continue;
            o.background = on;
            put(d, std::move(o));
        }
        if (on) {
            Ids keep;
            for (ObjectId id : d.selection()) if (!d.find(id)->background) keep.push_back(id);
            d.select(keep);
        }
    });
}
void addToBackground(Ctx& c) {
    c.open();
    Ids ids;
    for (ObjectId id : c.scope(c.i(1))) ids.push_back(c.doc().topLevel(id));
    setBackground(c, ids, true);
}
void releaseBackground(Ctx& c) { c.open(); setBackground(c, c.scope(-5), false); }
void removeFromBackground(Ctx& c) {
    c.open();
    ObjectId top = c.doc().topLevel(c.i(1));
    require(top > 0, Err::badObject);
    setBackground(c, {top}, false);
}
void scrollDocument(Ctx& c) {
    c.open();
    std::int32_t m = choice(c, 3, 0, 1);
    Point p{c.x(c.d(1)), c.y(c.d(2))};
    if (m) p = {c.area->scroll.x + c.d(1) * c.unit(), c.area->scroll.y + c.d(2) * c.unit()};
    scrollTo(*c.area, p);
}
void setEnterable(Ctx& c) {
    c.open();
    std::int32_t m = choice(c, 1, 0, 1), b = choice(c, 2, 0, 1);
    c.area->enterable = m == 1;
    c.area->buttonAllowed = b == 0;
    if (!m) { c.area->edit.reset(); c.area->tool = 1; }
}
void setUpdateMode(Ctx& c) { c.open(); c.area->updating = choice(c, 1, 0, 1) == 1; if (c.area->updating) ++c.area->redraws; }
void zoom(Ctx& c) {
    c.open();
    double z = c.d(1);
    require(z >= 5 && z <= 6400, Err::badZoom);
    std::int32_t p = choice(c, 4, 0, 1);
    zoomTo(*c.area, z, {c.x(c.d(2)), c.y(c.d(3))}, p == 0);
}

// ---- Area Options -----------------------------------------------------------------------------------------

template <class F> void settings(Ctx& c, F f) {
    Settings s = c.set();
    f(s);
    c.edit([&](Document& d) { d.setSettings(std::move(s)); });
}
std::uint32_t toggled(std::uint32_t now, std::uint32_t bits, std::int32_t mode) { return mode == 0 ? now & ~bits : mode == 1 ? now | bits : now ^ bits; }
void coordinates(Ctx& c) {
    c.open();
    std::int32_t items = c.i(1);
    if (items == -1) items = 255;
    require(items >= 1 && items <= 255, Err::badDisplay);
    std::int32_t m = choice(c, 2, 0, 2);
    settings(c, [&](Settings& s) { s.coordinatePanel = toggled(s.coordinatePanel, std::uint32_t(items), m); });
}
void displayOptions(Ctx& c) {
    c.open();
    std::int32_t o = c.i(1);
    if (o == -1) o = 4095;
    require(o >= 1 && o <= 4095, Err::badDisplay);
    std::int32_t m = choice(c, 2, 0, 2);
    settings(c, [&](Settings& s) { s.display = toggled(s.display, std::uint32_t(o), m); });
}
void getDisplay(Ctx& c) { c.open(); std::int32_t n = choice(c, 1, 1, 12, Err::badDisplay); c.result({std::int32_t(c.set().display >> (n - 1) & 1)}); }
void setDisplay(Ctx& c) {
    c.open();
    std::int32_t n = choice(c, 1, 1, 12, Err::badDisplay), m = choice(c, 2, 0, 2);
    settings(c, [&](Settings& s) { s.display = toggled(s.display, 1u << (n - 1), m); });
}
void getDocumentSize(Ctx& c) { c.open(); c.out(1, {c.set().width / c.unit()}); c.out(2, {c.set().height / c.unit()}); }
void setDocumentSize(Ctx& c) {
    c.open();
    double w = c.d(1) * c.unit(), h = c.d(2) * c.unit();
    require(w > 0 && h > 0 && w <= kMaxDocument + 1e-6 && h <= kMaxDocument + 1e-6, Err::badDocumentSize);
    settings(c, [&](Settings& s) { s.width = std::min(w, kMaxDocument); s.height = std::min(h, kMaxDocument); });
}
void getDrawMode(Ctx& c) { c.open(); c.result({std::int32_t(c.set().drawFromCenter)}); }
void setDrawMode(Ctx& c) { c.open(); std::int32_t m = choice(c, 1, 0, 1); settings(c, [&](Settings& s) { s.drawFromCenter = m == 1; }); }
void getGlobals(Ctx& c) {
    GlobalPreferences p = globalPreferences();
    std::int32_t v[] = {p.write, p.read, p.selection, p.grid};
    for (int i = 0; i < 4; ++i) c.out(i, {v[i]});
    c.out(4, {p.horizontal});
    c.out(5, {p.vertical});
}
void setGlobals(Ctx& c) {
    std::int32_t w = choice(c, 0, -1, 1), r = choice(c, 1, -1, 1), s = choice(c, 2, -1, 2), g = choice(c, 3, -1, 2);
    std::string h = c.s(4), v = c.s(5);
    require(toUtf16(h).size() <= 1 && toUtf16(v).size() <= 1, Err::outOfRange);
    std::lock_guard k(globalMutex());
    auto& p = preferences();
    if (w >= 0) p.write = w;
    if (r >= 0) p.read = r;
    if (s > 0) p.selection = s;
    if (g > 0) p.grid = g;
    if (!h.empty()) p.horizontal = h;
    if (!v.empty()) p.vertical = v;
}
void getPreferences(Ctx& c) {
    c.open();
    const Preferences& p = c.set().preferences;
    std::int32_t v[] = {p.leftToRight, p.openAsObjects, p.lockAlerts, p.autoScroll, p.variableFrame, p.confirm, p.saveMethod};
    for (int i = 0; i < 7; ++i) c.out(i + 1, {v[i]});
}
void setPreferences(Ctx& c) {
    c.open();
    std::int32_t v[7];
    for (int i = 0; i < 7; ++i) v[i] = choice(c, std::size_t(i + 1), -1, i == 6 ? 2 : 1);
    settings(c, [&](Settings& s) {
        Preferences& p = s.preferences;
        bool* b[] = {&p.leftToRight, &p.openAsObjects, &p.lockAlerts, &p.autoScroll, &p.variableFrame, &p.confirm};
        for (int i = 0; i < 6; ++i) if (v[i] >= 0) *b[i] = v[i] == 1;
        if (v[6] >= 0) p.saveMethod = v[6];
    });
}

// ---- Rulers ------------------------------------------------------------------------------------------------

void arrayConvert(Ctx& c, bool toScale) {
    c.open();
    auto* a = c.args.size() > 1 ? std::get_if<Array>(&c.args[1].v) : nullptr;
    require(a, Err::badArrayType);
    Array out = *a;
    for (double& v : out) v = toScale ? c.set().ruler.baseToScale(v) : c.set().ruler.scaleToBase(v);
    c.out(2, {std::move(out)});
}
void arrayBaseToScale(Ctx& c) { arrayConvert(c, true); }
void arrayScaleToBase(Ctx& c) { arrayConvert(c, false); }
void baseToScale(Ctx& c) { c.open(); c.result({c.set().ruler.baseToScale(c.d(1))}); }
void scaleToBase(Ctx& c) { c.open(); c.result({c.set().ruler.scaleToBase(c.d(1))}); }
void getOrigin(Ctx& c) { c.open(); c.out(1, {c.set().origin.x / c.unit()}); c.out(2, {c.set().origin.y / c.unit()}); }
void setOrigin(Ctx& c) {
    c.open();
    std::int32_t m = choice(c, 3, 0, 1);
    Point p{c.d(1) * c.unit(), c.d(2) * c.unit()};
    if (m) p = {p.x + c.set().origin.x, p.y + c.set().origin.y};
    require(std::isfinite(p.x) && std::isfinite(p.y) && std::fabs(p.x) <= 1e6 && std::fabs(p.y) <= 1e6, Err::badCoordinates);
    settings(c, [&](Settings& s) { s.origin = p; });
}
void getRuler(Ctx& c) {
    c.open();
    const Ruler& r = c.set().ruler;
    c.out(1, {r.baseUnit});
    c.out(2, {r.scaleUnit});
    c.out(3, {r.baseValue});
    c.out(4, {r.scaleValue});
    c.out(5, {r.divisions});
}
void setRuler(Ctx& c) {
    c.open();
    std::int32_t b = c.i(1), s = choice(c, 2, 1, 11), n = choice(c, 5, 1, 64);
    double bv = c.d(3), sv = c.d(4);
    require((b == 1 || b == 6 || b == 11) && bv > 0 && sv > 0 && bv < 1e12 && sv < 1e12, Err::outOfRange);
    settings(c, [&](Settings& t) { t.ruler.baseUnit = b; t.ruler.scaleUnit = s; t.ruler.baseValue = bv; t.ruler.scaleValue = sv; t.ruler.divisions = n; });
}
void getRulerOptions(Ctx& c) {
    c.open();
    const Ruler& r = c.set().ruler;
    c.out(1, {std::int32_t(r.linesThroughObjects)});
    c.out(2, {std::int32_t(r.fractions)});
    c.out(3, {r.grid});
}
void setRulerOptions(Ctx& c) {
    c.open();
    std::int32_t l = choice(c, 1, -1, 1), n = choice(c, 2, -1, 1);
    double g = c.d(3);
    require(g == -1 || (g > 0 && g < 1e12), Err::outOfRange);
    settings(c, [&](Settings& s) { if (l >= 0) s.ruler.linesThroughObjects = l == 1; if (n >= 0) s.ruler.fractions = n == 1; if (g > 0) s.ruler.grid = g; });
}

// ---- Binding -----------------------------------------------------------------------------------------------

struct Bind { std::map<std::int32_t, std::pair<std::int32_t, std::int32_t>> fields; };
struct Binds { std::int32_t next = 1; std::map<std::int32_t, Bind> all; };
std::map<std::int32_t, Binds>& binds() { static std::map<std::int32_t, Binds> m; return m; }      // per process
bool bindActive(std::int32_t process, std::int32_t id) {
    for (AreaId a : Registry::shared().ids()) if (auto p = Registry::shared().get(a)) if (p->bind == id && p->bindProcess == process) return true;
    return false;
}
Bind& bindOf(std::int32_t process, std::int32_t id) {
    auto& b = binds()[process].all;
    auto it = b.find(id);
    require(it != b.end(), Err::badBind);
    return it->second;
}
void newBind(Ctx& c) {
    std::lock_guard g(globalMutex());
    auto& b = binds()[c.host.process()];
    b.all[b.next];
    c.result({b.next++});
}
void addToBind(Ctx& c) {
    std::int32_t p = c.host.process(), id = c.i(0), code = c.i(1), table = c.i(2), field = c.i(3);
    { std::lock_guard g(globalMutex()); bindOf(p, id); }
    require(code >= 0 && code < attributeCount(), Err::badAttribute);
    FieldInfo f = take(c.host.fieldInfo(table, field));
    using K = FieldInfo::Kind;
    require(textAttribute(code) ? f.kind == K::text : f.kind == K::number || f.kind == K::text, Err::badFieldType);
    std::lock_guard g(globalMutex());
    auto& m = bindOf(p, id).fields;
    require(!m.count(code), Err::bindDuplicate);
    for (const auto& e : m) require(e.second != std::pair{table, field}, Err::bindDuplicate);
    m[code] = {table, field};
}
void removeFromBind(Ctx& c) {
    std::lock_guard g(globalMutex());
    auto& m = bindOf(c.host.process(), c.i(0)).fields;
    require(m.erase(c.i(1)) == 1, Err::badAttribute);
}
void deleteBind(Ctx& c) {
    std::int32_t p = c.host.process(), id = c.i(0);
    { std::lock_guard g(globalMutex()); bindOf(p, id); }
    require(!bindActive(p, id), Err::bindInUse);
    std::lock_guard g(globalMutex());
    binds()[p].all.erase(id);
}
void activateBind(Ctx& c) {
    c.open();
    std::int32_t p = c.host.process(), id = c.i(1);
    { std::lock_guard g(globalMutex()); bindOf(p, id); }
    std::int32_t direction = choice(c, 2, 1, 2);            // 1 drawing -> fields, 2 fields -> drawing
    require(!c.area->bind || c.area->bind == id, Err::bindInUse);
    c.area->bind = id;
    c.area->bindProcess = p;
    c.area->bound.clear();
    auto area = c.area;
    c.unlock();
    if (direction == 2) bindIn(c.host, area); else bindOut(c.host, area);
}
void deactivateBind(Ctx& c) { c.open(); c.area->bind = 0; c.area->bound.clear(); }

std::map<std::int32_t, std::pair<std::int32_t, std::int32_t>> bindFields(const Area& a) {
    std::lock_guard g(globalMutex());
    auto p = binds().find(a.bindProcess);
    if (p == binds().end()) return {};
    auto b = p->second.all.find(a.bind);
    return b == p->second.all.end() ? std::map<std::int32_t, std::pair<std::int32_t, std::int32_t>>{} : b->second.fields;
}

// ---- Utilities ----------------------------------------------------------------------------------------------

void colorToIndexCommand(Ctx& c) { c.result({0}); std::int32_t v = c.i(0); require(validColor(v), Err::badColor); c.result({colorToIndex(v)}); }
void indexToColorCommand(Ctx& c) { c.result({0}); std::int32_t v = c.i(0); require(v >= 1 && v <= 256, Err::badColorIndex); c.result({indexToColor(v)}); }
void colorToRgb(Ctx& c) {
    std::int32_t v = c.i(0);
    require(validColor(v), Err::badColor);
    c.out(1, {(v >> 16 & 255) * 257});
    c.out(2, {(v >> 8 & 255) * 257});
    c.out(3, {(v & 255) * 257});
}
void rgbToColor(Ctx& c) {
    c.result({0});
    std::int32_t v = 0;
    for (std::size_t i = 0; i < 3; ++i) v = v << 8 | choice(c, i, 0, 65535, Err::badRgb) >> 8;
    c.result({v});
}
void fontNameCommand(Ctx& c) { c.result({fontName(c.i(0))}); }
void fontNumberCommand(Ctx& c) { std::int32_t n = fontNumber(c.s(0)); c.result({n}); require(n >= 0, Err::badFont); }
void clipboardToPicture(Ctx& c) { c.result({take(c.host.clipboard())}); }
void pictureToClipboard(Ctx& c) {
    PictureValue p = c.picture(0);
    require(!p.bytes.empty(), Err::noPicture);
    check(c.host.setClipboard(p));
}

// ---- area options (extension) ----------------------------------------------------------------------------------

void setAreaOptions(Ctx& c) {
    c.open();
    json::Value v;
    std::string text = c.json(1);
    require(!text.empty() && json::parse(text, v) && v.isObject(), Err::outOfRange);
    AreaOptions o = c.area->options;
    bool showData = c.doc().state().showData;
    auto word = [](const json::Value& x, std::string& out, std::initializer_list<const char*> allowed) {
        require(x.isString() && std::any_of(allowed.begin(), allowed.end(), [&](const char* a) { return x.string() == a; }), Err::outOfRange);
        out = x.string();
    };
    auto whole = [](const json::Value& x, std::int32_t& out, int lo, int hi) { require(x.isInteger() && x.number() >= lo && x.number() <= hi, Err::outOfRange); out = x.integer(); };
    for (const auto& [k, x] : v.members()) {
        if (k == "appearance") word(x, o.appearance, {"auto", "light", "dark"});
        else if (k == "canvas") word(x, o.canvas, {"paper", "adaptive"});
        else if (k == "language") word(x, o.language, {"auto", "en", "ja", "fr", "de", "es"});
        else if (k == "pictureFormat") word(x, o.pictureFormat, {"png", "svg"});
        else if (k == "expressions") word(x, o.expressions, {"never", "trusted", "always"});
        else if (k == "pictureScale") { require(x.isNumber() && x.number() >= 1 && x.number() <= 8, Err::outOfRange); o.pictureScale = x.number(); }
        else if (k == "bitmapDpi") whole(x, o.bitmapDpi, 72, 1200);
        else if (k == "undoLevels") whole(x, o.undoLevels, 0, 1000);
        else if (k == "showData") { require(x.isBool(), Err::outOfRange); showData = x.boolean(); }
        else fail(Err::outOfRange, "Unknown area option: " + k);
    }
    if (showData != c.doc().state().showData) c.doc().setLive(c.doc().state().live, showData);
    bool policy = o.expressions != c.area->options.expressions;
    c.area->options = o;
    c.doc().setUndoLevels(o.undoLevels);
    ++c.area->redraws;
    if (policy && c.set().showValues) { auto a = c.area; c.unlock(); refreshReferences(c.host, a); }
}
void getAreaOptions(Ctx& c) {
    c.open();
    const AreaOptions& o = c.area->options;
    json::Value v = json::Value::object();
    v.append("appearance", o.appearance);
    v.append("canvas", o.canvas);
    v.append("language", o.language);
    v.append("pictureFormat", o.pictureFormat);
    v.append("pictureScale", o.pictureScale);
    v.append("bitmapDpi", o.bitmapDpi);
    v.append("expressions", o.expressions);
    v.append("undoLevels", o.undoLevels);
    v.append("showData", c.doc().state().showData);
    c.result({JsonText{v.dump()}});
}

}  // namespace

// Selection -> fields. Mixed or missing values write -32000 or *****.
void bindOut(Host& host, const std::shared_ptr<Area>& area) {
    std::vector<std::tuple<std::int32_t, std::int32_t, std::int32_t, Value>> writes;
    {
        std::lock_guard g(area->mutex);
        if (!area->bind) return;
        const Document& d = area->document;
        Units u = units(d.state().settings, true);
        for (const auto& [code, field] : bindFields(*area)) {
            std::optional<Value> v;
            for (ObjectId id : leaves(d, d.selection())) {
                auto x = attribute(d, *d.find(id), code, u);
                if (!x) continue;
                if (v && !same(*v, *x)) { v = mixedValue(code); break; }
                v = x;
            }
            if (!v) v = mixedValue(code);
            auto& last = area->bound[code];
            if (!std::holds_alternative<std::monostate>(last.v) && same(last, *v)) continue;
            last = *v;
            writes.push_back({code, field.first, field.second, *v});
        }
    }
    for (const auto& [code, t, f, v] : writes) host.writeField(t, f, v);
}
// Fields -> selection. A value the attribute cannot take is replaced by the previous one.
void bindIn(Host& host, const std::shared_ptr<Area>& area) {
    std::map<std::int32_t, std::pair<std::int32_t, std::int32_t>> fields;
    { std::lock_guard g(area->mutex); if (!area->bind) return; fields = bindFields(*area); }
    std::vector<std::tuple<std::int32_t, std::int32_t, Value>> restore;
    for (const auto& [code, field] : fields) {
        auto v = host.readField(field.first, field.second);
        if (!v) continue;
        std::lock_guard g(area->mutex);
        auto& last = area->bound[code];
        if (!std::holds_alternative<std::monostate>(last.v) && same(last, v.value)) continue;
        Document& d = area->document;
        if (d.selection().empty()) continue;
        Err e = modifiable(code) ? Err::ok : Err::badAttribute;
        if (e == Err::ok) {
            try {
                e = d.transact("Bind", [&](Document& t) {
                    Units u = units(t.state().settings, true);
                    bool any = false;
                    for (ObjectId id : code <= 11 || code >= 25 ? t.selection() : leaves(t, t.selection())) {
                        Object o = object(t, id);
                        if (locked(t, id, lockOf(code))) continue;
                        Err k = setAttribute(t, o, code, v.value, u);
                        if (k == Err::noAttribute) continue;
                        if (k != Err::ok) return k;
                        put(t, std::move(o));
                        any = true;
                    }
                    return any ? Err::ok : Err::allLocked;
                });
            } catch (const Fail& f) { e = f.code; }
        }
        if (e == Err::ok) last = v.value;
        else if (!std::holds_alternative<std::monostate>(last.v)) restore.push_back({field.first, field.second, last});
    }
    for (const auto& [t, f, v] : restore) host.writeField(t, f, v);
    bindOut(host, area);
}
void deliverEvents(Host& host, const std::shared_ptr<Area>& area, const std::function<void(std::int32_t)>& deliver) {
    for (;;) {
        std::vector<std::int32_t> e;
        { std::lock_guard g(area->mutex); e.swap(area->pendingEvents); }
        if (e.empty()) return;
        if (area->bind) bindOut(host, area);
        for (std::int32_t code : e) deliver(code);
    }
}

namespace detail { std::map<std::int32_t, std::pair<std::int32_t, std::int32_t>> activeBind(const Area& a) { return a.bind ? bindFields(a) : std::map<std::int32_t, std::pair<std::int32_t, std::int32_t>>{}; } }
namespace detail { void forgetBinds(std::int32_t process) { std::lock_guard g(globalMutex()); binds().erase(process); } }

std::span<const Entry> detail::areaHandlers() {
    static const Entry e[] = {
        {"DR ADD TO BACKGROUND", addToBackground}, {"DR DO COMMAND", doCommand}, {"DR Error", error}, {"DR EVENT FILTER", eventFilter},
        {"DR EXPERT COMMAND", expertCommand}, {"DR EXPERT MODE", expertMode}, {"DR GET AREA BOUNDARY", getAreaBoundary},
        {"DR Get update mode", getUpdateMode}, {"DR GET MOUSE", getMouse}, {"DR Get zoom", getZoom}, {"DR LAST CLICK", lastClick},
        {"DR Last event", lastEvent}, {"DR MENU STATUS", menuStatus}, {"DR ON ERROR", onError}, {"DR ON EVENT", onEvent}, {"DR ON MENU", onMenu},
        {"DR REDRAW", redraw}, {"DR RELEASE BACKGROUND", releaseBackground}, {"DR REMOVE FROM BACKGROUND", removeFromBackground},
        {"DR SCROLL DOCUMENT", scrollDocument}, {"DR SET ENTERABLE", setEnterable}, {"DR SET UPDATE MODE", setUpdateMode}, {"DR ZOOM", zoom},
        {"DR COORDINATES", coordinates}, {"DR DISPLAY OPTIONS", displayOptions}, {"DR Get display", getDisplay},
        {"DR GET DOCUMENT SIZE", getDocumentSize}, {"DR Get draw mode", getDrawMode}, {"DR GET GLOBAL PREFERENCES", getGlobals},
        {"DR GET PREFERENCES", getPreferences}, {"DR SET DISPLAY", setDisplay}, {"DR SET DOCUMENT SIZE", setDocumentSize},
        {"DR SET DRAW MODE", setDrawMode}, {"DR SET GLOBAL PREFERENCES", setGlobals}, {"DR SET PREFERENCES", setPreferences},
        {"DR ARRAY BASE TO SCALE", arrayBaseToScale}, {"DR ARRAY SCALE TO BASE", arrayScaleToBase}, {"DR Base to scale", baseToScale},
        {"DR GET ORIGIN", getOrigin}, {"DR GET RULER", getRuler}, {"DR GET RULER OPTIONS", getRulerOptions}, {"DR Scale to base", scaleToBase},
        {"DR SET ORIGIN", setOrigin}, {"DR SET RULER", setRuler}, {"DR SET RULER OPTIONS", setRulerOptions},
        {"DR New bind", newBind}, {"DR ADD TO BIND", addToBind}, {"DR REMOVE FROM BIND", removeFromBind}, {"DR DELETE BIND", deleteBind},
        {"DR ACTIVATE BIND", activateBind}, {"DR DEACTIVATE BIND", deactivateBind},
        {"DR Color to index", colorToIndexCommand}, {"DR Index to color", indexToColorCommand}, {"DR COLOR TO RGB", colorToRgb},
        {"DR RGB to color", rgbToColor}, {"DR Font name", fontNameCommand}, {"DR Font number", fontNumberCommand},
        {"DR Clipboard to picture", clipboardToPicture}, {"DR PICTURE TO CLIPBOARD", pictureToClipboard},
        {"DR SET AREA OPTIONS", setAreaOptions}, {"DR Get area options", getAreaOptions}};
    return e;
}

}  // namespace dr
