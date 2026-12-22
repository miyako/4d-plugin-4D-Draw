// Menu commands. The interface, DR DO COMMAND and the keyboard all end here.
#include "Internal.h"
#include "PdfPage.h"
#include "Strings.h"
#include <algorithm>
#include <cmath>

namespace dr {

using namespace detail;

namespace detail {

const std::vector<std::int32_t>& menuSizes() { static const std::vector<std::int32_t> v{8, 9, 10, 12, 14, 18, 24, 36, 48, 60, 72}; return v; }
double gridStep(const Settings& s) { return std::max(0.5, s.ruler.scaleToBase(s.ruler.grid) * s.ruler.pointsPerBase()); }

std::string menuText(std::int32_t code, const std::string& language, const Area& a) {
    if (code >= 8001 && code <= 8999) {
        auto f = services().families();
        std::size_t i = std::size_t(code - 8001);
        return i < f.size() ? f[i] : "";
    }
    if (code >= 9001 && code <= 9999) {
        std::size_t i = std::size_t(code - 9001);
        return i < menuSizes().size() ? std::to_string(menuSizes()[i]) : "";
    }
    const char* kind = code >= 12001 && code <= 12036 ? "menu.12001" : code >= 13001 && code <= 13256 ? "menu.13001"
                     : code >= 14001 && code <= 14036 ? "menu.14001" : code >= 15001 && code <= 15256 ? "menu.15001" : nullptr;
    if (kind) return std::string(tr(language, kind)) + " " + std::to_string(code % 1000);
    if (code == 7006) return tr(language, a.document.state().settings.showValues ? "menu.7006.references" : "menu.7006.values");
    std::string key = "menu." + std::to_string(code);
    return tr(language, key.c_str());
}

}  // namespace detail

bool isPanelCode(std::int32_t code) {
    switch (code) {
        case 1012: case 3005: case 4015: case 4017: case 4018: case 4023: case 4024: case 4025: case 5006: case 6010: case 6011: case 6012:
        case 7001: case 7002: case 7003: case 7014: case 16006: return true;
        default: return false;
    }
}

static bool isHeader(std::int32_t c) {
    switch (c) { case 3001: case 3002: case 3003: case 3004: case 4001: case 4002: case 4004: case 4005: case 4007: case 4008: case 6006: return true; default: return false; }
}
static std::uint32_t displayBit(std::int32_t code) { return code >= 18001 && code <= 18007 ? 1u << (code - 18001) : 0; }
static const double kWidths[] = {0.25, 1, 2, 4, 6};

MenuState menuState(const Area& a, std::int32_t code) {
    MenuState m;
    m.known = (code >= 1 && code <= kToolCount) || code == kRedo || menuName(code);
    if (!m.known) return m;
    const Document& d = a.document;
    const Settings& s = d.state().settings;
    const Ids& sel = d.selection();
    bool any = !sel.empty(), objects = !d.state().objects.empty();
    bool oneText = false, oneGroup = false, onePolygon = false, oneRound = false, oneReference = false, smooth = false, sharp = false;
    for (ObjectId id : sel) if (auto o = d.find(id); o && o->type == ObjectType::group) oneGroup = true;
    // A drawing with a very large selection must not make every menu slow: the first 2,000 decide.
    Ids some(sel.begin(), sel.begin() + std::ptrdiff_t(std::min<std::size_t>(sel.size(), 2000)));
    Ids all = leaves(d, some);
    std::optional<Value> values[29];
    bool mixed[29] = {};
    Units u = units(s, false);
    auto same1 = [&](int c) {
        for (ObjectId id : all) {
            auto v = attribute(d, *d.find(id), c, u);
            if (!v) continue;
            if (values[c] && !same(*values[c], *v)) { mixed[c] = true; return; }
            values[c] = v;
        }
    };
    auto number1 = [&](int c, double fallback) { same1(c); return mixed[c] ? -1 : values[c] ? number(*values[c]) : any ? -1 : fallback; };
    for (ObjectId id : all) {
        auto o = d.find(id);
        if (auto* t = std::get_if<Text>(&o->shape)) { oneText = true; oneReference |= !t->references.empty(); }
        if (auto* p = std::get_if<Polygon>(&o->shape)) { onePolygon = true; (p->smooth ? smooth : sharp) = true; }
        oneRound |= std::holds_alternative<Rectangle>(o->shape);
    }
    TextStyle style = s.defaults.textStyle;
    std::int32_t justify = std::int32_t(s.defaults.justify);
    bool knownStyle = !any && !a.edit;
    if (a.edit) {
        if (auto o = d.find(a.edit->object)) if (auto* t = std::get_if<Text>(&o->shape)) {
            style = a.edit->first == a.edit->last && a.typing ? *a.typing : styleAt(*t, a.edit->first == a.edit->last ? std::max(0, a.edit->first - 1) : a.edit->first);
            justify = std::int32_t(t->justify);
            knownStyle = true;
        }
    } else if (oneText) for (ObjectId id : all) if (auto* t = std::get_if<Text>(&d.find(id)->shape)) { style = styleAt(*t, 0); justify = std::int32_t(t->justify); knownStyle = true; break; }

    bool on = a.enterable;
    if (code >= 1 && code <= kToolCount) { m.checked = a.tool == code; m.enabled = on; }
    else if (code >= 8001 && code <= 8999) { auto f = services().families(); std::size_t i = std::size_t(code - 8001); m.enabled = on && i < f.size() && (oneText || a.edit || !any); m.checked = knownStyle && i < f.size() && sameName(f[i], style.font); }
    else if (code >= 9001 && code <= 9999) { std::size_t i = std::size_t(code - 9001); m.enabled = on && i < menuSizes().size() && (oneText || a.edit || !any); m.checked = knownStyle && i < menuSizes().size() && std::fabs(menuSizes()[i] - style.size) < 0.01; }
    else if (code >= 10001 && code <= 10006) { m.enabled = on && (oneText || a.edit || !any); m.checked = knownStyle && (code == 10001 ? style.style == 0 : (style.style >> (code - 10002) & 1)); }
    else if (code >= 11001 && code <= 11003) { m.enabled = on && (oneText || !any); m.checked = knownStyle && justify == code - 11001; }
    else if (code >= 12001 && code <= 12036) { m.enabled = on; m.checked = number1(12, s.defaults.fill.pattern) == code - 12000; }
    else if (code >= 13001 && code <= 13256) { m.enabled = on; m.checked = number1(13, s.defaults.fill.color) == indexToColor(code - 13000); }
    else if (code >= 14001 && code <= 14036) { m.enabled = on; m.checked = number1(14, s.defaults.line.pattern) == code - 14000; }
    else if (code >= 15001 && code <= 15256) { m.enabled = on; m.checked = number1(15, s.defaults.line.color) == indexToColor(code - 15000); }
    else if (code >= 16001 && code <= 16006) {
        m.enabled = on;
        double w = number1(16, s.defaults.line.width);
        if (code < 16006) m.checked = std::fabs(w - kWidths[code - 16001]) < 1e-6;
        else m.checked = w >= 0 && std::none_of(std::begin(kWidths), std::end(kWidths), [&](double k) { return std::fabs(k - w) < 1e-6; });
    } else if (code >= 17001 && code <= 17007) {
        m.enabled = on;
        m.checked = code <= 17004 ? number1(18, int(s.defaults.endmarks.at)) == code - 17001 : number1(17, int(s.defaults.endmarks.kind)) == code - 17005;
    } else if (displayBit(code)) { m.enabled = true; m.checked = s.display & displayBit(code); }
    else switch (code) {
        case 1003: m.enabled = d.modified() || a.path.empty(); break;
        case 1006: m.enabled = !a.name.empty(); break;
        case 1009: case 1012: m.enabled = objects; break;
        case 1011: m.enabled = a.kind == Area::Kind::form; break;
        case 1013: case 1015: m.enabled = on; break;
        case 1014: m.enabled = any; break;
        case 2001: m.enabled = on && d.canUndo(); break;
        case kRedo: m.enabled = on && d.canRedo(); break;
        case 2003: case 2006: m.enabled = on && (any || a.edit); break;
        case 2004: m.enabled = any || a.edit; break;
        case 2007: case 4012: case 4013: case 5007: case 5009: case 5010: case 5014: case 5001: case 5002: case 5003: case 5004: case 4020:
            m.enabled = on && any;
            if (code == 4012) { m.enabled = on && onePolygon; m.checked = a.mode == Area::Mode::reshape; }
            if (code == 4013) m.checked = a.mode == Area::Mode::rotate;
            break;
        case 2009: m.enabled = on && objects; break;
        case 4010: m.enabled = on && sharp; m.checked = smooth && !sharp; break;
        case 4011: m.enabled = on && smooth; break;
        case 4015: m.enabled = on && (oneRound || !any); break;
        case 4017: case 4018: m.enabled = any; break;
        case 4023: m.enabled = on && std::any_of(some.begin(), some.end(), [&](ObjectId id) { auto o = d.find(id); return o && o->type == ObjectType::line; }); break;
        case 4024: case 4025: m.enabled = on && any; break;
        case 7016: m.enabled = d.state().live != nullptr || !d.state().showData; m.checked = d.state().showData; break;
        case 3005: m.enabled = on && (oneText || a.edit || !any); break;
        case 4021: m.enabled = on && std::any_of(d.state().objects.begin(), d.state().objects.end(), [](const ObjectPtr& o) { return o->hidden; }); break;
        case 5006: case 5011: m.enabled = on && sel.size() >= 2; break;
        case 5012: m.enabled = on && oneGroup; break;
        case 6001: m.enabled = std::fabs(a.zoom - 100) > 1e-9; m.checked = !m.enabled; break;
        case 6003: m.enabled = a.zoom > 5; break;
        case 6004: m.enabled = a.zoom < 6400; break;
        case 6008: m.enabled = true; m.checked = s.ruler.snap; break;
        case 6014: m.enabled = on && std::any_of(d.state().objects.begin(), d.state().objects.end(), [](const ObjectPtr& o) { return o->background; }); break;
        case 7003: m.enabled = on && a.edit && a.edit->first != a.edit->last; break;
        case 7002: case 7004: m.enabled = on && oneReference; break;
        case 1002: case 1004: case 1008: case 2005: case 6002: case 6010: case 6011: case 6012: case 7001: case 7006: case 7014: m.enabled = on || code == 1004 || code == 6002; break;
        default: m.enabled = true; break;                     // submenu titles
    }
    if (a.expert && std::find(a.expertDisabled.begin(), a.expertDisabled.end(), code) != a.expertDisabled.end()) m.enabled = false;
    return m;
}

namespace {

Err save(Host& host, const std::shared_ptr<Area>& area, bool ask) {
    std::string path, type;
    { std::lock_guard g(area->mutex); path = area->path; type = area->pathType; }
    if (type != "4dw") ask = true;                           // a picture file holds less than the drawing
    return invoke(host, "DR SAVE DOCUMENT", {{area->id}, {ask ? std::string() : path}, {std::string("4DW")}, {0}});
}
Err saveTemplate(Host& host, const std::shared_ptr<Area>& area) {
    Bytes b;
    std::string name;
    { std::lock_guard g(area->mutex); b = area->document.serialize(); name = area->name; }
    std::string path = host.templatePath(name);
    return path.empty() ? Err::disabled : host.writeFile(path, b);
}
Err pageSetup(Host& host, const std::shared_ptr<Area>& area) {
    auto r = host.pageSetup();
    if (!r) return r.error;
    auto p = host.paper();
    if (!p) return Err::ok;
    std::lock_guard g(area->mutex);
    Settings s = area->document.state().settings;
    s.page = *p;
    return area->document.transact("Page Setup", [&](Document& d) { d.setSettings(s); return Err::ok; });
}

// ---- clipboard. Text while text is edited, objects otherwise ---------------------------------------------

Err copy(Host& host, const std::shared_ptr<Area>& area, bool cut) {
    std::string text;
    {
        std::lock_guard g(area->mutex);
        if (auto e = currentEdit(*area)) {
            if (e->first == e->last) return Err::ok;
            auto o = area->document.find(e->object);
            Displayed s = shown(area->document, std::get<Text>(o->shape));
            std::int32_t a = s.fromContent(e->first), b = s.fromContent(e->last);
            text = toUtf8(std::u16string_view(s.text.content).substr(std::size_t(a), std::size_t(b - a)));
        }
    }
    if (!text.empty()) host.setClipboardText(text);
    else {
        auto p = areaPicture(area, 0, 0);
        if (!p) return p.error;
        if (Err e = host.setClipboard(p.value); e != Err::ok) return e;
    }
    return cut ? runMenu(host, area, 2006) : Err::ok;
}
Err replaceEdit(Area& a, const std::u16string& with) {
    auto e = currentEdit(a);
    if (!e) return Err::notEditing;
    if (locked(a.document, e->object, 23)) return Err::editingLocked;
    Object o = object(a.document, e->object);
    replaceText(std::get<Text>(o.shape), e->first, e->last, with, a.typing);
    layout(o, a.document.state().settings.showValues);
    a.document.breakTyping();
    Err r = a.document.transact("Text", [&](Document& d) { put(d, std::move(o)); return Err::ok; });
    if (r == Err::ok) a.edit->first = a.edit->last = e->first + std::int32_t(with.size());
    return r;
}
Err paste(Host& host, const std::shared_ptr<Area>& area) {
    bool editing;
    { std::lock_guard g(area->mutex); editing = currentEdit(*area).has_value(); }
    if (editing) {
        std::u16string t = plainText(toUtf16(host.clipboardText()));
        if (t.empty()) return Err::ok;
        std::lock_guard g(area->mutex);
        return replaceEdit(*area, t);
    }
    auto p = host.clipboard();
    if (p && !p.value.bytes.empty()) {
        std::lock_guard g(area->mutex);
        pasteInto(*area, p.value, 12);
        return Err::ok;
    }
    std::string t = host.clipboardText();
    if (t.empty()) return p.error == Err::ok ? Err::clipboardNoPicture : p.error;
    std::lock_guard g(area->mutex);
    pasteText(*area, t);
    return Err::ok;
}

// ---- edits without a command of their own -----------------------------------------------------------------

template <class F> Err onSelection(Area& a, const char* label, int lock, F f) {
    Ids ids = take(a.document.resolve(0));
    return a.document.transact(label, [&](Document& d) {
        bool any = false;
        for (ObjectId id : ids) {
            if (locked(d, id, lock)) continue;
            Object o = object(d, id);
            f(d, o);
            put(d, std::move(o));
            any = true;
        }
        return any ? Err::ok : Err::allLocked;
    });
}
Err smoothPolygons(Area& a, bool on) {
    return a.document.transact(on ? "Smooth" : "Unsmooth", [&](Document& d) {
        bool found = false, any = false;
        for (ObjectId id : leaves(d, take(d.resolve(0)))) {
            Object o = object(d, id);
            auto* p = std::get_if<Polygon>(&o.shape);
            if (!p) continue;
            found = true;
            if (p->smooth == on || locked(d, id, 25)) continue;
            p->smooth = on;
            put(d, std::move(o));
            any = true;
        }
        return any ? Err::ok : found ? Err::allLocked : Err::wrongType;
    });
}
Err showAll(Area& a) {
    return a.document.transact("Show All", [&](Document& d) {
        bool any = false;
        Snapshot s = d.state();
        for (const auto& p : s.objects) if (p->hidden) { Object o = *p; o.hidden = false; put(d, std::move(o)); any = true; }
        return any ? Err::ok : Err::noInvisible;
    });
}
Err flip(Area& a, bool horizontal) {
    Rect u = unionBounds(a.document, take(a.document.resolve(0)));
    double axis = horizontal ? u.center().x : u.center().y;
    return onSelection(a, horizontal ? "Flip Horizontal" : "Flip Vertical", 7, [&](Document&, Object& o) { mirror(o, horizontal, axis); });
}
Err alignToGrid(Area& a) {
    const Settings& s = a.document.state().settings;
    double g = gridStep(s);
    Point origin = s.origin;
    return onSelection(a, "Align to Grid", 7, [&](Document&, Object& o) {
        Rect b = boundary(o);
        translate(o, origin.x + std::round((b.x - origin.x) / g) * g - b.x, origin.y + std::round((b.y - origin.y) / g) * g - b.y);
    });
}
Err duplicate(Area& a) {
    Ids ids = take(a.document.resolve(0));
    return a.document.transact("Duplicate", [&](Document& d) {
        d.select(append(d, subset(d, ids), 12, 12, false));
        return Err::ok;
    });
}
Err unreference(Area& a) {
    auto e = currentEdit(a);
    return a.document.transact("Unreference", [&](Document& d) {
        bool any = false;
        for (ObjectId id : e ? Ids{e->object} : leaves(d, take(d.resolve(0)))) {
            Object o = object(d, id);
            auto* t = std::get_if<Text>(&o.shape);
            if (!t || t->references.empty()) continue;
            if (locked(d, id, 23)) continue;
            bool values = d.state().settings.showValues;
            for (std::size_t i = t->references.size(); i-- > 0;) {
                Reference r = t->references[i];
                if (e && e->first != e->last && (r.at < e->first || r.at >= e->last)) continue;
                std::string text = values && r.value ? *r.value : referenceName(r);
                replaceText(*t, r.at, r.at + 1, plainText(toUtf16(text)), styleAt(*t, r.at));
                any = true;
            }
            layout(o, values);
            put(d, std::move(o));
        }
        return any ? Err::ok : Err::noAttribute;
    });
}
Err display(Area& a, std::uint32_t bit) {
    Settings s = a.document.state().settings;
    s.display ^= bit;
    return a.document.transact("Display", [&](Document& d) { d.setSettings(s); return Err::ok; });
}

Err run(Host& host, const std::shared_ptr<Area>& area, std::int32_t code) {
    Area& a = *area;
    std::int32_t id = a.id;
    auto L = [](std::int32_t v) { return Value{v}; };
    auto T = [](std::string v) { return Value{std::move(v)}; };
    const Value none = L(-1);
    std::unique_lock lock(a.mutex);
    bool editing = currentEdit(a).has_value();
    std::int32_t scope = a.document.selection().empty() ? -2 : 0, text = editing ? -3 : scope;
    auto needsScope = [&] { return editing ? -3 : 0; };
    if (code >= 1 && code <= kToolCount) {
        a.tool = code;
        a.mode = Area::Mode::select;
        if (code != 1) { a.edit.reset(); a.typing.reset(); a.document.breakTyping(); }
        return Err::ok;
    }
    if (isPanelCode(code)) {                                 // a panel with nothing to change does not open
        bool expert = std::exchange(a.expert, false), enabled = menuState(a, code).enabled;
        a.expert = expert;
        if (!enabled) return Err::disabled;
        a.panel = code;
        return Err::ok;
    }
    if (isHeader(code)) return Err::ok;
    if (std::uint32_t b = displayBit(code)) return display(a, b);
    TextStyle now = a.document.state().settings.defaults.textStyle;
    if (code >= 10001 && code <= 10006) {                    // a style toggles according to the first character
        if (editing) {
            auto o = a.document.find(a.edit->object);
            const Text& t = std::get<Text>(o->shape);
            now = a.edit->first == a.edit->last ? (a.typing ? *a.typing : styleAt(t, std::max(0, a.edit->first - 1))) : styleAt(t, a.edit->first);
        } else if (scope == 0) for (ObjectId k : leaves(a.document, a.document.selection())) if (auto* t = std::get_if<Text>(&a.document.find(k)->shape)) { now = styleAt(*t, 0); break; }
    }
    lock.unlock();
    auto attributes = [&](Value font, Value size, Value style) { return invoke(host, "DR SET TEXT ATTRIBUTES", {L(id), L(text), font, size, style, none, none, none}); };
    if (code >= 8001 && code <= 8999) {
        auto f = services().families();
        std::size_t i = std::size_t(code - 8001);
        if (i >= f.size()) return Err::badFont;
        return attributes(L(fontNumberOf(f[i])), none, none);
    }
    if (code >= 9001 && code <= 9999) { std::size_t i = std::size_t(code - 9001); return i < menuSizes().size() ? attributes(none, L(menuSizes()[i]), none) : Err::badCommand; }
    if (code == 10001) return attributes(none, none, L(0));
    if (code >= 10002 && code <= 10006) return attributes(none, none, L(now.style ^ 1 << (code - 10002)));
    if (code >= 11001 && code <= 11003) return invoke(host, "DR SET TEXT ATTRIBUTES", {L(id), L(scope), none, none, none, L(code - 11001), none, none});
    if (code >= 12001 && code <= 12036) return invoke(host, "DR SET FILL ATTRIBUTES", {L(id), L(scope), L(code - 12000), none});
    if (code >= 13001 && code <= 13256) {
        // For text, the fill colour is its colour. Characters first while text is edited.
        if (editing) { std::lock_guard g(a.mutex); std::int32_t color = indexToColor(code - 13000); return a.document.transact("Color", [&](Document& d) { auto e = a.edit; changeText(d, {}, &*e, &a.typing, 13, [&](TextStyle& s) { s.color = color; }); return Err::ok; }); }
        return invoke(host, "DR SET FILL ATTRIBUTES", {L(id), L(scope), none, L(indexToColor(code - 13000))});
    }
    if (code >= 14001 && code <= 14036) return invoke(host, "DR SET LINE ATTRIBUTES", {L(id), L(scope), L(code - 14000), none, none});
    if (code >= 15001 && code <= 15256) return invoke(host, "DR SET LINE ATTRIBUTES", {L(id), L(scope), none, L(indexToColor(code - 15000)), none});
    if (code >= 16001 && code <= 16005) return invoke(host, "DR SET LINE ATTRIBUTES", {L(id), L(scope), none, none, Value{kWidths[code - 16001]}});
    if (code >= 17001 && code <= 17004) return invoke(host, "DR SET ENDMARKS", {L(id), L(scope), none, L(code - 17001)});
    if (code == 17006 || code == 17007) return invoke(host, "DR SET ENDMARKS", {L(id), L(scope), L(code - 17005), none});

    switch (code) {
        case 1001: return invoke(host, "DR NEW DRAWING", {L(id)});
        case 1002: return invoke(host, "DR OPEN DOCUMENT", {L(id), T(""), L(0)});
        case 1003: return save(host, area, false);
        case 1004: return invoke(host, "DR SAVE DOCUMENT", {L(id), T(""), T("4DW"), L(0)});
        case 1006: return saveTemplate(host, area);
        case 1008: return pageSetup(host, area);
        case 1009: return invoke(host, "DR PRINT", {L(id), L(1), L(1)});
        case 1011: host.openFullWindow(area); return Err::ok;
        case 1013: return invoke(host, "DR OPEN DOCUMENT", {L(id), T(""), L(1)});
        case 1015: return openPdf(host, area);
        case 1014: return invoke(host, "DR SAVE DOCUMENT", {L(id), T(""), T("PNG"), L(1)});
        case 2003: return copy(host, area, true);
        case 2004: return copy(host, area, false);
        case 2005: return paste(host, area);
        case 4020: return invoke(host, "DR HIDE", {L(id), L(0), L(1)});
        case 5011: return invoke(host, "DR GROUP", {L(id), L(0)});
        case 5012: return invoke(host, "DR UNGROUP", {L(id), L(0), L(1)});
        case 5014: return invoke(host, "DR ADD TO BACKGROUND", {L(id), L(0)});
        case 6014: return invoke(host, "DR RELEASE BACKGROUND", {L(id)});
        default: break;
    }
    (void)needsScope;
    lock.lock();
    Document& d = a.document;
    switch (code) {
        case 2001: d.undo(); currentEdit(a); return Err::ok;
        case kRedo: d.redo(); currentEdit(a); return Err::ok;
        case 2006:
            if (editing) return a.edit->first == a.edit->last ? Err::ok : replaceEdit(a, u"");
            return d.transact("Clear", [&](Document& t) { removeObjects(t, take(t.resolve(0))); return Err::ok; });
        case 2007: return duplicate(a);
        case 2009: {
            if (editing) { auto o = d.find(a.edit->object); a.edit->first = 0; a.edit->last = std::int32_t(std::get<Text>(o->shape).content.size()); a.typing.reset(); return Err::ok; }
            Ids ids;
            for (const auto& o : d.state().objects) if (!o->background && visible(d, *o)) ids.push_back(o->id);
            d.select(ids);
            return Err::ok;
        }
        case 4010: return smoothPolygons(a, true);
        case 4011: return smoothPolygons(a, false);
        case 4012: a.mode = a.mode == Area::Mode::reshape ? Area::Mode::select : Area::Mode::reshape; a.tool = 1; a.edit.reset(); return Err::ok;
        case 4013: a.mode = a.mode == Area::Mode::rotate ? Area::Mode::select : Area::Mode::rotate; a.tool = 1; a.edit.reset(); return Err::ok;
        case 7016: d.setLive(d.state().live, !d.state().showData); ++a.redraws; return Err::ok;
        case 4021: return showAll(a);
        case 5001: case 5002: case 5003: case 5004: { Ids ids = take(d.resolve(0)); return d.transact(menuName(code), [&](Document& t) { restack(t, ids, code - 5000); return Err::ok; }); }
        case 5007: return alignToGrid(a);
        case 5009: return flip(a, true);
        case 5010: return flip(a, false);
        case 6001: zoomTo(a, 100, visibleRect(a).center(), true); return Err::ok;
        case 6002: {
            const Settings& s = d.state().settings;
            if (a.viewWidth > 0) zoomTo(a, std::min(a.viewWidth / (s.width + 36), a.viewHeight / (s.height + 36)) * 100, {s.width / 2, s.height / 2}, true);
            return Err::ok;
        }
        case 6003: zoomTo(a, a.zoom / 2, visibleRect(a).center(), true); return Err::ok;
        case 6004: zoomTo(a, a.zoom * 2, visibleRect(a).center(), true); return Err::ok;
        case 6008: { Settings s = d.state().settings; s.ruler.snap = !s.ruler.snap; return d.transact("Snap to Grid", [&](Document& t) { t.setSettings(s); return Err::ok; }); }
        case 7004: return unreference(a);
        case 7006: {
            Settings s = d.state().settings;
            s.showValues = !s.showValues;
            Err e = d.transact("Show Values", [&](Document& t) {
                t.setSettings(s);
                for (const auto& o : Snapshot(t.state()).objects) for (ObjectId k : leaves(t, {o->id})) {
                    Object n = object(t, k);
                    auto* x = std::get_if<Text>(&n.shape);
                    if (!x || x->references.empty()) continue;
                    layout(n, s.showValues);
                    put(t, std::move(n));
                }
                return Err::ok;
            });
            lock.unlock();
            if (e == Err::ok) refreshReferences(host, area);
            return e;
        }
        default: return Err::badCommand;
    }
}

}  // namespace

Err runMenu(Host& host, const std::shared_ptr<Area>& area, std::int32_t code) {
    try { return run(host, area, code); }
    catch (const Fail& f) { return f.code; }
    catch (const std::bad_alloc&) { return Err::memory; }
}

}  // namespace dr
