// The panel of Place PDF Page: a page, its preview, and a password when the file needs one.
#include "EditorImpl.h"
#include "ImGuiSkia.h"
#include "../core/PdfPage.h"
#include "../render/Renderer.h"
#include "imgui.h"
#include <algorithm>
#include <cstdlib>

namespace dr::ui {

static int pageIn(const std::string& s, std::size_t pages) {           // 0: not a page of this file
    char* e = nullptr;
    long n = std::strtol(s.c_str(), &e, 10);
    return !s.empty() && !*e && n >= 1 && n <= long(pages) ? int(n) : 0;
}

void EditorImpl::closePdf() {
    if (pdfTexture) removeTexture(pdfTexture);
    pdfTexture = 0;
    pdfShown = 0;
    pdfCentre = 0;
    pdf.reset();
}

void EditorImpl::pdfRows() {
    if (!pdf) return;
    if (pdf->pages.empty()) {
        ImGui::TextUnformatted(t("panel.pdf.locked").c_str());
        if (panelNew || std::exchange(pdfRetry, false)) ImGui::SetKeyboardFocusHere();
        std::string& s = fields.text[3];
        ImGui::SetNextItemWidth(-1);
        char b[256];
        std::snprintf(b, sizeof b, "%s", s.c_str());
        if (ImGui::InputTextWithHint("##password", t("panel.pdf.password").c_str(), b, sizeof b, ImGuiInputTextFlags_Password)) s = b;
        return;
    }
    double box = std::min({260.0, width - 60, height - 190});
    int page = pageIn(fields.text[1], pdf->pages.size());
    if (page && page != pdfShown && box > 40) {
        if (pdfTexture) removeTexture(pdfTexture);
        pdfTexture = 0;
        pdfShown = page;
        Point z = pdf->pages[std::size_t(page - 1)];
        double most = std::max(z.x, z.y);
        if (most > 0) {
            pdfWidth = z.x * box / most;
            pdfHeight = z.y * box / most;
            auto r = render::pdfPage(pdf->file, pdf->password, page, 72 * box * scale / most, 0);
            if (r) { auto p = render::pixels(*r.value.picture.bytes); if (!p.bgra.empty()) pdfTexture = addTexture(p.bgra.data(), p.width, p.height); }
            else say(r.error);
        }
        frames = std::max(frames, 3);
    }
    if (box > 40) {                                                    // always the same height, so that the panel stays in place
        ImVec2 at = ImGui::GetCursorPos();
        float side = float(box * scale), room = ImGui::GetContentRegionAvail().x;
        if (pdfTexture) {
            ImVec2 size{float(pdfWidth * scale), float(pdfHeight * scale)};
            ImGui::SetCursorPos({at.x + std::max(0.f, (room - size.x) / 2), at.y + (side - size.y) / 2});
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::Image(ImTextureID(pdfTexture), size);
            ImGui::GetWindowDrawList()->AddRect(p, {p.x + size.x, p.y + size.y}, ImGui::GetColorU32(ImGuiCol_Border));
        }
        ImGui::SetCursorPos({at.x, at.y + side + ImGui::GetStyle().ItemSpacing.y});
        ImGui::Dummy({0, 0});
    }
    int n = int(pdf->pages.size());
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(t("panel.pdf.page").c_str());
    ImGui::SameLine();
    ImGui::BeginDisabled(n == 1);
    int now = page ? page : std::max(1, pdfShown);
    ImGui::BeginDisabled(now <= 1);
    if (ImGui::ArrowButton("##before", ImGuiDir_Left)) fields.text[1] = std::to_string(now - 1);
    ImGui::EndDisabled();
    ImGui::SameLine();
    char b[12];
    std::snprintf(b, sizeof b, "%s", fields.text[1].c_str());
    ImGui::SetNextItemWidth(float(52 * scale));
    if (ImGui::InputText("##page", b, sizeof b, ImGuiInputTextFlags_CharsDecimal)) fields.text[1] = b;
    ImGui::SameLine();
    ImGui::BeginDisabled(now >= n);
    if (ImGui::ArrowButton("##after", ImGuiDir_Right)) fields.text[1] = std::to_string(now + 1);
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::Text("%s %d", t("panel.pdf.of").c_str(), n);
    checkRow(2, "panel.pdf.resize");
}

bool EditorImpl::applyPdf() {
    if (!pdf) return true;
    if (pdf->pages.empty()) {                                          // the password first, then the same panel shows the pages
        auto r = render::pdfPages(pdf->file, fields.text[3]);
        if (!r) {
            say(r.error);
            if (r.error == Err::permission) message = t("panel.pdf.wrong");
            fields.text[3].clear();
            pdfRetry = true;                                           // type again without a click
            frames = std::max(frames, 3);
            return false;
        }
        pdf->password = std::exchange(fields.text[3], "");
        pdf->pages = std::move(r.value);
        message.clear();
        panelNew = true;                                               // larger now: in the middle again
        pdfCentre = 3;
        frames = std::max(frames, 3);
        return false;
    }
    PdfPlacement p;
    p.page = pageIn(fields.text[1], pdf->pages.size());
    if (!p.page) { say(Err::outOfRange); return false; }
    p.at = Point{0, 0};
    p.resize = fields.choice[2] == 1;
    p.password = pdf->password;
    calls.push_back([a = area, file = pdf, p](Host&) { return placePdf(a, file->file, p).error; });
    return true;
}

}  // namespace dr::ui
