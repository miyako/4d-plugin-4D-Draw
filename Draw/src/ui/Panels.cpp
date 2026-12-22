// The editor's dialogs, drawn as panels inside the area. OK is one undo step; Cancel changes nothing.
#include "EditorImpl.h"
#include "../core/Format.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace dr::ui {

using namespace detail;

namespace {

int grow(ImGuiInputTextCallbackData* d) {
    if (d->EventFlag == ImGuiInputTextFlags_CallbackResize) { auto* s = static_cast<std::string*>(d->UserData); s->resize(std::size_t(d->BufTextLen)); d->Buf = s->data(); }
    return 0;
}
bool input(const char* id, std::string& s, const char* hint = "") {
    return ImGui::InputTextWithHint(id, hint, s.data(), s.capacity() + 1, ImGuiInputTextFlags_CallbackResize, grow, &s);
}
// 3.5, 3,5 and 3 1/2.
std::optional<double> parse(std::string s) {
    std::replace(s.begin(), s.end(), ',', '.');
    const char* p = s.c_str();
    char* e = nullptr;
    double v = std::strtod(p, &e);
    if (e == p) return {};
    while (*e == ' ') ++e;
    if (*e == '/') { char* f = nullptr; double n = std::strtod(e + 1, &f); if (f == e + 1 || n == 0) return {}; v /= n; e = f; }
    else if (*e >= '0' && *e <= '9') { char* f = nullptr; double n = std::strtod(e, &f); if (*f != '/') return {}; char* g = nullptr; double m = std::strtod(f + 1, &g); if (g == f + 1 || m == 0) return {}; v += std::copysign(n / m, *p == '-' ? -1 : 1); e = g; }
    while (*e == ' ' || *e == '%') ++e;
    return *e || !std::isfinite(v) ? std::nullopt : std::optional(v);
}
std::string plain(double v) {
    char b[64];
    std::snprintf(b, sizeof b, "%.4f", v);
    std::string s = b;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}
constexpr int kFrame = 100, kExpand = 101, kStyleMask = 121;     // keys next to the attribute codes
bool onObject(int c) { return c == 2 || c == 3 || (c >= 5 && c <= 11) || c == 27 || c == 28; }
bool isMeasure(int c) { return (c >= 5 && c <= 10) || c == 24; }
bool isColor(int c) { return c == 13 || c == 15; }
bool isChoice(int c) { return c == 12 || c == 14 || c == 17 || c == 18 || c == 19 || c == 22 || c == 27 || c == 28 || c >= kFrame; }
int packed(const std::array<float, 3>& c) { int v = 0; for (float f : c) v = v << 8 | std::clamp(int(std::lround(f * 255)), 0, 255); return v; }
std::array<float, 3> unpacked(int c) { return {float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255}; }
double labelWidth(const EditorImpl& e) { return std::min(150.0, e.width * 0.36); }

}  // namespace

// ---- rows -----------------------------------------------------------------------------------------------------

static void label(EditorImpl& e, const char* text) {
    ImGui::AlignTextToFramePadding();
    float w = float(labelWidth(e) * e.scale);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + w + float(8 * e.scale));
    ImGui::SetNextItemWidth(float(std::min(190.0, e.width * 0.42) * e.scale));
}
bool EditorImpl::textRow(int key, const char* name) {
    label(*this, t(name).c_str());
    bool mixed = fields.choice.count(key) && fields.choice[key] == -1;
    std::string hint = mixed ? t("panel.mixed") : "";
    bool c = input(("##t" + std::to_string(key)).c_str(), fields.text[key], hint.c_str());
    if (c) fields.touched[key] = true;
    return c;
}
bool EditorImpl::measureRow(int key, const char* name) { return textRow(key, name); }
bool EditorImpl::comboRow(int key, const char* name, const std::vector<std::string>& items, int first) {
    label(*this, t(name).c_str());
    int& v = fields.choice[key];
    std::string now = v - first >= 0 && v - first < int(items.size()) ? items[std::size_t(v - first)] : v == -1 ? t("panel.mixed") : "";
    bool changed = false;
    if (ImGui::BeginCombo(("##c" + std::to_string(key)).c_str(), now.c_str())) {
        ImGuiListClipper clip;
        clip.Begin(int(items.size()));
        if (v >= first) clip.IncludeItemByIndex(v - first);
        while (clip.Step()) for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
            bool on = i + first == v;
            if (ImGui::Selectable((items[std::size_t(i)] + "##" + std::to_string(i)).c_str(), on)) { v = i + first; changed = fields.touched[key] = true; }
            if (on && ImGui::IsWindowAppearing()) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    return changed;
}
bool EditorImpl::checkRow(int key, const char* name) {
    int& v = fields.choice[key];
    bool on = v == 1, mixed = v == -1;
    ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, mixed);
    bool c = ImGui::Checkbox((t(name) + "##k" + std::to_string(key)).c_str(), &on);
    ImGui::PopItemFlag();
    if (c) { v = mixed ? 1 : on; fields.touched[key] = true; }
    return c;
}
bool EditorImpl::fieldRow(int tableKey, int fieldKey) {
    if (!catalog.loaded) { ImGui::TextUnformatted("..."); return false; }
    std::vector<std::string> tables, names;
    for (const auto& k : catalog.tables) tables.push_back(k.name);
    bool c = comboRow(tableKey, "panel.table", tables);
    if (c) fields.choice[fieldKey] = 0;
    int n = fields.choice[tableKey];
    if (n >= 0 && n < int(catalog.tables.size())) for (const auto& f : catalog.tables[std::size_t(n)].fields) names.push_back(f.second.field);
    return comboRow(fieldKey, "panel.field", names) || c;
}
void EditorImpl::attributeRow(int c) {
    std::string name = "attribute." + std::to_string(c);
    auto words = [&](const char* prefix, int from, int to) { std::vector<std::string> v; for (int i = from; i <= to; ++i) v.push_back(t((prefix + std::to_string(i)).c_str())); return v; };
    switch (c) {
        case 12: case 14: { std::vector<std::string> v = words("pattern.", 1, 3); for (int i = 4; i <= 36; ++i) v.push_back(std::to_string(i)); comboRow(c, name.c_str(), v, 1); break; }
        case 13: case 15: {
            label(*this, t(name.c_str()).c_str());
            auto& k = fields.color[c];
            if (ImGui::ColorEdit3(("##e" + std::to_string(c)).c_str(), k.data(), ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_PickerHueBar)) { fields.touched[c] = true; fields.choice[c] = 0; }
            if (fields.choice[c] == -1) { ImGui::SameLine(); ImGui::TextUnformatted(t("panel.mixed").c_str()); }
            break;
        }
        case 17: comboRow(c, name.c_str(), words("endmark.", 1, 2), 1); break;
        case 18: comboRow(c, name.c_str(), words("endmark.at.", 0, 3)); break;
        case 19: comboRow(c, name.c_str(), services().families()); break;
        case 21: {
            for (int b = 0; b < 5; ++b) {
                bool on = fields.choice[21] >> b & 1;
                if (b) ImGui::SameLine();
                if (b == 3) ImGui::NewLine();
                if (ImGui::Checkbox((menuText(10002 + b, language(), *area) + "##s" + std::to_string(b)).c_str(), &on)) { fields.choice[21] = (fields.choice[21] & ~(1 << b)) | int(on) << b; fields.choice[kStyleMask] |= 1 << b; fields.touched[21] = true; }
            }
            break;
        }
        case 22: comboRow(c, name.c_str(), {menuText(11001, language(), *area), menuText(11002, language(), *area), menuText(11003, language(), *area)}); break;
        case 27: case 28: case kFrame: case kExpand: checkRow(c, name.c_str()); break;
        default: textRow(c, name.c_str()); break;
    }
    if (ruled(c)) { ImGui::SameLine(); ImGui::TextDisabled("%s", t("panel.ruled").c_str()); }
}

// ---- attributes: the same rows serve Attributes, Specifications, Round Corners and Line Width --------------------

void EditorImpl::loadAttributes(std::vector<int> codes) {
    const Document& d = area->document;
    const Settings& s = d.state().settings;
    Units u = units(s, true);
    auto set = [&](int c, const std::optional<Value>& v, bool mixed) {
        if (!v) return;
        fields.shown.push_back(c);
        if (c == 3 || c == 23) { fields.text[c] = mixed ? "" : textOf(*v); fields.choice[c] = mixed ? -1 : 0; return; }
        double n = number(*v);
        if (isColor(c)) { fields.color[c] = unpacked(int(n)); fields.choice[c] = mixed ? -1 : 0; }
        else if (c == 19) { auto f = services().families(); std::string name = fontName(int(n)); auto i = std::find_if(f.begin(), f.end(), [&](const std::string& k) { return sameName(k, name); }); fields.choice[c] = mixed || i == f.end() ? -1 : int(i - f.begin()); }
        else if (c == 21) fields.choice[c] = int(n);
        else if (isChoice(c)) fields.choice[c] = mixed ? -1 : int(n);
        else { fields.text[c] = mixed ? "" : plain(n); fields.choice[c] = mixed ? -1 : 0; }
    };
    bool editing = area->edit.has_value(), any = editing || !d.selection().empty();
    if (!any) {
        const Defaults& k = s.defaults;
        for (int c : codes) switch (c) {
            case 12: set(c, Value{k.fill.pattern}, false); break;
            case 13: set(c, Value{codes[0] == 19 ? k.textStyle.color : k.fill.color}, false); break;
            case 14: set(c, Value{k.line.pattern}, false); break;
            case 15: set(c, Value{k.line.color}, false); break;
            case 16: set(c, Value{k.line.width}, false); break;
            case 19: set(c, Value{fontNumberOf(k.textStyle.font)}, false); break;
            case 20: set(c, Value{k.textStyle.size}, false); break;
            case 21: set(c, Value{k.textStyle.style}, false); break;
            case 22: set(c, Value{std::int32_t(k.justify)}, false); break;
            case 24: set(c, Value{k.cornerRadius / u.unit * u.scale}, false); break;
            case kFrame: set(c, Value{std::int32_t(k.fixedFrame)}, false); break;
            case kExpand: set(c, Value{std::int32_t(k.expandUp)}, false); break;
            default: break;
        }
        return;
    }
    Ids objects = editing ? Ids{area->edit->object} : d.selection(), all = editing ? objects : leaves(d, objects);
    for (int c : codes) {
        std::optional<Value> v;
        bool mixed = false;
        for (ObjectId id : onObject(c) ? objects : all) {
            auto o = d.find(id);
            std::optional<Value> w;
            auto* text = std::get_if<Text>(&o->shape);
            if (editing && text && (c == 13 || (c >= 19 && c <= 21))) {
                std::int32_t a = area->edit->first, b = area->edit->last;
                TextStyle k = a == b ? (area->typing ? *area->typing : styleAt(*text, std::max(0, a - 1))) : styleAt(*text, a);
                w = c == 13 ? Value{k.color} : c == 19 ? Value{fontNumberOf(k.font)} : c == 20 ? Value{k.size} : Value{k.style};
            } else if (c == kFrame) { if (text) w = Value{std::int32_t(text->fixedFrame)}; }
            else if (c == kExpand) { if (text) w = Value{std::int32_t(text->expandUp)}; }
            else if (c == 13 && codes[0] == 19) { if (text) w = Value{styleAt(*text, 0).color}; }
            else if (c == 11 && o->type == ObjectType::group) continue;
            else w = attribute(d, *o, c, u);
            if (!w) continue;
            if (number(*w) == kUndefined && c != 3) { mixed = true; w = c == 19 || c == 20 || c == 21 || isColor(c) ? Value{0} : *w; }     // mixed inside one text
            if (v && !same(*v, *w)) mixed = true;
            if (!v) v = w;
        }
        set(c, v, mixed);
    }
}
Err EditorImpl::applyAttributes() {
    Document& d = area->document;
    Units u = units(d.state().settings, true);
    std::vector<std::pair<int, Value>> values;
    auto families = services().families();
    for (int c : fields.shown) {
        if (!fields.touched[c]) continue;
        if (c == 3) values.push_back({c, Value{fields.text[c]}});
        else if (isColor(c)) values.push_back({c, Value{packed(fields.color[c])}});
        else if (c == 19) { if (fields.choice[c] >= 0) values.push_back({c, Value{fontNumberOf(families[std::size_t(fields.choice[c])])}}); }
        else if (c == 21) values.push_back({c, Value{fields.choice[c]}});
        else if (isChoice(c)) { if (fields.choice[c] >= 0) values.push_back({c, Value{fields.choice[c]}}); }
        else {
            if (fields.text[c].empty()) continue;                  // left as it was
            auto v = parse(fields.text[c]);
            if (!v) return isMeasure(c) ? Err::badCoordinates : Err::outOfRange;
            values.push_back({c, Value{*v}});
        }
    }
    if (values.empty()) return Err::ok;
    // The position first, then the size: both are given for the final object.
    std::stable_sort(values.begin(), values.end(), [](const auto& a, const auto& b) { auto rank = [](int c) { return c == 11 ? 0 : c == 5 || c == 6 ? 1 : c >= 7 && c <= 10 ? 2 : 3; }; return rank(a.first) < rank(b.first); });
    std::int32_t mask = fields.choice[kStyleMask];
    auto restyle = [&](int c, const Value& v, TextStyle& k) {
        if (c == 13) k.color = std::int32_t(number(v));
        else if (c == 19) k.font = fontName(std::int32_t(number(v)));
        else if (c == 20) k.size = number(v);
        else k.style = (k.style & ~mask) | (std::int32_t(number(v)) & mask);
    };
    auto styled = [](int c) { return c == 13 || (c >= 19 && c <= 21); };
    for (const auto& [c, v] : values) if (c == 20 && !(number(v) >= 1 && number(v) <= 1000)) return Err::outOfRange;
    bool editing = area->edit.has_value();
    if (!editing && d.selection().empty()) {
        Settings s = d.state().settings;
        bool forText = panel == 3005;
        for (const auto& [c, v] : values) {
            if (c == kFrame) s.defaults.fixedFrame = number(v) != 0;
            else if (c == kExpand) s.defaults.expandUp = number(v) != 0;
            else if (c == 21 || (c == 13 && forText)) restyle(c, v, s.defaults.textStyle);
            else if (Err e = setDefault(s, c, v, u); e != Err::ok) return e;
        }
        return d.transact("Defaults", [&](Document& t) { t.setSettings(s); return Err::ok; });
    }
    Ids objects = editing ? Ids{area->edit->object} : d.selection();
    d.breakTyping();
    try {
        return d.transact(editing ? "Text" : "Attributes", [&](Document& t) {
            bool any = false;
            for (const auto& [c, v] : values) {
                if (editing && styled(c)) { auto e = area->edit; changeText(t, {}, &*e, &area->typing, c, [&](TextStyle& k) { restyle(c, v, k); }); any = true; continue; }
                int lock = c >= kFrame ? 22 : lockOf(c);
                for (ObjectId id : onObject(c) || editing ? objects : leaves(t, objects)) {
                    if (lock >= 0 && locked(t, id, lock)) continue;
                    Object o = object(t, id);
                    auto* text = std::get_if<Text>(&o.shape);
                    if (c >= kFrame) { if (!text) continue; (c == kFrame ? text->fixedFrame : text->expandUp) = number(v) != 0; layout(o, t.state().settings.showValues); }
                    else if (text && (c == 21 || c == 13)) { changeStyle(*text, 0, std::int32_t(text->content.size()), [&](TextStyle& k) { restyle(c, v, k); }); layout(o, t.state().settings.showValues); }
                    else {
                        if (panel == 3005 && !text) continue;
                        if (c == 11 && o.type == ObjectType::group) continue;
                        Err e = setAttribute(t, o, c, v, u);
                        if (e == Err::noAttribute) continue;
                        if (e != Err::ok) return e;
                    }
                    put(t, std::move(o));
                    any = true;
                }
            }
            return any ? Err::ok : Err::allLocked;
        });
    } catch (const Fail& f) { return f.code; }
}

// ---- open and apply --------------------------------------------------------------------------------------------------

void EditorImpl::loadCatalog() {
    if (catalog.loaded) return;
    calls.push_back([this](Host& h) {
        Catalog c;
        int n = h.tableCount();
        for (int i = 1; i <= n; ++i) {
            if (!h.tableExists(i)) continue;
            Catalog::Table table;
            table.number = i;
            int m = h.fieldCount(i);
            for (int k = 1; k <= m; ++k) if (auto f = h.fieldInfo(i, k)) { table.name = f.value.table; table.fields.push_back({k, f.value}); }
            if (!table.fields.empty()) c.tables.push_back(std::move(table));
        }
        c.loaded = true;
        std::lock_guard g(area->mutex);
        catalog = std::move(c);
        // The binds of the panel hold numbers; show them as positions in the lists.
        for (auto& b : fields.binds) if (b[1] < 0) {
            int tn = -b[1], fn = b[2];
            b[1] = b[2] = 0;
            for (std::size_t i = 0; i < catalog.tables.size(); ++i) if (catalog.tables[i].number == tn) { b[1] = int(i); for (std::size_t k = 0; k < catalog.tables[i].fields.size(); ++k) if (catalog.tables[i].fields[k].first == fn) b[2] = int(k); }
        }
        frames = std::max(frames, 3);
        return Err::ok;
    });
}
void EditorImpl::openPanel(std::int32_t code) {
    if (code != 1001 && !menuState(*area, code).enabled) return;
    cancelDrag();
    marked.clear();
    points.clear();
    panel = code;
    panelNew = true;
    panelObjects = area->document.selection();
    fields = {};
    frames = std::max(frames, 3);
    const Document& d = area->document;
    const Settings& s = d.state().settings;
    double unit = s.ruler.pointsPerBase();
    auto& f = fields;
    switch (code) {
        case 3005: loadAttributes({19, 20, 21, 13, 22, kFrame, kExpand}); break;
        case 4015: loadAttributes({24}); break;
        case 16006: loadAttributes({16}); break;
        case 4018: loadAttributes({3, 2, 7, 9, 5, 6, 11, 12, 13, 14, 15, 16, 17, 18, 24, 19, 20, 22, 27, 28}); break;
        case 4017:
            for (int b = 0; b < 32; ++b) if (lockMask() >> b & 1) {
                int on = 0, n = 0;
                for (ObjectId id : d.selection()) { ++n; on += int(d.find(id)->locks >> b & 1); }
                f.choice[b] = on == 0 ? 0 : on == n ? 1 : -1;
            }
            break;
        case 4023: case 4024: case 4025: loadPanel(); break;
        case 1015:
            pdf = std::exchange(area->pdf, nullptr);
            pdfShown = 0;
            f.text[1] = "1";
            f.choice[2] = d.state().objects.empty();
            if (!pdf) panel = 0;
            break;
        case 5006: f.choice[1] = f.choice[2] = 0; break;
        case 6010: f.text[1] = plain(s.width / unit); f.text[2] = plain(s.height / unit); break;
        case 6011:
            f.choice[1] = s.ruler.baseUnit == 1 ? 0 : s.ruler.baseUnit == 6 ? 1 : 2;
            f.choice[2] = s.ruler.scaleUnit;
            f.text[3] = plain(s.ruler.baseValue);
            f.text[4] = plain(s.ruler.scaleValue);
            f.text[5] = std::to_string(s.ruler.divisions);
            f.text[6] = plain(s.ruler.grid);
            f.text[7] = plain(s.origin.x / unit);
            f.text[8] = plain(s.origin.y / unit);
            f.choice[9] = s.ruler.fractions;
            f.choice[10] = s.ruler.linesThroughObjects;
            f.choice[11] = s.ruler.snap;
            break;
        case 6012:
            f.choice[1] = s.preferences.leftToRight ? 0 : 1;
            f.choice[2] = s.preferences.saveMethod;
            f.choice[3] = globalPreferences().selection == 2 ? 1 : 0;
            f.choice[4] = s.preferences.openAsObjects;
            f.choice[5] = s.preferences.lockAlerts;
            f.choice[6] = s.preferences.autoScroll;
            f.choice[7] = s.preferences.variableFrame;
            f.choice[8] = s.preferences.confirm;
            f.choice[9] = s.drawFromCenter;
            break;
        case 7001: case 1012: f.choice[1] = f.choice[2] = 0; f.choice[4] = 1; loadCatalog(); break;
        case 7002: case 7003: {
            Ids ids = area->edit ? Ids{area->edit->object} : leaves(d, d.selection());
            for (ObjectId id : ids) if (auto* k = std::get_if<Text>(&d.find(id)->shape)) {
                if (code == 7002) { for (const Reference& r : k->references) if (!area->edit || area->edit->first == area->edit->last || (r.at >= area->edit->first && r.at < area->edit->last)) { f.text[3] = r.format; break; } }
                else f.text[1] = toUtf8(std::u16string_view(k->content).substr(std::size_t(area->edit->first), std::size_t(area->edit->last - area->edit->first)));
            }
            break;
        }
        case 7014: for (const auto& [attribute, field] : activeBind(*area)) f.binds.push_back({attribute, -field.first, field.second}); catalog.loaded = false; loadCatalog(); break;
        default: break;
    }
}
bool EditorImpl::applyPanel() {
    Document& d = area->document;
    auto& f = fields;
    auto finish = [&](Err e) { if (e == Err::ok) return true; say(e); return false; };
    auto value = [&](int key, double least, double most) -> std::optional<double> { auto v = parse(f.text[key]); if (!v || !(*v >= least && *v <= most)) { say(Err::outOfRange); return {}; } return v; };
    std::int32_t id = area->id;
    auto A = area;
    auto L = [](std::int32_t v) { return Value{v}; };
    auto T = [](std::string v) { return Value{std::move(v)}; };
    // The place of the text selection, as the commands count it.
    std::int32_t object = 0, first = 0, last = 0;
    if (area->edit) { object = area->edit->object; const Text* k = editedText(); if (k) { Displayed s = shown(d, *k); first = s.fromContent(area->edit->first); last = s.fromContent(area->edit->last); } }
    switch (panel) {
        case 1001: calls.push_back([A](Host& h) { return runMenu(h, A, 1001); }); return true;
        case 3005: case 4015: case 4018: case 16006: return finish(applyAttributes());
        case 4023: return finish(applyConnector());
        case 4024: return applyData();
        case 1015: return applyPdf();
        case 4025:
            for (int k : {13, 14}) if (f.touched[k] && !f.text[k].empty() && !value(k, 0, 100)) return false;
            return finish(commit("Style", -1));
        case 4017: {
            std::uint32_t on = 0, off = 0;
            for (const auto& [b, t] : f.touched) if (t) (f.choice[b] ? on : off) |= 1u << b;
            if (!(on | off)) return true;
            return finish(d.transact("Lock", [&](Document& t) { for (ObjectId k : t.selection()) { Object o = detail::object(t, k); o.locks = (o.locks | on) & ~off; put(t, std::move(o)); } return Err::ok; }));
        }
        case 5006: {
            if (!f.choice[1] && !f.choice[2]) return true;
            Ids ids = d.selection();
            int h = f.choice[1], v = f.choice[2];
            return finish(d.transact("Align", [&](Document& t) { try { align(t, ids, h, v); } catch (const Fail& e) { return e.code; } return Err::ok; }));
        }
        case 6010: {
            double unit = d.state().settings.ruler.pointsPerBase();
            auto w = parse(f.text[1]), h = parse(f.text[2]);
            if (!w || !h || !(*w > 0) || !(*h > 0) || *w * unit > kMaxDocument || *h * unit > kMaxDocument) { say(Err::badDocumentSize); return false; }
            Settings s = d.state().settings;
            s.width = *w * unit;
            s.height = *h * unit;
            bool r = finish(d.transact("Drawing Size", [&](Document& t) { t.setSettings(s); return Err::ok; }));
            scrollTo(*area, area->scroll);
            return r;
        }
        case 6011: {
            auto bv = value(3, 1e-6, 1e9), sv = value(4, 1e-6, 1e9), n = value(5, 1, 64), g = value(6, 1e-6, 1e9), x = value(7, -1e6, 1e6), y = value(8, -1e6, 1e6);
            if (!bv || !sv || !n || !g || !x || !y) return false;
            Settings s = d.state().settings;
            s.ruler.baseUnit = f.choice[1] == 0 ? 1 : f.choice[1] == 1 ? 6 : 11;
            s.ruler.scaleUnit = f.choice[2];
            s.ruler.baseValue = *bv;
            s.ruler.scaleValue = *sv;
            s.ruler.divisions = int(*n);
            s.ruler.grid = *g;
            s.ruler.fractions = f.choice[9];
            s.ruler.linesThroughObjects = f.choice[10];
            s.ruler.snap = f.choice[11];
            double unit = s.ruler.pointsPerBase();
            s.origin = {*x * unit, *y * unit};
            return finish(d.transact("Rulers", [&](Document& t) { t.setSettings(s); return Err::ok; }));
        }
        case 6012: {
            Settings s = d.state().settings;
            s.preferences.leftToRight = f.choice[1] == 0;
            s.preferences.saveMethod = f.choice[2];
            s.preferences.openAsObjects = f.choice[4];
            s.preferences.lockAlerts = f.choice[5];
            s.preferences.autoScroll = f.choice[6];
            s.preferences.variableFrame = f.choice[7];
            s.preferences.confirm = f.choice[8];
            s.drawFromCenter = f.choice[9];
            { std::lock_guard g(globalMutex()); preferences().selection = f.choice[3] ? 2 : 1; }
            return finish(d.transact("Preferences", [&](Document& t) { t.setSettings(s); return Err::ok; }));
        }
        case 7001: {
            std::size_t t = std::size_t(f.choice[1]), k = std::size_t(f.choice[2]);
            if (!catalog.loaded || t >= catalog.tables.size() || k >= catalog.tables[t].fields.size()) return false;
            std::int32_t table = catalog.tables[t].number, field = catalog.tables[t].fields[k].first;
            std::string format = f.text[3];
            if (object) calls.push_back([=](Host& h) { return invoke(h, "DR INSERT FIELD", {L(id), L(object), L(first), L(last), L(table), L(field), T(format)}); });
            else calls.push_back([=](Host& h) { return invoke(h, "DR Place field", {L(id), L(table), L(field), T(format), L(1)}); });
            return true;
        }
        case 7002: { std::string format = f.text[3]; std::int32_t scope = !object ? 0 : first == last ? object : -3; calls.push_back([=](Host& h) { return invoke(h, "DR SET FORMAT", {L(id), L(scope), T(format)}); }); return true; }
        case 7003: { if (!object || f.text[1].empty()) return false; std::string e = f.text[1], format = f.text[3]; calls.push_back([=](Host& h) { return invoke(h, "DR INSERT EXPRESSION", {L(id), L(object), L(first), L(last), T(e), T(format)}); }); return true; }
        case 1012: {
            std::size_t t = std::size_t(f.choice[1]);
            if (!catalog.loaded || t >= catalog.tables.size()) return false;
            std::int32_t table = catalog.tables[t].number;
            bool dialog = f.choice[4];
            calls.push_back([=](Host& h) { return printMerge(h, A, table, true, dialog); });
            return true;
        }
        case 7014: {
            if (!catalog.loaded) return false;
            std::vector<std::array<std::int32_t, 3>> list;
            for (const auto& b : f.binds) {
                if (std::size_t(b[1]) >= catalog.tables.size() || std::size_t(b[2]) >= catalog.tables[std::size_t(b[1])].fields.size()) return false;
                const auto& t = catalog.tables[std::size_t(b[1])];
                list.push_back({b[0], t.number, t.fields[std::size_t(b[2])].first});
            }
            for (std::size_t i = 0; i < list.size(); ++i) for (std::size_t k = 0; k < i; ++k) if (list[i][0] == list[k][0] || (list[i][1] == list[k][1] && list[i][2] == list[k][2])) { say(Err::bindDuplicate); return false; }
            calls.push_back([=](Host& h) {
                std::int32_t old;
                { std::lock_guard g(A->mutex); old = A->bind; }
                if (old) if (Err e = invoke(h, "DR DEACTIVATE BIND", {L(id)}); e != Err::ok) return e;
                if (list.empty()) return Err::ok;
                Value made;
                if (Err e = invoke(h, "DR New bind", {}, &made); e != Err::ok) return e;
                for (const auto& b : list) if (Err e = invoke(h, "DR ADD TO BIND", {made, L(b[0]), L(b[1]), L(b[2])}); e != Err::ok) return e;
                return invoke(h, "DR ACTIVATE BIND", {L(id), made, L(1)});
            });
            return true;
        }
        default: return true;
    }
}

// ---- drawing -----------------------------------------------------------------------------------------------------------------

std::string EditorImpl::title() const {
    std::string s = panel == 1001 ? t("panel.new") : menuText(panel, language(), *area);
    if (panel == 16006) s = menuText(4007, language(), *area);
    for (const char* dots : {"...", "\xE2\x80\xA6"}) if (s.size() > std::strlen(dots) && s.compare(s.size() - std::strlen(dots), std::string::npos, dots) == 0) s.resize(s.size() - std::strlen(dots));
    return s;
}
void EditorImpl::drawPanel() {
    ImVec2 most{float(std::max(80.0, width - 16) * scale), float(std::max(60.0, height - 16) * scale)};
    double column = labelWidth(*this) + 8 + std::min(190.0, width * 0.42) + (panel == 4018 || panel == 3005 ? 74 : 34);
    bool wide = fields.shown.size() > 12 && 2 * column + 44 < width - 16;
    double w0 = std::min(width - 16, (wide ? 2 * column + 20 : panel == 7014 ? std::max(column, 430.0) : panel == 4024 ? std::max(column, 480.0) : panel == 4025 ? std::max(column, 360.0) : panel == 5006 || panel == 1001 || panel == 4017 ? std::max(column, 300.0) : column) + 24);
    ImGui::SetNextWindowSizeConstraints({float(w0 * scale), 0}, {float(w0 * scale), most.y});
    bool aside = panel == 4025;                                   // the drawing shows the style while it is chosen
    if (panelNew || pdfCentre > 0) ImGui::SetNextWindowPos({float(width * scale) * (aside ? 1.f : 0.5f), float(height * scale / 2)}, ImGuiCond_Always, {aside ? 1.f : 0.5f, 0.5f});
    if (panelNew) ImGui::SetNextWindowFocus();
    if (pdfCentre > 0) --pdfCentre;
    if (!aside) ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, {float(width * scale), float(height * scale)}, IM_COL32(0, 0, 0, 40));
    bool open = true, ok = false, cancel = false;
    ImGui::Begin((title() + "###panel").c_str(), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    // Kept inside the area while its size settles.
    ImVec2 at = ImGui::GetWindowPos(), z = ImGui::GetWindowSize();
    ImVec2 to{std::clamp(at.x, 0.f, std::max(0.f, float(width * scale) - z.x)), std::clamp(at.y, 0.f, std::max(0.f, float(height * scale) - z.y))};
    if (to.x != at.x || to.y != at.y) ImGui::SetWindowPos(to);
    auto& f = fields;
    auto words = [&](std::initializer_list<const char*> keys) { std::vector<std::string> v; for (const char* k : keys) v.push_back(t(k)); return v; };
    auto formats = [&] {
        textRow(3, "panel.format");
        ImGui::SameLine(0, float(4 * scale));
        if (ImGui::BeginCombo("##formats", "", ImGuiComboFlags_NoPreview | ImGuiComboFlags_HeightLarge)) {
            int n = 0;
            const char* const* names = formatNames(n);
            for (const char* k : {"###,##0", "###,##0.00", "0.00%"}) if (ImGui::Selectable(k)) f.text[3] = k;
            for (int i = 0; i < n; ++i) if (ImGui::Selectable(names[i])) f.text[3] = names[i];
            ImGui::EndCombo();
        }
    };
    if (panelNew && panel != 4017 && panel != 6012 && panel != 4025 && panel != 1015) ImGui::SetKeyboardFocusHere();
    switch (panel) {
        case 1001: ImGui::PushTextWrapPos(float(std::min(320.0, width - 50) * scale)); ImGui::TextUnformatted(t("panel.new.text").c_str()); ImGui::PopTextWrapPos(); break;
        case 3005: case 4015: case 4018: case 16006:
            if (!area->edit && area->document.selection().empty()) ImGui::TextDisabled("%s", t("panel.defaults").c_str());
            if (f.shown.size() > 12) {                         // two columns when the area is wide enough
                std::size_t half = wide ? (f.shown.size() + 1) / 2 : f.shown.size();
                ImGui::BeginGroup();
                for (std::size_t i = 0; i < half; ++i) attributeRow(f.shown[i]);
                ImGui::EndGroup();
                if (wide) {
                    ImGui::SameLine(0, float(20 * scale));
                    ImGui::BeginChild("##right", {float(column * scale), 0}, ImGuiChildFlags_AutoResizeY);
                    for (std::size_t i = half; i < f.shown.size(); ++i) attributeRow(f.shown[i]);
                    ImGui::EndChild();
                }
            } else for (int c : f.shown) attributeRow(c);
            break;
        case 4017: {
            if (ImGui::BeginTable("##locks", 2)) {
                for (int b = 0; b < 32; ++b) if (lockMask() >> b & 1) { ImGui::TableNextColumn(); checkRow(b, ("lock." + std::to_string(b)).c_str()); }
                ImGui::EndTable();
            }
            auto all = [&](int v) { for (int b = 0; b < 32; ++b) if (lockMask() >> b & 1) { f.choice[b] = v; f.touched[b] = true; } };
            if (ImGui::Button(t("panel.all").c_str())) all(1);
            ImGui::SameLine();
            if (ImGui::Button(t("panel.none").c_str())) all(0);
            break;
        }
        case 4023: {
            std::vector<std::string> ports = words({"port.0", "port.1", "port.2", "port.3", "port.4", "port.5"});
            if (f.choice[2] == 6 || f.choice[3] == 6) ports.push_back(t("port.6"));
            comboRow(1, "panel.route", words({"route.0", "route.1", "route.2", "route.3"}));
            comboRow(2, "panel.from", ports);
            comboRow(3, "panel.to", ports);
            textRow(4, "panel.gapFrom");
            textRow(5, "panel.gapTo");
            if (f.choice[1] == 2) textRow(6, "panel.bend");
            break;
        }
        case 4024: ruleRows(); break;
        case 1015: pdfRows(); break;
        case 4025: styleRows(); break;
        case 5006:
            comboRow(1, "panel.horizontal", words({"align.none", "align.left", "align.center", "align.right"}));
            comboRow(2, "panel.vertical", words({"align.none", "align.top", "align.middle", "align.bottom"}));
            break;
        case 6010: {
            const Settings& s = area->document.state().settings;
            std::string unit = t(("unit." + std::to_string(s.ruler.baseUnit)).c_str());
            measureRow(1, "attribute.5");
            ImGui::SameLine(); ImGui::TextUnformatted(unit.c_str());
            measureRow(2, "attribute.6");
            ImGui::SameLine(); ImGui::TextUnformatted(unit.c_str());
            double w = s.page.paperWidth - s.page.left - s.page.right, h = s.page.paperHeight - s.page.top - s.page.bottom;
            auto a = parse(f.text[1]), b = parse(f.text[2]);
            if (w > 1 && h > 1 && a && b && *a > 0 && *b > 0) ImGui::Text("%s: %d", t("panel.pages").c_str(), int(std::ceil(*a * s.ruler.pointsPerBase() / w - 1e-6)) * int(std::ceil(*b * s.ruler.pointsPerBase() / h - 1e-6)));
            break;
        }
        case 6011: {
            comboRow(1, "ruler.base", words({"unit.1", "unit.6", "unit.11"}));
            std::vector<std::string> u;
            for (int i = 1; i <= 11; ++i) u.push_back(t(("unit." + std::to_string(i)).c_str()));
            comboRow(2, "ruler.scale", u, 1);
            textRow(3, "ruler.baseValue");
            textRow(4, "ruler.scaleValue");
            textRow(5, "ruler.divisions");
            textRow(6, "ruler.grid");
            textRow(7, "ruler.originX");
            textRow(8, "ruler.originY");
            checkRow(9, "ruler.fractions");
            checkRow(10, "ruler.lines");
            checkRow(11, "ruler.snap");
            break;
        }
        case 6012:
            comboRow(1, "preference.order", words({"preference.order.0", "preference.order.1"}));
            comboRow(2, "preference.save", words({"preference.save.0", "preference.save.1", "preference.save.2"}));
            comboRow(3, "preference.select", words({"preference.select.0", "preference.select.1"}));
            checkRow(4, "preference.objects");
            checkRow(5, "preference.alerts");
            checkRow(6, "preference.scroll");
            checkRow(7, "preference.variable");
            checkRow(8, "preference.confirm");
            checkRow(9, "preference.center");
            break;
        case 7001: fieldRow(1, 2); formats(); break;
        case 7002: formats(); break;
        case 7003: textRow(1, "panel.expression"); formats(); break;
        case 1012: {
            std::vector<std::string> v;
            for (const auto& k : catalog.tables) v.push_back(k.name);
            comboRow(1, "panel.table", v);
            checkRow(4, "panel.dialog");
            break;
        }
        case 7014: {
            if (!catalog.loaded) { ImGui::TextUnformatted("..."); break; }
            std::vector<int> codes;
            for (int c = 1; c < attributeCount(); ++c) codes.push_back(c);
            int gone = -1;
            for (std::size_t i = 0; i < f.binds.size(); ++i) {
                auto& b = f.binds[i];
                ImGui::PushID(int(i));
                ImGui::SetNextItemWidth(float(std::min(130.0, width * 0.26) * scale));
                if (ImGui::BeginCombo("##a", t(("attribute." + std::to_string(b[0])).c_str()).c_str())) { for (int c : codes) if (ImGui::Selectable((t(("attribute." + std::to_string(c)).c_str()) + "##" + std::to_string(c)).c_str(), c == b[0])) b[0] = c; ImGui::EndCombo(); }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(float(std::min(230.0, width * 0.4) * scale));
                const auto& tables = catalog.tables;
                std::string now;
                if (std::size_t(b[1]) < tables.size() && std::size_t(b[2]) < tables[std::size_t(b[1])].fields.size()) now = "[" + tables[std::size_t(b[1])].name + "]" + tables[std::size_t(b[1])].fields[std::size_t(b[2])].second.field;
                if (ImGui::BeginCombo("##f", now.c_str())) {
                    for (std::size_t x = 0; x < tables.size(); ++x) for (std::size_t y = 0; y < tables[x].fields.size(); ++y) {
                        ImGui::PushID(int(x * 1000 + y));
                        if (ImGui::Selectable(("[" + tables[x].name + "]" + tables[x].fields[y].second.field).c_str(), int(x) == b[1] && int(y) == b[2])) { b[1] = int(x); b[2] = int(y); }
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                if (ImGui::Button("-", {ImGui::GetFrameHeight(), 0})) gone = int(i);
                ImGui::PopID();
            }
            if (gone >= 0) f.binds.erase(f.binds.begin() + gone);
            if (f.binds.empty()) ImGui::TextUnformatted(t("panel.nobinds").c_str());
            if (!catalog.tables.empty() && ImGui::Button("+", {ImGui::GetFrameHeight(), 0})) f.binds.push_back({3, 0, 0});
            break;
        }
        default: break;
    }
    ImGui::Separator();
    float w = float(84 * scale), right = ImGui::GetWindowWidth() - 2 * w - ImGui::GetStyle().ItemSpacing.x - ImGui::GetStyle().WindowPadding.x;
    if (right > 0) ImGui::SetCursorPosX(right);
    if (ImGui::Button((t("panel.cancel") + "##cancel").c_str(), {w, 0})) cancel = true;
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
    if (ImGui::Button((t("panel.ok") + "##ok").c_str(), {w, 0})) ok = true;
    ImGui::PopStyleColor();
    bool nested = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    if (!nested && !panelNew) {
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsItemActive()) ok = !cancel;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) cancel = true;
    }
    ImGui::End();
    panelNew = false;
    if (cancel || !open) panel = 0;
    else if (ok && applyPanel()) panel = 0;
    if (!panel) { closePdf(); preview.clear(); fields = {}; frames = std::max(frames, 2); ImGui::SetWindowFocus(nullptr); }
}

}  // namespace dr::ui
