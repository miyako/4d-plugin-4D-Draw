// The editor's menus. Every item is a menu code; the core says whether it is on or checked.
#include "EditorImpl.h"
#include "../core/Patterns.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>

namespace dr::ui {

using namespace detail;

namespace {
#if defined(__APPLE__)
#define CMD "\xE2\x8C\x98"
#define SHIFTED "\xE2\x87\xA7" CMD
#else
#define CMD "Ctrl+"
#define SHIFTED "Ctrl+Shift+"
#endif
ImVec4 swatch(std::int32_t c) { return {(c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f, 1}; }
}  // namespace

bool EditorImpl::item(std::int32_t code, const char* keys) {
    MenuState m = menuState(*area, code);
    std::string label = (code == kRedo ? std::string(t("menu.redo")) : menuText(code, language(), *area)) + "###" + std::to_string(code);
    if (!ImGui::MenuItem(label.c_str(), keys, m.checked, m.enabled)) return false;
    queue(code);
    return true;
}

// Colours and patterns: a grid of swatches. Arrow keys move between them.
void EditorImpl::colorMenu(std::int32_t header, std::int32_t first) {
    if (!ImGui::BeginMenu((menuText(header, language(), *area) + "###" + std::to_string(header)).c_str(), menuState(*area, first).enabled)) return;
    float z = float(15 * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {float(2 * scale), float(2 * scale)});
    const Document& d = area->document;
    std::int32_t now = -1;
    if (d.selection().empty()) now = header == 4002 ? d.state().settings.defaults.fill.color : d.state().settings.defaults.line.color;
    else if (auto o = d.find(d.selection()[0])) { if (header == 4002) { if (auto* f = fillOf(*o)) now = f->color; else if (auto* k = std::get_if<Text>(&o->shape)) now = styleAt(*k, 0).color; } else if (auto* q = lineOf(*o)) now = q->color; }
    for (int i = 0; i < 256; ++i) {
        std::int32_t color = indexToColor(i + 1);
        ImGui::PushID(i);
        if (i % 16) ImGui::SameLine();
        if (ImGui::ColorButton("##c", swatch(color), ImGuiColorEditFlags_NoTooltip, {z, z})) { queue(first + i); ImGui::CloseCurrentPopup(); }
        if (color == now) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_CheckMark), 0, float(2 * scale));
        if (ImGui::IsItemHovered() || ImGui::IsItemFocused()) { char b[24]; std::snprintf(b, sizeof b, "%d  #%06X", i + 1, unsigned(color)); ImGui::SetItemTooltip("%s", b); }
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    ImGui::EndMenu();
}
void EditorImpl::patternMenu(std::int32_t header, std::int32_t first) {
    if (!ImGui::BeginMenu((menuText(header, language(), *area) + "###" + std::to_string(header)).c_str(), menuState(*area, first).enabled)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {float(3 * scale), float(3 * scale)});
    float z = float(24 * scale), cell = z / 12;
    for (int i = 0; i < kPatternCount; ++i) {
        ImGui::PushID(i);
        if (i % 9) ImGui::SameLine();
        ImVec2 at = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##p", {z, z})) { queue(first + i); ImGui::CloseCurrentPopup(); }
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(at, {at.x + z, at.y + z}, IM_COL32_WHITE);
        if (i == 0) d->AddLine({at.x, at.y + z}, {at.x + z, at.y}, IM_COL32(200, 0, 0, 255), float(1.4 * scale));
        else if (i == 2) d->AddRectFilled(at, {at.x + z, at.y + z}, IM_COL32_BLACK);
        else if (const std::uint8_t* b = patternBits(i + 1)) for (int y = 0; y < 12; ++y) for (int x = 0; x < 12; ++x) if (b[y % 8] >> (7 - x % 8) & 1) d->AddRectFilled({at.x + float(x) * cell, at.y + float(y) * cell}, {at.x + float(x + 1) * cell, at.y + float(y + 1) * cell}, IM_COL32_BLACK);
        bool on = menuState(*area, first + i).checked, near = ImGui::IsItemHovered() || ImGui::IsItemFocused();
        d->AddRect(at, {at.x + z, at.y + z}, ImGui::GetColorU32(on || near ? ImGuiCol_CheckMark : ImGuiCol_Border), 0, float((on ? 2.5 : 1) * scale));
        if (near) ImGui::SetItemTooltip("%d", i + 1);
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    ImGui::EndMenu();
}

void EditorImpl::drawMenus() {
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({float(width * scale), float(menuBar.height * scale)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {float(4 * scale), 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1, 1});
    // The bar is as high as a frame: the padding makes it fill the space the layout gives it.
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {ImGui::GetStyle().FramePadding.x, std::floor(std::max(0.f, (float(menuBar.height * scale) - ImGui::GetFontSize()) / 2))});
    ImGui::PushStyleColor(ImGuiCol_MenuBarBg, IM_COL32(0, 0, 0, 0));
    bool open = ImGui::Begin("##menubar", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);
    bool bar = open && ImGui::BeginMenuBar();
    ImGui::PopStyleVar(5);
    ImGui::PopStyleColor();
    if (bar) {
        auto menu = [&](const char* key) { return ImGui::BeginMenu((std::string(t(key)) + "###" + key).c_str(), !panel); };
        auto sub = [&](std::int32_t header) { return ImGui::BeginMenu((menuText(header, language(), *area) + "###" + std::to_string(header)).c_str()); };
        auto sep = [] { ImGui::Separator(); };
        if (openMenu) { openMenu = 0; ImGui::SetWindowFocus(); ImGui::OpenPopup("###menu.file"); }
        if (menu("menu.file")) {
            item(1001, CMD "N"); item(1002, CMD "O"); item(1003, CMD "S"); item(1004, SHIFTED "S"); item(1006); sep();
            item(1013); item(1015); item(1014); sep();
            item(1008); item(1009, CMD "P"); item(1012); sep();
            item(1011);
            ImGui::EndMenu();
        }
        if (menu("menu.edit")) {
            item(2001, CMD "Z"); item(kRedo, SHIFTED "Z"); sep();
            item(2003, CMD "X"); item(2004, CMD "C"); item(2005, CMD "V"); item(2006); item(2007, CMD "D"); sep();
            item(2009, CMD "A");
            ImGui::EndMenu();
        }
        if (menu("menu.text")) {
            if (sub(3001)) {
                int n = int(services().families().size());
                ImGuiListClipper clip;
                clip.Begin(n);
                while (clip.Step()) for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) item(8001 + i);
                float w = 0;
                for (const auto& f : services().families()) w = std::max(w, ImGui::CalcTextSize(f.c_str()).x);
                ImGui::Dummy({w + float(40 * scale), 0});          // the width does not change while scrolling
                ImGui::EndMenu();
            }
            if (sub(3002)) { for (int i = 0; i < int(menuSizes().size()); ++i) item(9001 + i); ImGui::EndMenu(); }
            if (sub(3003)) { item(10001); sep(); item(10002, CMD "B"); item(10003, CMD "I"); item(10004, CMD "U"); item(10005); item(10006); ImGui::EndMenu(); }
            if (sub(3004)) { item(11001); item(11002); item(11003); ImGui::EndMenu(); }
            sep();
            item(3005);
            ImGui::EndMenu();
        }
        if (menu("menu.object")) {
            patternMenu(4001, 12001); colorMenu(4002, 13001); sep();
            patternMenu(4004, 14001); colorMenu(4005, 15001);
            if (sub(4007)) { for (int c = 16001; c <= 16006; ++c) item(c); ImGui::EndMenu(); }
            if (sub(4008)) { for (int c = 17001; c <= 17004; ++c) item(c); sep(); item(17006); item(17007); ImGui::EndMenu(); }
            sep();
            item(4010); item(4011); item(4012); item(4013); item(4015); sep();
            item(4017); item(4018); item(4023); item(4024); item(4025); sep();
            item(4020); item(4021);
            ImGui::EndMenu();
        }
        if (menu("menu.arrange")) {
            item(5001, SHIFTED "]"); item(5002, SHIFTED "["); item(5003, CMD "]"); item(5004, CMD "["); sep();
            item(5006); item(5007); sep();
            item(5009); item(5010); sep();
            item(5011, CMD "G"); item(5012, SHIFTED "G"); sep();
            item(5014);
            ImGui::EndMenu();
        }
        if (menu("menu.layout")) {
            item(6001, CMD "0"); item(6002); item(6003, CMD "-"); item(6004, CMD "+"); sep();
            if (sub(6006)) { for (int c = 18001; c <= 18007; ++c) item(c); ImGui::EndMenu(); }
            item(6008); sep();
            item(6010); item(6011); item(6012); sep();
            item(6014);
            ImGui::EndMenu();
        }
        if (menu("menu.database")) {
            item(7001); item(7002); item(7003); item(7004); sep();
            item(7006); item(7016); sep();
            item(7014);
            ImGui::EndMenu();
        }
        if (menu("menu.tools")) { for (int c = 1; c <= kToolCount; ++c) item(c); ImGui::EndMenu(); }
        ImGui::EndMenuBar();
    }
    ImGui::End();
}

}  // namespace dr::ui
