// The panels Connector, Data and Styles.
#include "EditorImpl.h"
#include "../core/Geometry.h"
#include "../core/Live.h"
#include "../core/Route.h"
#include "../core/Styles.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace dr::ui {

using namespace detail;

namespace {

constexpr int kSets = 13;
int grow(ImGuiInputTextCallbackData* d) {
    if (d->EventFlag == ImGuiInputTextFlags_CallbackResize) { auto* s = static_cast<std::string*>(d->UserData); s->resize(std::size_t(d->BufTextLen)); d->Buf = s->data(); }
    return 0;
}
bool input(const char* id, std::string& s, const char* hint = "") { return ImGui::InputTextWithHint(id, hint, s.data(), s.capacity() + 1, ImGuiInputTextFlags_CallbackResize, grow, &s); }

// 5 is a number, true a boolean, and everything else a text; "5" in quotes is a text too.
json::Value typed(const std::string& s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') return json::Value(s.substr(1, s.size() - 2));
    if (s == "true" || s == "false") return json::Value(s == "true");
    char* e = nullptr;
    double v = std::strtod(s.c_str(), &e);
    if (!s.empty() && *e == 0 && std::isfinite(v) && s.find_first_of("xXpP") == std::string::npos) return json::Value(v);
    return json::Value(s);
}
std::string shownAs(const json::Value& v) {
    if (v.isNumber()) return json::formatNumber(v.number());
    if (v.isBool()) return v.boolean() ? "true" : "false";
    if (!v.isString()) return "";
    return typed(v.string()).isString() && !(v.string().size() >= 2 && v.string().front() == '"') ? v.string() : "\"" + v.string() + "\"";
}
std::optional<double> amount(std::string s) {
    std::replace(s.begin(), s.end(), ',', '.');
    while (!s.empty() && (s.back() == '%' || s.back() == ' ')) s.pop_back();
    char* e = nullptr;
    double v = std::strtod(s.c_str(), &e);
    return s.empty() || *e || !std::isfinite(v) ? std::nullopt : std::optional(v);
}
std::string brief(double v) { char b[40]; std::snprintf(b, sizeof b, "%g", v); return b; }
bool isColorSet(int s) { using S = Rule::Set; return s == int(S::fillColor) || s == int(S::lineColor) || s == int(S::textColor) || s == int(S::shadowColor); }
ImU32 im(std::int32_t c, double alpha = 1) { return IM_COL32(c >> 16 & 255, c >> 8 & 255, c & 255, int(std::lround(alpha * 255))); }

}  // namespace

// ---- connector ---------------------------------------------------------------------------------------------------

Err EditorImpl::applyConnector() {
    auto& f = fields;
    std::optional<double> gap[2], middle;
    for (int k = 0; k < 2; ++k) if (f.touched[4 + k]) { gap[k] = amount(f.text[4 + k]); if (!gap[k] || *gap[k] < 0 || *gap[k] > 1000) return Err::outOfRange; }
    if (f.touched[6]) { middle = amount(f.text[6]); if (!middle || *middle < 0 || *middle > 100) return Err::outOfRange; }
    if (f.touched[1] && f.choice[1] > 0) connectorRoute = Connector::Route(f.choice[1] - 1);
    Ids ids = area->document.selection();
    return area->document.transact("Connector", [&](Document& d) {
        bool any = false, changed = false;
        for (ObjectId id : ids) {
            Object o = object(d, id);
            auto* s = std::get_if<Segment>(&o.shape);
            if (!s) continue;
            any = true;
            if (locked(d, id, 7)) continue;
            changed = true;
            if (f.touched[1] && f.choice[1] == 0) {
                if (!s->connector) continue;
                s->connector = nullptr;
                setEndpoints(o, s->from, s->to);
                put(d, std::move(o));
                continue;
            }
            if (!s->connector && f.choice[1] <= 0) continue;
            if (!s->connector) { Matrix m = placement(o); s->from = dr::apply(m, s->from); s->to = dr::apply(m, s->to); o.rotation = 0; o.flipH = o.flipV = false; }
            auto c = s->connector ? std::make_shared<Connector>(*s->connector) : std::make_shared<Connector>();
            if (f.choice[1] > 0) c->route = Connector::Route(f.choice[1] - 1);
            for (int k = 0; k < 2; ++k) {
                Attachment& a = k ? c->to : c->from;
                if (!a.object) continue;
                if (f.touched[2 + k] && f.choice[2 + k] >= 0 && f.choice[2 + k] < 6) a.port = Attachment::Port(f.choice[2 + k]);
                if (gap[k]) a.gap = *gap[k];
            }
            if (middle) c->bend = *middle / 100;
            c->stale = true;
            c->points.clear();
            s->connector = std::move(c);
            o.frame = pathBounds(segmentPath(*s), {});
            put(d, std::move(o));
        }
        return changed || !any ? Err::ok : Err::allLocked;
    });
}

// ---- data ----------------------------------------------------------------------------------------------------------

void EditorImpl::loadRules() {
    rules.clear();
    rulesChanged = false;
    const Document& d = area->document;
    const Ids& ids = d.selection();
    bool first = true;
    for (ObjectId id : ids) {
        auto o = d.find(id);
        std::string source = o->data ? o->data->source : "";
        if (first) fields.text[1] = source;
        else if (fields.text[1] != source) { fields.text[1].clear(); fields.choice[1] = -1; }
        if (first && ids.size() == 1 && o->data && !o->data->key.isNull()) fields.text[2] = shownAs(o->data->key);
        if (rules.empty() && o->data) for (const Rule& r : o->data->rules) {
            RuleRow w;
            w.rule = r;
            w.simple = r.when.size() <= 1 && r.scale.empty() && (r.when.empty() || r.when[0].op != Condition::Op::in);
            w.set = int(r.set);
            if (!r.when.empty()) { w.op = r.when[0].op == Condition::Op::empty ? 7 : int(r.when[0].op) + 1; w.field = r.when[0].field; w.value = shownAs(r.when[0].value); }
            w.from = !r.field.empty();
            w.result = w.from ? r.field : shownAs(r.value);
            rules.push_back(std::move(w));
        }
        first = false;
    }
}
bool EditorImpl::applyData() {
    Document& d = area->document;
    std::vector<Rule> made;
    if (rulesChanged) for (const RuleRow& w : rules) {
        if (!w.simple) { made.push_back(w.rule); continue; }
        Rule r;
        r.set = Rule::Set(w.set);
        if (w.op) {
            if (w.field.empty()) { say(Err::outOfRange); return false; }
            Condition c;
            c.field = w.field;
            c.op = w.op == 7 ? Condition::Op::empty : Condition::Op(w.op - 1);
            if (w.op != 7) c.value = typed(w.value);
            r.when.push_back(std::move(c));
        }
        if (w.from) { if (w.result.empty()) { say(Err::outOfRange); return false; } r.field = w.result; } else r.value = r.set == Rule::Set::text ? json::Value(w.result) : typed(w.result);
        made.push_back(std::move(r));
    }
    bool one = d.selection().size() == 1;
    Ids ids = d.selection();
    Err e = d.transact("Data", [&](Document& t) {
        for (ObjectId id : ids) {
            Object o = object(t, id);
            DataLink k = o.data ? *o.data : DataLink{};
            if (fields.touched[1]) k.source = fields.text[1];
            if (one && fields.touched[2]) {
                const std::string& s = fields.text[2];
                k.key = s.empty() ? json::Value() : typed(s);
                if (k.key.isBool()) k.key = json::Value(s);
                // A text key that looks like a number, when the rows have it as a text.
                if (k.key.isNumber() && t.state().live) if (auto i = t.state().live->sources.find(k.source); i != t.state().live->sources.end())
                    if (!i->second->rows.count(rowKey(k.key)) && i->second->rows.count(rowKey(json::Value(s)))) k.key = json::Value(s);
            }
            if (rulesChanged) k.rules = made;
            o.data = k.source.empty() && k.key.isNull() && k.rules.empty() ? nullptr : std::make_shared<const DataLink>(std::move(k));
            put(t, std::move(o));
        }
        return Err::ok;
    });
    if (e != Err::ok) say(e);
    return e == Err::ok;
}
void EditorImpl::ruleRows() {
    const Document& d = area->document;
    const Ids& ids = d.selection();
    if (ids.empty()) return;
    const LiveData* live = d.state().live.get();
    float gap = float(6 * scale), full = ImGui::GetContentRegionAvail().x;
    textRow(1, "panel.source");
    if (live && !live->sources.empty()) {
        ImGui::SameLine(0, float(4 * scale));
        if (ImGui::BeginCombo("##sources", "", ImGuiComboFlags_NoPreview)) {
            for (const auto& [name, s] : live->sources) if (ImGui::Selectable(name.c_str())) { fields.text[1] = name; fields.touched[1] = true; }
            ImGui::EndCombo();
        }
    }
    if (ids.size() == 1) textRow(2, "panel.key");
    // The row of the object, and the names of its columns.
    const json::Value* row = nullptr;
    std::vector<std::string> columns;
    if (live) if (auto s = live->sources.find(fields.text[1]); s != live->sources.end()) {
        auto o = d.find(ids[0]);
        json::Value key = fields.text[2].empty() ? json::Value(o->refnum) : typed(fields.text[2]);
        auto r = s->second->rows.find(rowKey(key));
        if (r == s->second->rows.end()) r = s->second->rows.find(rowKey(json::Value(fields.text[2])));
        if (r != s->second->rows.end()) row = &r->second;
        const json::Value* any = row ? row : s->second->rows.empty() ? nullptr : &s->second->rows.begin()->second;
        if (any) for (const auto& [name, v] : any->members()) columns.push_back(name);
    }
    if (ids.size() == 1) {
        std::string text;
        if (row) for (const auto& [name, v] : row->members()) { if (text.size() > 160) { text += " ..."; break; } text += (text.empty() ? "" : "   ") + name + ": " + shownAs(v); }
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + full);
        ImGui::TextDisabled("%s", (row ? text : t("panel.norow")).c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::SeparatorText(t("panel.rules").c_str());
    if (rules.empty()) ImGui::TextDisabled("%s", t("panel.norules").c_str());
    auto column = [&](const char* id, std::string& s, float w) {
        float b = columns.empty() ? 0 : ImGui::GetFrameHeight() + float(2 * scale);
        ImGui::SetNextItemWidth(w - b);
        bool c = input(id, s, t("panel.column").c_str());
        if (columns.empty()) return c;
        ImGui::SameLine(0, float(2 * scale));
        if (ImGui::BeginCombo((std::string(id) + "l").c_str(), "", ImGuiComboFlags_NoPreview)) { for (const auto& n : columns) if (ImGui::Selectable(n.c_str())) { s = n; c = true; } ImGui::EndCombo(); }
        return c;
    };
    auto combo = [&](const char* id, int& v, int count, float w, const std::function<std::string(int)>& name) {
        bool c = false;
        ImGui::SetNextItemWidth(w);
        if (ImGui::BeginCombo(id, name(v).c_str())) { for (int i = 0; i < count; ++i) if (ImGui::Selectable((name(i) + "##" + std::to_string(i)).c_str(), i == v)) { v = i; c = true; } ImGui::EndCombo(); }
        return c;
    };
    int gone = -1, up = -1;
    float unit = (full - 3 * gap - 2 * ImGui::GetFrameHeight() - float(8 * scale)) / 10;
    ImGui::BeginChild("##rules", {0, std::clamp(float(rules.size()) * (2 * ImGui::GetFrameHeightWithSpacing() + gap), 1.f, float(std::max(80.0, height * 0.42) * scale))});           // 0 would take all the height
    for (std::size_t i = 0; i < rules.size(); ++i) {
        RuleRow& w = rules[i];
        ImGui::PushID(int(i));
        ImGui::BeginDisabled(!w.simple);
        auto set = [&](int k) { return t(("rule." + std::to_string(k)).c_str()); };
        bool c = combo("##set", w.set, kSets, unit * 3.4f, set);
        ImGui::SameLine(0, gap);
        c |= combo("##from", w.from, 2, unit * 2.4f, [&](int k) { return t(k ? "panel.column" : "panel.value"); });
        ImGui::SameLine(0, gap);
        float rest = unit * 4.2f;
        if (w.from) c |= column("##result", w.result, rest);
        else {
            bool color = isColorSet(w.set);
            ImGui::SetNextItemWidth(rest - (color ? ImGui::GetFrameHeight() + float(2 * scale) : 0));
            c |= input("##result", w.result, color ? "#RRGGBB" : w.set == int(Rule::Set::text) ? "{name}" : "");
            if (color) {
                std::int32_t v = 0xFFFFFF;
                parseColor(w.result, v);
                float k[3] = {float(v >> 16 & 255) / 255, float(v >> 8 & 255) / 255, float(v & 255) / 255};
                ImGui::SameLine(0, float(2 * scale));
                if (ImGui::ColorEdit3("##pick", k, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_PickerHueBar)) {
                    char b[8];
                    std::snprintf(b, sizeof b, "#%02X%02X%02X", int(std::lround(k[0] * 255)), int(std::lround(k[1] * 255)), int(std::lround(k[2] * 255)));
                    w.result = b;
                    c = true;
                }
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine(0, gap);
        ImGui::BeginDisabled(i == 0);
        if (ImGui::ArrowButton("##up", ImGuiDir_Up)) up = int(i);
        ImGui::EndDisabled();
        ImGui::SameLine(0, float(2 * scale));
        if (ImGui::Button("-", {ImGui::GetFrameHeight(), 0})) gone = int(i);
        if (!w.simple) ImGui::TextDisabled("%s", t("panel.advanced").c_str());        // several conditions or a scale: made by code
        else {
            static const char* const ops[] = {"", "=", "#", "<", "<=", ">", ">="};
            c |= combo("##op", w.op, 8, unit * 3.4f, [&](int k) { return k == 0 ? t("panel.always") : k == 7 ? t("panel.empty") : t("panel.when") + " " + ops[k]; });
            if (w.op) {
                ImGui::SameLine(0, gap);
                c |= column("##field", w.field, unit * (w.op == 7 ? 6.6f : 3.6f) + (w.op == 7 ? gap : 0));
                if (w.op != 7) { ImGui::SameLine(0, gap); ImGui::SetNextItemWidth(unit * 3.0f); c |= input("##value", w.value, t("panel.value").c_str()); }
            }
        }
        ImGui::Dummy({0, float(1 * scale)});
        rulesChanged |= c;
        ImGui::PopID();
    }
    ImGui::EndChild();
    if (up > 0) { std::swap(rules[std::size_t(up)], rules[std::size_t(up - 1)]); rulesChanged = true; }
    if (gone >= 0) { rules.erase(rules.begin() + gone); rulesChanged = true; }
    if (rules.size() < kMaxRules && ImGui::Button("+", {ImGui::GetFrameHeight(), 0})) { RuleRow w; w.result = "#2E9E5B"; rules.push_back(std::move(w)); rulesChanged = true; }
}
bool EditorImpl::ruled(int code) const {
    using S = Rule::Set;
    const Document& d = area->document;
    if (!d.state().data() || d.selection().size() > 200) return false;
    auto fits = [&](S s) {
        switch (code) {
            case 12: return s == S::fillPattern;
            case 13: return s == S::fillColor || s == S::textColor;
            case 14: return s == S::linePattern;
            case 15: return s == S::lineColor;
            case 16: return s == S::lineWidth;
            case 27: return s == S::hidden;
            default: return false;
        }
    };
    Ids ids = leaves(d, d.selection());
    return std::any_of(ids.begin(), ids.end(), [&](ObjectId id) { auto o = d.find(id); return o->data && std::any_of(o->data->rules.begin(), o->data->rules.end(), [&](const Rule& r) { return fits(r.set); }); });
}

// ---- styles --------------------------------------------------------------------------------------------------------

void EditorImpl::previewStyle() {
    preview.clear();
    following.clear();
    auto& f = fields;
    const Snapshot& now = area->document.state();
    Document copy;
    copy.load(now);
    std::vector<ObjectPtr> before = copy.state().objects;
    Ids ids = leaves(copy, area->document.selection());
    copy.transact("", [&](Document& d) {
        if (f.choice[1] >= 0) {
            StyleChoice c;
            c.style = styleNames()[std::size_t(f.choice[1])];
            if (f.choice[2] > 0) c.palette = palettes()[std::size_t(f.choice[2] - 1)].name;
            c.color = f.choice[3];
            applyStyle(d, ids, c);
        }
        auto fillOpacity = f.touched[13] ? amount(f.text[13]) : std::nullopt, lineOpacity = f.touched[14] ? amount(f.text[14]) : std::nullopt;
        for (ObjectId id : ids) {
            Object o = object(d, id);
            Fill* fill = fillOf(o);
            Line* line = lineOf(o);
            if (f.touched[10] && !locked(d, id, 25)) o.shadow = f.choice[10] ? std::make_shared<const Shadow>(Shadow{0, 3, 10, 0.25, 0x102A43}) : nullptr;
            if (fill && !locked(d, id, 13)) {
                if (f.touched[11]) fill->gradient = f.choice[11] ? std::make_shared<const Gradient>(Gradient{false, 270, {{0, {}, 0.15}, {1, {}, -0.12}}}) : nullptr;
                if (fillOpacity) fill->opacity = std::clamp(*fillOpacity / 100, 0.0, 1.0);
            }
            if (line && !locked(d, id, 15)) {
                if (f.touched[12]) { LineStyle s = line->style ? *line->style : LineStyle{}; s.dash = f.choice[12] ? std::vector<double>{std::max(3.0, line->width * 3), std::max(2.0, line->width * 2)} : std::vector<double>{}; line->style = s == LineStyle{} ? nullptr : std::make_shared<const LineStyle>(s); }
                if (lineOpacity) line->opacity = std::clamp(*lineOpacity / 100, 0.0, 1.0);
            }
            put(d, std::move(o));
        }
        return Err::ok;
    });
    const auto& after = copy.state().objects;
    for (std::size_t i = 0; i < after.size() && i < before.size(); ++i) if (after[i] != before[i]) preview[after[i]->id] = *after[i];
    frames = std::max(frames, 2);
}
void EditorImpl::styleRows() {
    auto& f = fields;
    bool changed = false;
    float gap = float(8 * scale), w = (ImGui::GetContentRegionAvail().x - 2 * gap) / 3, h = float(50 * scale);
    std::int32_t color = palettes()[f.choice[2] > 0 ? std::size_t(f.choice[2] - 1) : 0].colors[std::size_t(f.choice[3] - 1)];
    for (int i = 0; i < int(styleNames().size()); ++i) {
        if (i % 3) ImGui::SameLine(0, gap);
        ImGui::PushID(i);
        ImVec2 a = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##style", {w, h})) { f.choice[1] = i; changed = true; }
        bool near = ImGui::IsItemHovered() || ImGui::IsItemFocused(), on = f.choice[1] == i;
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(a, {a.x + w, a.y + h}, IM_COL32(255, 255, 255, 255), float(4 * scale));
        d->AddRect(a, {a.x + w, a.y + h}, ImGui::GetColorU32(on || near ? ImGuiCol_CheckMark : ImGuiCol_Border), float(4 * scale), float((on ? 2.5 : 1) * scale));
        ImVec2 p{a.x + float(10 * scale), a.y + float(10 * scale)}, q{a.x + w - float(10 * scale), a.y + h - float(11 * scale)};
        float r = float((i == 0 || i == 5 ? 0 : i == 1 ? 4 : 6) * scale);
        if (i == 2) for (int k = 5; k > 0; --k) d->AddRectFilled({p.x - float(k * scale), p.y - float((k - 2) * scale)}, {q.x + float(k * scale), q.y + float((k + 2) * scale)}, im(0x102A43, 0.05), r + float(k * scale));
        std::int32_t ink = 0x1F2933;
        if (i == 0) d->AddRect(p, q, im(0), r, float(scale));
        else if (i == 1 || i == 2) { d->AddRectFilled(p, q, im(color), r); Fill k{3, color, 1}; ink = readableOn(k); }
        else if (i == 3) { d->AddRectFilled(p, q, im(color, 0.12), r); d->AddRect(p, q, im(color), r, float(1.5 * scale)); }
        else if (i == 4) { d->AddRectFilled(p, q, im(color, 0.4), r); d->AddRect(p, q, im(0xFFFFFF), r, float(scale)); }
        else { d->AddRectFilled(p, q, im(0x1B4B82), r); d->AddRect(p, q, im(0xFFFFFF, 0.8), r, float(scale)); ink = 0xFFFFFF; }
        std::string name = t(("style." + std::to_string(i)).c_str());
        ImVec2 z = ImGui::CalcTextSize(name.c_str());
        d->PushClipRect(p, q, true);
        d->AddText({(p.x + q.x - z.x) / 2, (p.y + q.y - z.y) / 2}, im(ink), name.c_str());
        d->PopClipRect();
        ImGui::PopID();
    }
    std::vector<std::string> names{t("palette.0")};
    for (std::size_t i = 1; i <= palettes().size(); ++i) names.push_back(t(("palette." + std::to_string(i)).c_str()));
    if (comboRow(2, "panel.palette", names)) { changed = true; if (f.choice[1] < 0) f.choice[1] = 2; }
    if (f.choice[2] > 0) {
        const auto& p = palettes()[std::size_t(f.choice[2] - 1)];
        float z = float(26 * scale);
        for (int i = 0; i < 8; ++i) {
            ImGui::PushID(100 + i);
            if (i) ImGui::SameLine(0, float(4 * scale));
            std::int32_t c = p.colors[std::size_t(i)];
            if (ImGui::ColorButton("##c", {float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255, 1}, ImGuiColorEditFlags_NoTooltip, {z, z})) { f.choice[3] = i + 1; changed = true; if (f.choice[1] < 0) f.choice[1] = 2; }
            if (f.choice[3] == i + 1) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_CheckMark), 0, float(2.5 * scale));
            ImGui::PopID();
        }
    }
    if (changed) {                                              // the rows below show what the style brings
        int k = f.choice[1];
        f.choice[10] = k == 2;
        f.choice[11] = k == 2 || k == 4;
        f.choice[12] = f.choice[13] = f.choice[14] = 0;
        f.text[13] = k == 4 ? "40" : "100";
        f.text[14] = "100";
        for (int i = 10; i <= 14; ++i) f.touched[i] = false;
    }
    ImGui::Separator();
    // A style decides about these; a change here refines it.
    changed |= checkRow(10, "panel.shadow");
    ImGui::SameLine(0, gap);
    changed |= checkRow(11, "panel.gradient");
    ImGui::SameLine(0, gap);
    changed |= checkRow(12, "panel.dashes");
    changed |= textRow(13, "panel.fillOpacity");
    changed |= textRow(14, "panel.lineOpacity");
    if (changed) previewStyle();
}
void EditorImpl::loadPanel() {
    auto& f = fields;
    const Document& d = area->document;
    if (panel == 4024) { loadRules(); return; }
    if (panel == 4023) {
        bool first = true;
        for (ObjectId id : d.selection()) {
            auto o = d.find(id);
            auto* s = std::get_if<Segment>(&o->shape);
            if (!s) continue;
            Connector c = s->connector ? *s->connector : Connector{};
            int v[] = {0, s->connector ? int(c.route) + 1 : 0, int(c.from.port), int(c.to.port)};
            std::string x[] = {brief(c.from.gap), brief(c.to.gap), brief(c.bend * 100)};
            for (int k = 1; k <= 3; ++k) f.choice[k] = first || f.choice[k] == v[k] ? v[k] : -1;
            for (int k = 0; k < 3; ++k) { if (first) f.text[4 + k] = x[k]; else if (f.text[4 + k] != x[k]) { f.text[4 + k].clear(); f.choice[4 + k] = -1; } }
            first = false;
        }
        return;
    }
    if (panel != 4025) return;
    f.choice[1] = -1;
    f.choice[2] = 0;
    f.choice[3] = 1;
    int on[3] = {}, of[3] = {};
    std::optional<double> opacity[2];
    bool mixed[2] = {};
    auto same = [&](int k, double v) { if (opacity[k] && *opacity[k] != v) mixed[k] = true; opacity[k] = v; };
    for (ObjectId id : leaves(d, d.selection())) {
        ObjectPtr o = d.find(id);
        const Object& c = *o;
        on[0] += c.shadow != nullptr;
        ++of[0];
        if (const Fill* k = fillOf(c)) { on[1] += k->gradient != nullptr; ++of[1]; same(0, k->opacity); }
        if (const Line* k = lineOf(c)) { on[2] += k->style && !k->style->dash.empty(); ++of[2]; same(1, k->opacity); }
    }
    for (int k = 0; k < 3; ++k) f.choice[10 + k] = on[k] == 0 ? 0 : on[k] == of[k] ? 1 : -1;
    for (int k = 0; k < 2; ++k) { f.text[13 + k] = opacity[k] && !mixed[k] ? brief(*opacity[k] * 100) : ""; f.choice[13 + k] = mixed[k] ? -1 : 0; }
}

}  // namespace dr::ui
