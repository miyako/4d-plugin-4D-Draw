// The editor: everything it draws. The page goes through the same renderer as files and print.
#include "EditorImpl.h"
#include "../core/Format.h"
#include "../core/Route.h"
#include "../render/Skia.h"
#include "ImGuiSkia.h"
#include "imgui.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include <algorithm>
#include <cmath>

namespace dr::ui {

using namespace detail;

namespace {

struct Look { SkColor bar, line, ink, faint, desk, active, accent, soft; };
Look look(bool dark) {
    if (dark) return {0xFF2C2C2E, 0xFF48484A, 0xFFF2F2F2, 0xFFB4B4BA, 0xFF1A1A1C, 0xFF0A4F94, 0xFF4DA3FF, 0x664DA3FF};
    return {0xFFF6F6F8, 0xFFC9C9CE, 0xFF1C1C1E, 0xFF55555A, 0xFFDCDCE1, 0xFFCCE1F8, 0xFF0A66C8, 0x550A66C8};
}
SkRect sk(const Rect& r) { return SkRect::MakeXYWH(SkScalar(r.x), SkScalar(r.y), SkScalar(r.width), SkScalar(r.height)); }
SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint stroke(SkColor c, double w) { SkPaint p = fill(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(SkScalar(w)); return p; }
void dash(SkPaint& p, float on, float off) { const SkScalar v[] = {on, off}; p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(v, 2), 0)); }
ImU32 im(SkColor c) { return IM_COL32(SkColorGetR(c), SkColorGetG(c), SkColorGetB(c), SkColorGetA(c)); }

// The nine tools, drawn in a 20 x 20 box.
void icon(SkCanvas& c, int tool, SkColor ink) {
    SkPaint s = stroke(ink, 1.4), f = fill(ink);
    s.setStrokeJoin(SkPaint::kRound_Join);
    s.setStrokeCap(SkPaint::kRound_Cap);
    SkPathBuilder p;
    switch (tool) {
        case 1: p.moveTo(6, 3); p.lineTo(6, 16); p.lineTo(9.2f, 13); p.lineTo(11.3f, 17.6f); p.lineTo(13.3f, 16.7f); p.lineTo(11.2f, 12.2f); p.lineTo(15.4f, 12); p.close(); c.drawPath(p.detach(), f); break;
        case 2: p.moveTo(4, 6.5f); p.lineTo(4, 4); p.lineTo(16, 4); p.lineTo(16, 6.5f); p.moveTo(10, 4); p.lineTo(10, 16); p.moveTo(7.5f, 16); p.lineTo(12.5f, 16); c.drawPath(p.detach(), s); break;
        case 3: c.drawLine(4, 16, 16, 4, s); break;
        case 4: c.drawRect(SkRect::MakeLTRB(3.5f, 5, 16.5f, 15), s); break;
        case 5: c.drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(3.5f, 5, 16.5f, 15), 4, 4), s); break;
        case 6: c.drawOval(SkRect::MakeLTRB(3, 4.5f, 17, 15.5f), s); break;
        case 7: c.drawArc(SkRect::MakeLTRB(-8, 4, 16, 28), -90, 90, false, s); break;
        case 8: p.moveTo(4, 8); p.lineTo(10, 3.5f); p.lineTo(16.5f, 8); p.lineTo(13.5f, 16); p.lineTo(6, 16); p.close(); c.drawPath(p.detach(), s); break;
        case 9: p.moveTo(3.5f, 13); p.cubicTo(6, 2, 9, 4, 8.5f, 10); p.cubicTo(8, 17, 12, 16, 13, 11); p.cubicTo(14, 7, 16, 8, 16.5f, 10); c.drawPath(p.detach(), s); break;
        case 10: c.drawRect(SkRect::MakeLTRB(2.5f, 3, 8, 8), s); c.drawRect(SkRect::MakeLTRB(12, 12, 17.5f, 17), s); p.moveTo(8, 5.5f); p.lineTo(14.7f, 5.5f); p.lineTo(14.7f, 12); c.drawPath(p.detach(), s); break;
        default: break;
    }
}
bool isDark(const EditorImpl& e) { const std::string& a = e.area->options.appearance; return a == "auto" ? e.dark : a == "dark"; }

}  // namespace

std::string EditorImpl::viewKey() const {
    const Area& a = *area;
    std::string s;
    auto add = [&](double v) { s += std::to_string(v); s += '/'; };
    for (double v : {a.zoom, a.scroll.x, a.scroll.y, double(a.tool), double(int(a.mode)), double(a.enterable), double(a.document.selection().size()), double(a.expertDisabled.size()), double(a.expert)}) add(v);
    std::uint64_t h = 1469598103934665603ull;
    for (ObjectId id : a.document.selection()) h = (h ^ std::uint64_t(id)) * 1099511628211ull;
    s += std::to_string(h);
    if (a.edit) for (double v : {double(a.edit->object), double(a.edit->first), double(a.edit->last), a.typing ? double(a.typing->style) + a.typing->size * 100 : -1}) add(v);
    return s + a.options.appearance + a.options.canvas + a.options.language;
}

bool EditorImpl::render(void* pixels, int w, int h, std::size_t row) {
    if (width <= 0 || w < 1 || h < 1) return false;
    bool asked = area->redraws != shownRedraws;
    if (!area->updating && !asked && !shownView.empty()) return false;
    if (area->panel) openPanel(std::exchange(area->panel, 0));
    if (((panel >= 3000 && panel < 5000) || panel == 7002 || panel == 7003 || panel == 16006) && area->document.selection() != panelObjects) { panel = 0; fields = {}; preview.clear(); }   // code changed the drawing
    layoutChrome();
    if (area->edit && !editedObject()) { area->edit.reset(); marked.clear(); }
    auto canvasOf = SkCanvas::MakeRasterDirect(SkImageInfo::Make(w, h, kBGRA_8888_SkColorType, kPremul_SkAlphaType), pixels, row);
    if (!canvasOf) return false;
    SkCanvas& c = *canvasOf;
    bool night = isDark(*this);
    Look l = look(night);
    c.clear(l.desk);

    ImGuiContext* previous = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(imgui);
    ImGuiIO& io = ImGui::GetIO();
    static auto lastFrame = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    io.DeltaTime = std::clamp(std::chrono::duration<float>(now - lastFrame).count(), 1.0f / 240, 0.5f);
    lastFrame = now;
    io.DisplaySize = ImVec2(float(w), float(h));
    ImGuiStyle style;
    if (night) ImGui::StyleColorsDark(&style); else ImGui::StyleColorsLight(&style);
    style.WindowPadding = {12, 10};
    style.FramePadding = {6, 3};
    style.ItemSpacing = {8, 6};
    style.WindowRounding = 6;
    style.FrameRounding = style.PopupRounding = style.GrabRounding = 4;
    style.FrameBorderSize = 1;
    style.ScaleAllSizes(float(scale));
    for (auto b : {&ImGuiStyle::WindowBorderSize, &ImGuiStyle::PopupBorderSize, &ImGuiStyle::FrameBorderSize}) style.*b = float(std::max(1.0, std::floor(scale / 2)));
    auto color = [](SkColor k) { return ImVec4(SkColorGetR(k) / 255.f, SkColorGetG(k) / 255.f, SkColorGetB(k) / 255.f, SkColorGetA(k) / 255.f); };
    style.Colors[ImGuiCol_Text] = color(l.ink);
    style.Colors[ImGuiCol_TextDisabled] = color(night ? 0xFF8E8E93 : 0xFF8A8A8F);
    style.Colors[ImGuiCol_WindowBg] = style.Colors[ImGuiCol_PopupBg] = color(night ? 0xFF2C2C2E : 0xFFFBFBFD);
    style.Colors[ImGuiCol_MenuBarBg] = color(l.bar);
    style.Colors[ImGuiCol_FrameBg] = color(night ? 0xFF1C1C1E : 0xFFFFFFFF);
    style.Colors[ImGuiCol_Border] = color(l.line);
    style.Colors[ImGuiCol_TitleBgActive] = style.Colors[ImGuiCol_TitleBg] = color(night ? 0xFF3A3A3C : 0xFFE9E9EE);
    style.Colors[ImGuiCol_Header] = style.Colors[ImGuiCol_HeaderHovered] = style.Colors[ImGuiCol_HeaderActive] = color(l.active);
    style.Colors[ImGuiCol_Button] = color(night ? 0xFF48484A : 0xFFE6E6EB);
    style.Colors[ImGuiCol_ButtonHovered] = style.Colors[ImGuiCol_ButtonActive] = color(l.active);
    style.Colors[ImGuiCol_CheckMark] = color(l.accent);
    style.FontScaleDpi = float(scale);
    style.FontSizeBase = 13;
    ImGui::GetStyle() = style;
    ImGui::NewFrame();

    c.save();
    c.scale(SkScalar(scale), SkScalar(scale));
    if (button()) paintButton(c);
    else { paintCanvas(c); paintChrome(c); }
    c.restore();
    if (!button()) {
        if (menuBar.height > 0) drawMenus();
        if (panel) drawPanel();
    }
    if (!message.empty()) {
        if (now > messageUntil) message.clear();
        else {
            ImDrawList* d = ImGui::GetForegroundDrawList();
            float wrap = float(std::max(60.0, canvas.width - 40) * scale), pad = float(8 * scale);
            ImVec2 z = ImGui::CalcTextSize(message.c_str(), nullptr, false, wrap), at(float((canvas.x + canvas.width / 2) * scale) - z.x / 2, float((canvas.bottom() - 14) * scale) - z.y - pad);
            d->AddRectFilled({at.x - pad, at.y - pad}, {at.x + z.x + pad, at.y + z.y + pad}, im(0xF0303034), float(6 * scale));
            d->AddText(nullptr, 0, at, im(0xFFFFFFFF), message.c_str(), nullptr, wrap);
        }
    }
    bool open = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    if (open != menuOpen) frames = std::max(frames, 3);
    menuOpen = open;
    ImGui::Render();
    renderImGui(ImGui::GetDrawData(), &c);
    if (io.WantTextInput) frames = std::max(frames, 1);
    ImGui::SetCurrentContext(previous);

    if (frames > 0) --frames;
    shownRevision = area->document.revision();
    shownRedraws = area->redraws;
    shownView = viewKey();
    return true;
}

void EditorImpl::paintButton(SkCanvas& c) {
    Look l = look(isDark(*this));
    Rect r{2, 2, width - 4, height - 4};
    c.drawRRect(SkRRect::MakeRectXY(sk(r), 6, 6), fill(l.bar));
    // A small view of the drawing, with the name of the action when there is room.
    const Snapshot& s = area->document.state();
    double label = height > 40 ? 20 : 0;
    Rect box{8, 8, width - 16, height - 16 - label};
    double z = std::min(box.width / s.settings.width, box.height / s.settings.height);
    if (z > 0) {
        Rect page{box.center().x - s.settings.width * z / 2, box.center().y - s.settings.height * z / 2, s.settings.width * z, s.settings.height * z};
        c.drawRect(sk(page), fill(SK_ColorWHITE));
        c.save();
        c.clipRect(sk(page));
        c.translate(SkScalar(page.x), SkScalar(page.y));
        c.scale(SkScalar(z), SkScalar(z));
        render::paint(c, buildScene(s, services().text()), {scale * z, true, false, false});
        c.restore();
        c.drawRect(sk(page), stroke(l.line, 1 / scale));
    }
    c.drawRRect(SkRRect::MakeRectXY(sk(r), 6, 6), stroke(l.line, 1));
    if (label > 0) {
        std::string t = menuText(1011, language(), *area);
        ImVec2 q = ImGui::CalcTextSize(t.c_str());
        ImGui::GetBackgroundDrawList()->AddText({float(width * scale) / 2 - q.x / 2, float((height - 24) * scale)}, im(l.ink), t.c_str());
    }
}

void EditorImpl::paintCanvas(SkCanvas& c) {
    bool night = isDark(*this), adaptive = night && area->options.canvas == "adaptive";
    Look l = look(night);
    const Document& d = area->document;
    const Settings& s = d.state().settings;
    c.save();
    c.clipRect(sk(canvas));
    c.clear(shows(11) ? l.desk : adaptive ? 0xFF1C1C1E : SK_ColorWHITE);
    double hair = 1 / scale;
    auto view = [&](const Rect& r) { Point a = toView({r.x, r.y}), b = toView({r.right(), r.bottom()}); return Rect{a.x, a.y, b.x - a.x, b.y - a.y}; };
    Rect sheet{-s.page.left, -s.page.top, s.width + s.page.left + s.page.right, s.height + s.page.top + s.page.bottom};
    SkColor paper = adaptive ? 0xFF1C1C1E : SK_ColorWHITE;
    if (shows(10)) {
        c.drawRect(sk(view(sheet)), fill(paper));
        c.drawRect(sk(view(sheet)), stroke(l.line, hair));
    } else if (shows(11)) c.drawRect(sk(view({0, 0, s.width, s.height})), fill(paper));

    Rect seen = visibleRect(*area);
    auto grid = [&] {
        double base = s.ruler.pointsPerBase(), step = base * s.ruler.baseValue / std::max(1, s.ruler.divisions);
        int every = std::max(1, s.ruler.divisions);
        while (step * k() < 5) { step *= every; if (every < 2) every = 2; }
        SkColor strong = adaptive ? 0x50A0A0B0 : 0x503C6EA0, light = adaptive ? 0x28A0A0B0 : 0x283C6EA0;
        double x0 = std::max(0.0, seen.x), x1 = std::min(s.width, seen.right()), y0 = std::max(0.0, seen.y), y1 = std::min(s.height, seen.bottom());
        for (std::int64_t i = std::int64_t(std::ceil((x0 - s.origin.x) / step)); s.origin.x + double(i) * step <= x1; ++i) { Point a = toView({s.origin.x + double(i) * step, y0}), b = toView({0, y1}); c.drawLine(SkScalar(a.x), SkScalar(a.y), SkScalar(a.x), SkScalar(b.y), stroke(i % every ? light : strong, hair)); }
        for (std::int64_t i = std::int64_t(std::ceil((y0 - s.origin.y) / step)); s.origin.y + double(i) * step <= y1; ++i) { Point a = toView({x0, s.origin.y + double(i) * step}), b = toView({x1, 0}); c.drawLine(SkScalar(a.x), SkScalar(a.y), SkScalar(b.x), SkScalar(a.y), stroke(i % every ? light : strong, hair)); }
    };
    if (shows(2) && !s.ruler.linesThroughObjects) grid();

    // Only what is in view, with the objects of a drag as they will be.
    Snapshot part;
    part.settings = s;
    part.resources = d.state().resources;
    part.live = d.state().live;
    part.showData = d.state().showData;
    std::int32_t markedCaretAt = 0;
    ObjectId composing = area->edit && !marked.empty() ? area->edit->object : 0;
    double margin = 40;
    Rect wide{seen.x - margin, seen.y - margin, seen.width + 2 * margin, seen.height + 2 * margin};
    for (const auto& o : d.state().objects) {
        if (o->hidden) continue;
        if (!preview.empty()) if (auto i = preview.find(o->id); i != preview.end()) { part.objects.push_back(std::make_shared<Object>(i->second)); continue; }
        if (!preview.empty()) if (auto i = following.find(o->id); i != following.end()) { part.objects.push_back(i->second); continue; }
        if (area->edit && o->data && d.topLevel(area->edit->object) == o->id && o->id != composing) {       // its own text while it is edited
            Object n = *o;
            n.data = nullptr;
            part.objects.push_back(std::make_shared<Object>(std::move(n)));
            continue;
        }
        if (o->id == composing) { part.objects.push_back(std::make_shared<Object>(withMarked(*o, markedCaretAt))); continue; }
        Rect b = o->shadow ? inkBounds(*o) : boundary(*o);
        if (const Line* q = lineOf(*o)) { double g = q->width * 5; b = {b.x - g, b.y - g, b.width + 2 * g, b.height + 2 * g}; }
        if (intersects(wide, b)) part.objects.push_back(o);
    }
    if (ghost && drag == Drag::create && ghost->type != ObjectType::text) { Object g = *ghost; g.id = part.nextId; part.objects.push_back(std::make_shared<Object>(std::move(g))); }
    c.save();
    c.translate(SkScalar(canvas.x - area->scroll.x * k()), SkScalar(canvas.y - area->scroll.y * k()));
    c.scale(SkScalar(k()), SkScalar(k()));
    render::paint(c, buildScene(part, services().text(), Layer::all, {}, &d.state()), {scale * k(), true, adaptive, false});
    c.restore();
    if (shows(2) && s.ruler.linesThroughObjects) grid();

    if (shows(3)) {
        double w = s.page.paperWidth - s.page.left - s.page.right, h = s.page.paperHeight - s.page.top - s.page.bottom;
        if (w > 1 && h > 1) {
            SkPaint p = stroke(l.faint, 1);
            dash(p, 6, 3);
            for (double x = w; x < s.width - 0.01; x += w) { Point a = toView({x, 0}), b = toView({x, s.height}); c.drawLine(SkScalar(a.x), SkScalar(a.y), SkScalar(b.x), SkScalar(b.y), p); }
            for (double y = h; y < s.height - 0.01; y += h) { Point a = toView({0, y}), b = toView({s.width, y}); c.drawLine(SkScalar(a.x), SkScalar(a.y), SkScalar(b.x), SkScalar(b.y), p); }
        }
    }
    if (shows(9)) { SkPaint p = stroke(adaptive ? 0xFF6E6E78 : 0xFF9AA8B8, hair); dash(p, 3, 3); c.drawRect(sk(view({0, 0, s.width, s.height})), p); }

    // Text being edited: its frame, the selection and the caret.
    if (auto o = editedObject()) {
        Object n = *o;
        if (composing) n = withMarked(*o, markedCaretAt);
        const Text& t = std::get<Text>(n.shape);
        Displayed shownText = shown(d, t);
        SkPaint p = stroke(l.accent, hair);
        dash(p, 3, 2);
        c.drawRect(sk(view(n.frame)), p);
        if (!composing && area->edit->first != area->edit->last)
            for (Rect r : services().text().selection(shownText.text, n.frame.width, shownText.fromContent(area->edit->first), shownText.fromContent(area->edit->last)))
                c.drawRect(sk(view({n.frame.x + r.x, n.frame.y + r.y, r.width, r.height})), fill(l.soft));
        else if (auto r = caretRect()) c.drawRect(SkRect::MakeXYWH(SkScalar(r->x - 0.5), SkScalar(r->y), SkScalar(std::max(1.2, hair)), SkScalar(r->height)), fill(adaptive ? 0xFFF2F2F2 : 0xFF000000));
    } else if (panel == 4025) {                                  // nothing over the style that is tried
    } else if (d.selection().size() <= 500 && area->enterable) {
        // Handles.
        for (ObjectId id : d.selection()) {
            auto i = preview.find(id);
            ObjectPtr p = i == preview.end() ? d.find(id) : std::make_shared<const Object>(i->second);
            if (!p || p->hidden || (i == preview.end() && d.topLevel(id) == id && !visible(d, *p))) continue;
            auto v = handles(*p);
            bool fixed = locked(d, id, 5) && locked(d, id, 7), round = area->mode == Area::Mode::rotate;
            if (!p->handles) continue;
            if (area->mode == Area::Mode::reshape && p->type == ObjectType::polygon) {
                const auto& w = std::get<Polygon>(p->shape).vertices;      // lines to the control points
                for (std::size_t n = 0; n < w.size(); ++n) if (w[n].control) {
                    std::size_t to = n && !w[n - 1].control ? n - 1 : n + 1 < w.size() ? n + 1 : 0;
                    Point a = toView(v[n]), b = toView(v[to]);
                    c.drawLine(SkScalar(a.x), SkScalar(a.y), SkScalar(b.x), SkScalar(b.y), stroke(l.accent, hair));
                }
            }
            for (std::size_t n = 0; n < v.size(); ++n) {
                Point a = toView(v[n]);
                bool control = area->mode == Area::Mode::reshape && p->type == ObjectType::polygon && std::get<Polygon>(p->shape).vertices[n].control;
                SkRect r = SkRect::MakeXYWH(SkScalar(a.x - 3), SkScalar(a.y - 3), 6, 6);
                SkColor in = fixed ? 0xFFB0B0B5 : SK_ColorWHITE;
                if (round || control) { c.drawOval(r, fill(in)); c.drawOval(r, stroke(l.accent, 1.2)); }
                else { c.drawRect(r, fill(in)); c.drawRect(r, stroke(l.accent, 1.2)); }
            }
        }
    } else if (!d.selection().empty()) {
        SkPaint p = stroke(l.accent, 1);
        dash(p, 4, 3);
        c.drawRect(sk(view(unionBounds(d, d.selection()))), p);
    }

    // The connector tool: where a line can be attached.
    bool attaching = area->enterable && ((area->tool == kToolCount && (drag == Drag::none || drag == Drag::create)) ||
        (drag == Drag::resize && handle < 2 && [&] { auto o = d.find(target); auto* g = o ? std::get_if<Segment>(&o->shape) : nullptr; return g && g->connector; }()));
    if (attaching && !panel && !menuOpen && canvas.x <= lastView.x && canvas.y <= lastView.y && lastView.x < canvas.right() && lastView.y < canvas.bottom())
        if (Port at = portAt(toDoc(lastView)); at.object) {
            if (at.at.port == Attachment::Port::automatic) c.drawRect(sk(view(boundary(*at.object))), stroke(l.accent, 1.5));
            auto ports = portPoints(*at.object);
            for (std::size_t n = 0; n < ports.size(); ++n) {
                Point q = toView(ports[n]);
                bool on = at.at.port == Attachment::Port(n + 1);
                c.drawCircle(SkScalar(q.x), SkScalar(q.y), on ? 6 : 4, fill(on ? l.accent : SK_ColorWHITE));
                c.drawCircle(SkScalar(q.x), SkScalar(q.y), on ? 6 : 4, stroke(l.accent, 1.4));
            }
        }

    // Work in progress.
    if (moved && (drag == Drag::marquee || drag == Drag::crossing || (drag == Drag::create && ghost && ghost->type == ObjectType::text))) {
        Point a = toView(start), b = toView(last);
        SkPaint p = stroke(l.accent, 1);
        if (drag == Drag::crossing) c.drawLine(SkScalar(a.x), SkScalar(a.y), SkScalar(b.x), SkScalar(b.y), p);
        else {
            SkRect r = SkRect::MakeLTRB(SkScalar(std::min(a.x, b.x)), SkScalar(std::min(a.y, b.y)), SkScalar(std::max(a.x, b.x)), SkScalar(std::max(a.y, b.y)));
            if (drag == Drag::marquee) c.drawRect(r, fill(SkColorSetA(l.accent, 28)));
            c.drawRect(r, p);
        }
    }
    if (!points.empty()) {
        SkPathBuilder p;
        for (std::size_t n = 0; n < points.size(); ++n) { Point a = toView({points[n].x, points[n].y}); if (n) p.lineTo(SkScalar(a.x), SkScalar(a.y)); else p.moveTo(SkScalar(a.x), SkScalar(a.y)); }
        if (drag != Drag::freehand) p.lineTo(SkScalar(lastView.x), SkScalar(lastView.y));
        c.drawPath(p.detach(), stroke(l.accent, 1.2));
        if (drag != Drag::freehand) for (const Vertex& v : points) { Point a = toView({v.x, v.y}); c.drawRect(SkRect::MakeXYWH(SkScalar(a.x - 2.5), SkScalar(a.y - 2.5), 5, 5), fill(l.accent)); }
    }
    c.restore();
}

void EditorImpl::paintChrome(SkCanvas& c) {
    Look l = look(isDark(*this));
    const Document& d = area->document;
    const Settings& s = d.state().settings;
    double hair = 1 / scale;
    ImDrawList* text = ImGui::GetBackgroundDrawList();
    auto put = [&](double x, double y, double size, SkColor color, const std::string& t) { text->AddText(nullptr, float(size * scale), {float(x * scale), float(y * scale)}, im(color), t.c_str()); };
    auto widthOf = [&](double size, const std::string& t) { return ImGui::GetFont()->CalcTextSizeA(float(size * scale), FLT_MAX, 0, t.c_str()).x / scale; };
    auto edge = [&](double x0, double y0, double x1, double y1) { c.drawLine(SkScalar(x0), SkScalar(y0), SkScalar(x1), SkScalar(y1), stroke(l.line, hair)); };

    if (tools.width > 0) {
        c.drawRect(sk(tools), fill(l.bar));
        int perColumn = std::max(1, int((tools.height - 4) / 28));
        for (int i = 0; i < kToolCount; ++i) {
            double x = tools.x + 2 + 28 * (i / perColumn), y = tools.y + 2 + 28 * (i % perColumn);
            MenuState m = menuState(*area, i + 1);
            if (m.checked) c.drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(SkScalar(x + 1), SkScalar(y + 1), 26, 26), 5, 5), fill(l.active));
            c.save();
            c.translate(SkScalar(x + 4), SkScalar(y + 4));
            icon(c, i + 1, m.enabled ? l.ink : SkColorSetA(l.ink, 90));
            if (m.checked && toolKept) c.drawCircle(17.5f, 17.5f, 1.6f, fill(l.accent));
            c.restore();
            if (!menuOpen && !panel && drag == Drag::none && lastView.x >= x && lastView.x < x + 28 && lastView.y >= y && lastView.y < y + 28) {
                std::string tip = t(("tool." + std::to_string(i + 1)).c_str());
                double w = widthOf(12, tip) + 12;
                ImDrawList* top = ImGui::GetForegroundDrawList();
                ImVec2 a(float((tools.right() + 4) * scale), float((y + 4) * scale)), b(a.x + float(w * scale), a.y + float(20 * scale));
                top->AddRectFilled(a, b, im(0xF0303034), float(4 * scale));
                top->AddText(nullptr, float(12 * scale), {a.x + float(6 * scale), a.y + float(3 * scale)}, im(0xFFFFFFFF), tip.c_str());
            }
        }
        edge(tools.right() - hair / 2, tools.y, tools.right() - hair / 2, tools.bottom());
    }
    if (rulerH.width > 0) {
        c.drawRect(sk({rulerV.x, rulerH.y, rulerH.right() - rulerV.x, 18}), fill(l.bar));
        c.drawRect(sk(rulerV), fill(l.bar));
        double unit = s.ruler.pointsPerBase() * s.ruler.baseValue;     // one major division of the scale
        double value = s.ruler.scaleValue;
        while (unit * k() < 24) { unit *= 2; value *= 2; }
        while (unit * k() > 240) { unit /= 2; value /= 2; }
        int divisions = std::max(1, s.ruler.divisions);
        while (divisions > 1 && unit * k() / divisions < 4) divisions = divisions % 2 ? 1 : divisions / 2;
        for (int v = 0; v < 2; ++v) {
            const Rect& r = v ? rulerV : rulerH;
            double from = v ? area->scroll.y : area->scroll.x, o = v ? s.origin.y : s.origin.x, at0 = v ? canvas.y : canvas.x, length = v ? r.height : r.width;
            c.save();
            c.clipRect(sk(r));
            text->PushClipRect({float(r.x * scale), float(r.y * scale)}, {float(r.right() * scale), float(r.bottom() * scale)});
            double step = unit / divisions;
            for (std::int64_t i = std::int64_t(std::floor((from - o) / step)) - divisions; ; ++i) {
                double at = at0 + (o + double(i) * step - from) * k();
                if (at > at0 + length) break;
                bool major = i % divisions == 0, half = divisions % 2 == 0 && i % (divisions / 2) == 0;
                double tick = major ? 18 : half ? 7 : 4;
                if (v) edge(r.right() - tick, at, r.right(), at); else edge(at, r.bottom() - tick, at, r.bottom());
                if (major) {
                    std::string n = measure(double(i / divisions) * value, s.ruler.fractions, s.ruler.divisions);
                    if (v) put(r.x + 1.5, at + 0.5, 8, l.faint, n); else put(at + 2, r.y + 0.5, 9, l.faint, n);
                }
            }
            Point p = lastView;                                  // the pointer
            if (p.x > canvas.x && p.y > canvas.y) { if (v) c.drawLine(SkScalar(r.x), SkScalar(p.y), SkScalar(r.right()), SkScalar(p.y), stroke(l.accent, 1)); else c.drawLine(SkScalar(p.x), SkScalar(r.y), SkScalar(p.x), SkScalar(r.bottom()), stroke(l.accent, 1)); }
            text->PopClipRect();
            c.restore();
        }
        c.drawRect(sk({rulerV.x, rulerH.y, 18, 18}), fill(l.bar));
        edge(rulerV.x, rulerH.bottom(), rulerH.right(), rulerH.bottom());
        edge(rulerV.right(), rulerH.y, rulerV.right(), rulerV.bottom());
    }
    if (barV.height > 0) {
        double w = s.width + s.page.left + s.page.right + 36, h = s.height + s.page.top + s.page.bottom + 36, x0 = -s.page.left - 18, y0 = -s.page.top - 18;
        c.drawRect(sk({barV.x, rulerH.width > 0 ? rulerH.y : barV.y, 14, barH.bottom() - (rulerH.width > 0 ? rulerH.y : barV.y)}), fill(l.bar));
        c.drawRect(sk({tools.right(), barH.y, barH.right() - tools.right(), 14}), fill(l.bar));
        auto thumb = [&](const Rect& r, double from, double visible, double total, bool vertical) {
            double length = vertical ? r.height : r.width, size = std::clamp(visible / total, 0.0, 1.0) * length;
            if (visible >= total) return;
            size = std::max(24.0, size);
            double at = std::clamp(from / (total - visible), 0.0, 1.0) * (length - size);
            SkRect t = vertical ? SkRect::MakeXYWH(SkScalar(r.x + 3.5), SkScalar(r.y + at), 7, SkScalar(size)) : SkRect::MakeXYWH(SkScalar(r.x + at), SkScalar(r.y + 3.5), SkScalar(size), 7);
            c.drawRRect(SkRRect::MakeRectXY(t, 3.5f, 3.5f), fill(SkColorSetA(l.faint, 150)));
        };
        thumb(barV, area->scroll.y - y0, canvas.height / k(), h, true);
        thumb(barH, area->scroll.x - x0, canvas.width / k(), w, false);
        edge(barV.x, barV.y, barV.x, barV.bottom());
        edge(barH.x, barH.y, barH.right(), barH.y);
    }
    std::string zoom = std::to_string(int(std::lround(area->zoom))) + "%";
    if (status.height > 0) {
        c.drawRect(sk(status), fill(l.bar));
        edge(status.x, status.y, status.right(), status.y);
        double x = status.x + 8, y = status.y + 3, end = status.right() - 8;
        if (shows(12)) { end -= widthOf(12, zoom); put(end, y, 12, l.ink, zoom); end -= 12; }
        auto length = [&](double v) { return measure(s.ruler.baseToScale(v / s.ruler.pointsPerBase()), s.ruler.fractions, s.ruler.divisions); };
        auto item = [&](int bit, const std::string& value) {               // the bits of DR COORDINATES
            if (!(s.coordinatePanel >> bit & 1)) return;
            std::string n = std::string(t(("coordinate." + std::to_string(bit)).c_str())) + " " + value;
            double w = widthOf(12, n);
            if (x + w > end) return;
            put(x, y, 12, l.ink, n);
            x += w + 14;
        };
        bool creating = ghost && drag == Drag::create;
        if (!d.selection().empty() || creating) {
            Rect before = creating ? boundary(*ghost) : unionBounds(d, d.selection()), now = before;
            ObjectPtr only = d.selection().size() == 1 ? d.find(d.selection()[0]) : nullptr;
            const Object* one = creating ? &*ghost : only.get();
            bool first = true;
            for (const auto& [id, o] : preview) {
                now = first ? boundary(o) : unite(now, boundary(o));
                first = false;
                if (preview.size() == 1) one = &o;
            }
            auto percent = [](double a, double b) { return formatValue(b > 0 ? std::round(a / b * 100) : 100, "") + "%"; };
            item(0, length(now.width));
            item(1, length(now.height));
            item(2, percent(now.width, before.width));
            item(3, percent(now.height, before.height));
            item(4, length(now.x - before.x));
            item(5, length(now.y - before.y));
            if (one) if (const Segment* k = std::get_if<Segment>(&one->shape)) item(6, length(std::hypot(k->to.x - k->from.x, k->to.y - k->from.y)));
            if (one) item(7, formatValue(std::round(one->rotation), "") + "\xC2\xB0");
        } else if (lastView.x >= canvas.x && lastView.y >= canvas.y && lastView.x < canvas.right() && lastView.y < canvas.bottom()) {
            Point p = toDoc(lastView);
            put(x, y, 12, l.ink, std::string(t("coordinate.pointer")) + "  " + length(p.x - s.origin.x) + "  " + length(p.y - s.origin.y));
        }
    } else if (shows(12) && std::fabs(area->zoom - 100) > 0.5) {       // no panel: a small label in the corner
        double w = widthOf(11, zoom) + 10;
        Rect r{canvas.right() - w - 4, canvas.bottom() - 20, w, 16};
        c.drawRRect(SkRRect::MakeRectXY(sk(r), 4, 4), fill(SkColorSetA(l.bar, 230)));
        put(r.x + 5, r.y + 1.5, 11, l.ink, zoom);
    }
    if (menuBar.height > 0) { c.drawRect(sk(menuBar), fill(l.bar)); edge(0, menuBar.bottom(), width, menuBar.bottom()); }
    if (shows(8)) c.drawRect(sk({hair / 2, hair / 2, width - hair, height - hair}), stroke(l.line, hair));
}

}  // namespace dr::ui
