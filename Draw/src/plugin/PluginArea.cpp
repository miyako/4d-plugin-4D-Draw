// The drawing area in forms, external windows and printed forms.
// The event handling and its workarounds come from 4D Chart, Copyright (c) 2026 Keisuke Miyako (MIT);
// see THIRD-PARTY-NOTICES/4D-Chart.txt.
#include "SdkHost.h"
#include "../core/Internal.h"
#include "../core/Strings.h"
#include "../core/Text.h"
#include "../render/Renderer.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>

namespace dr::plugin {

namespace {

using Clock = std::chrono::steady_clock;

struct View final : TextInputClient {
    std::int32_t ref = 0;                         // the reference 4D keeps for this area
    std::shared_ptr<Area> area;
    std::unique_ptr<ui::Editor> editor;
    std::unique_ptr<TextInput> input;
    Rect rect;                                    // in the window
    std::int32_t table = 0;
    bool fullWindow = false, printing = false, created = false, buttonDown = false, reading = false;
    int clicks = 0;
    Clock::time_point clicked{};
    Point at, clickedAt;
    std::uint32_t modifiers = 0;
    char16_t high = 0;                            // first half of a surrogate pair
    std::uint64_t drawn = ~0ull;                  // Area::redraws of the pixels
    Bytes pixels;
    int width = 0, height = 0;
    std::string cursor;

    ~View() override { if (input) input->end(); }
    void send(ui::Input e) { editor->handle(e); }
    void insertText(std::u16string_view s) override { ui::Input e{ui::Input::Type::text}; e.text = s; send(std::move(e)); }
    void setMarkedText(std::u16string_view s, std::int32_t caret) override { ui::Input e{ui::Input::Type::marked}; e.text = s; e.caretInMarked = caret; send(std::move(e)); }
    void unmarkText() override { setMarkedText({}, 0); }
    void key(ui::Key k, std::uint32_t m) override { ui::Input e{ui::Input::Type::key}; e.key = k; e.modifiers = m; send(std::move(e)); }
    std::optional<Rect> caret() override { return editor->caret(); }
    bool editing() override { return editor->typing(); }
    void focusLost() override { send(ui::Input{ui::Input::Type::focusOut}); }
};
using ViewPtr = std::shared_ptr<View>;            // events nest: a view may be closed by a method it calls

std::mutex gViews;
std::map<std::int32_t, ViewPtr> views;
struct FullWindow { std::shared_ptr<Area> opening; PA_Dial4D dialog = nullptr; AreaId area = 0; std::int32_t process = 0; } gFull;

PA_Event* rawEvent(PA_PluginParameters p) { return reinterpret_cast<PA_Event**>(p->fParameters)[0]; }
std::uint32_t modifiersOf(const PA_Event* e) {
    short f = e ? e->fModifiers : 0;
    return (f & 0x0100 ? ui::command : 0u) | (f & 0x0200 ? ui::shift : 0u) | (f & 0x0800 ? ui::option : 0u) | (f & 0x1000 ? ui::control : 0u);
}
ViewPtr viewFor(PA_PluginParameters p) {
    std::lock_guard g(gViews);
    auto i = views.find(std::int32_t(reinterpret_cast<std::intptr_t>(PA_GetAreaReference(p))));
    return i == views.end() ? nullptr : i->second;
}
Rect rectOf(PA_PluginParameters p) {
    PA_Rect r = PA_GetAreaRect(p);
    return {double(r.fLeft), double(r.fTop), std::max(1.0, double(r.fRight - r.fLeft)), std::max(1.0, double(r.fBottom - r.fTop))};
}
double portHeight(PA_PluginParameters p) { PA_Rect r = PA_GetAreaPortBounds(p); return r.fBottom - r.fTop; }

// ---- fields and templates ----------------------------------------------------------------------------------------------

void markSaved(View& v) { std::lock_guard g(v.area->mutex); v.area->document.markSaved(); }

// The field that holds the drawing of an area named Plan: Plan_, in the form's table.
void findField(View& v) {
    if (v.table < 1 || v.area->name.empty()) return;
    for (std::int32_t f = 1, n = host().fieldCount(v.table); f <= n; ++f) {
        auto i = host().fieldInfo(v.table, f);
        using K = FieldInfo::Kind;
        if (!i || !sameName(i.value.field, v.area->name + "_")) continue;
        if (i.value.kind == K::picture || i.value.kind == K::blob || i.value.kind == K::text || i.value.kind == K::object) {
            std::lock_guard g(v.area->mutex);
            v.area->autosaveTable = v.table;
            v.area->autosaveField = f;
        }
        return;
    }
}
bool loadTemplate(View& v) {
    auto b = host().readTemplate(v.area->name);
    return b && loadBytes(host(), v.area, *b, "", true) == Err::ok;
}
void loadRecord(View& v) {
    std::int32_t t, f;
    { std::lock_guard g(v.area->mutex); t = v.area->autosaveTable; f = v.area->autosaveField; }
    if (f && loadFromField(host(), v.area, t, f) != Err::ok) {                   // an empty field, as in a new record
        { std::lock_guard g(v.area->mutex); detail::newDrawing(*v.area); }
        loadTemplate(v);
    }
    if (f) markSaved(v);
    else refreshReferences(host(), v.area);
}
void saveRecord(View& v) {
    std::int32_t t, f, method;
    bool modified, confirm;
    {
        std::lock_guard g(v.area->mutex);
        t = v.area->autosaveTable;
        f = v.area->autosaveField;
        const Preferences& p = v.area->document.state().settings.preferences;
        method = p.saveMethod;
        confirm = p.confirm;
        modified = v.area->document.modified();
    }
    if (f) {
        Err e = saveToField(host(), v.area, -2, t, f, method);
        v.editor->report(e);
        if (e == Err::ok) markSaved(v);
    } else if (modified && confirm && v.table > 0 && cooperative()) {
        constexpr PA_long32 kConfirm = 162;
        std::vector<Var> a;
        std::string l = host().language();
        a.push_back(Var::text(tr(l, "panel.unsaved")));
        a.push_back(Var::text(tr(l, "menu.1003")));
        a.push_back(Var::text(tr(l, "panel.cancel")));
        run4D(kConfirm, a);
        std::u16string ok = u"OK";
        if (Var(PA_GetVariable(unichars(ok))).toNumber() == 1) v.editor->report(runMenu(host(), v.area, 1003));
        else markSaved(v);                                                        // asked once
    }
}

// ---- life ------------------------------------------------------------------------------------------------------------------

void open(PA_PluginParameters p, bool window) {
    auto v = std::make_shared<View>();
    std::shared_ptr<Area> shown = std::exchange(gFull.opening, nullptr);
    v->fullWindow = shown != nullptr;
    v->area = shown ? shown : Registry::shared().get(Registry::shared().create(window ? Area::Kind::window : Area::Kind::form));
    if (!v->area) return;
    v->ref = shown ? -1000 - v->area->id : v->area->id;
    v->editor = std::make_unique<ui::Editor>(v->area);
    v->editor->setLanguage(host().language());
    v->input = TextInput::create();
    v->rect = rectOf(p);
    v->table = window ? -1 : 0;
    // Read the properties from the event: PA_GetPluginProperties also marks it handled, and the area
    // then never sees the mouse.
    if (auto* q = reinterpret_cast<PA_PluginProperties*>(rawEvent(p)->fMessage); q && !window) {
        v->printing = q->fPrintingMode != 0;
        v->reading = q->fPageMode == 2;
        v->table = q->fTable;
    }
    PA_SetAreaReference(p, reinterpret_cast<void*>(std::intptr_t(v->ref)));       // 4D puts it in the area's variable
    { std::lock_guard g(gViews); views[v->ref] = v; }
    if (shown) return;
    for (PA_Unistring* n : {PA_GetAreaName(p), PA_GetAreaObjectName(p)})
        if (n && PA_GetUnistringLength(n) > 0) { std::lock_guard g(v->area->mutex); v->area->name = utf8(*n); break; }
    if (v->reading) { std::lock_guard g(v->area->mutex); v->area->enterable = false; }
    findField(*v);
    loadTemplate(*v);
    if (v->area->autosaveField && PA_RecordNumber(short(v->table)) != -1) loadRecord(*v);
    markSaved(*v);
    if (tracing()) std::fprintf(stderr, "DR area %d '%s' table %d field %d printing %d window %d\n", v->ref, v->area->name.c_str(), v->table, v->area->autosaveField, v->printing, window);
}
void deliver(PA_PluginParameters p, const ViewPtr& v) {
    deliverEvents(host(), v->area, [&](std::int32_t code) {
        if (tracing()) std::fprintf(stderr, "DR event %d area %d\n", code, v->area->id);
        Value a[] = {{v->area->id}, {code}, {v->table}, {v->area->autosaveField}};
        callMethod(eventMethod(), a);
        if (!v->fullWindow) PA_CallPluginAreaMethod(p);
    });
}
void close(PA_PluginParameters p, const ViewPtr& v) {
    v->input->end();
    if (!v->fullWindow && v->created) {
        { std::lock_guard g(v->area->mutex); v->area->event(2); }
        deliver(p, v);
    }
    { std::lock_guard g(gViews); views.erase(v->ref); }
    if (!v->fullWindow) Registry::shared().destroy(v->area->id);
    PA_SetAreaReference(p, nullptr);
}

// What the user chose, then the events it caused. Outside drawing, and with no lock held.
void work(PA_PluginParameters p, const ViewPtr& v) {
    for (int round = 0; round < 8; ++round) {
        auto commands = v->editor->takeMenuCommands();
        auto calls = v->editor->takeCalls();
        if (commands.empty() && calls.empty()) break;
        for (std::int32_t code : commands) {
            std::string method;
            { std::lock_guard g(v->area->mutex); method = menuMethod(*v->area); }
            Value a[] = {{v->area->id}, {code}, {std::int32_t(v->modifiers)}};
            if (code == detail::kRedo || !callMethod(method, a)) v->editor->report(runMenu(host(), v->area, code));
        }
        for (auto& f : calls) v->editor->report(f(host()));
    }
    deliver(p, v);
}

// ---- drawing ------------------------------------------------------------------------------------------------------------------

void* contextOf(PA_PluginParameters p) {
    if (void* c = reinterpret_cast<void*>(rawEvent(p)->fMessage)) return c;
    PA_PluginProperties q{};
    PA_GetPluginProperties(p, &q);
#if defined(_WIN32)
    return q.fWinHDC;
#else
    return q.fMacPort;
#endif
}
void update(PA_PluginParameters p, View& v) {
    void* c = contextOf(p);
    if (!c) return;
    v.rect = rectOf(p);
    DrawTarget t{c, v.rect, portHeight(p)};
    double scale = backingScale(t);
    int w = int(std::ceil(v.rect.width * scale)), h = int(std::ceil(v.rect.height * scale));
    bool held;                                                                    // DR SET UPDATE MODE 0: keep the last picture
    std::uint64_t redraws;
    { std::lock_guard g(v.area->mutex); redraws = v.area->redraws; held = !v.area->updating && redraws == v.drawn && w == v.width && h == v.height; }
    if (!held) {
        v.pixels.resize(std::size_t(w) * std::size_t(h) * 4);
        v.width = w;
        v.height = h;
        v.drawn = redraws;
        v.editor->setViewport(v.rect.width, v.rect.height, scale);
        v.editor->setDark(darkMode());
        v.editor->render(v.pixels.data(), w, h, std::size_t(w) * 4);
    }
    present(t, v.pixels.data(), w, h, std::size_t(w) * 4);
}
void paintPage(const DrawTarget& t, Scene s) {
    s.area = {0, 0, t.area.width, t.area.height};
    if (t.printing) {
        auto pdf = render::pdf({&s, 1}, t.area.width, t.area.height);
        if (pdf && presentPdf(t, pdf.value)) return;
    }
    double scale = t.printing ? std::clamp(backingScale(t), 300.0 / 72, 8.0) : backingScale(t);
    int w = int(std::ceil(t.area.width * scale)), h = int(std::ceil(t.area.height * scale));
    Bytes b(std::size_t(w) * std::size_t(h) * 4);
    if (render::raster(s, scale, render::CanvasAppearance::paper, b.data(), w, h, std::size_t(w) * 4) == Err::ok) present(t, b.data(), w, h, std::size_t(w) * 4);
}
double drawingHeight(View& v) {
    std::lock_guard g(v.area->mutex);
    double bottom = 1;
    for (const auto& o : v.area->document.state().objects) if (!o->hidden) bottom = std::max(bottom, boundary(*o).bottom() + 1);
    return bottom;
}
// 4D prints a form with a new instance of its areas.
bool printEvent(PA_PluginParameters p, const ViewPtr& v, PA_AreaEvent e) {
    switch (e) {
        case eAE_Deinit: return false;
        case eAE_LoadRecord: loadRecord(*v); return true;
        case eAE_TestPrintSize: return true;
        case eAE_GetPrintSize: {
            bool variable;
            { std::lock_guard g(v->area->mutex); variable = v->area->document.state().settings.preferences.variableFrame; }
            rawEvent(p)->fMessage = PA_long32(std::ceil(variable ? drawingHeight(*v) : rectOf(p).height));
            return true;
        }
        case eAE_PrintBand: case eAE_Update: {
            void* c = reinterpret_cast<void*>(rawEvent(p)->fMessage);
            if (!c) return true;
            Scene s;
            { std::lock_guard g(v->area->mutex); s = buildScene(v->area->document.state(), render::textEngine()); }
            paintPage({c, rectOf(p), portHeight(p), true}, std::move(s));
            return true;
        }
        default: PA_DontTakeEvent(p); return true;
    }
}
void designPicture(PA_PluginParameters p) {                                       // the form editor
    void* c = contextOf(p);
    if (!c) return;
    DrawTarget t{c, rectOf(p), portHeight(p)};
    double w = t.area.width, h = t.area.height, u = std::min(w, h) / 10;
    Document d;
    d.transact("", [&](Document& x) {
        auto add = [&](ObjectType type, Rect r, decltype(Object::shape) shape) { Object o; o.type = type; o.frame = r; o.shape = std::move(shape); x.add(std::move(o)); };
        add(ObjectType::rectangle, {0.5, 0.5, w - 1, h - 1}, Rectangle{{3, 0xFFFFFF}, {3, 0x999999, 1}, 0});
        add(ObjectType::rectangle, {u, u * 3, u * 5, u * 5}, Rectangle{{3, 0xBFD7EA}, {3, 0x2B6CB0, 1}, 0});
        add(ObjectType::oval, {u * 4, u * 1.5, u * 4.5, u * 4.5}, Oval{{3, 0xFBD38D, 0.8}, {3, 0xC05621, 1}});
        return Err::ok;
    });
    paintPage(t, buildScene(d.state(), render::textEngine()));
}

// ---- input ---------------------------------------------------------------------------------------------------------------------

ui::Key keyOf(PA_KeyCode c, PA_Unichar ch) {
    using K = ui::Key;
    switch (c) {
        case KEY_BACKSPACE: return K::backspace;
        case KEY_DELETE: return K::del;
        case KEY_LEFT: return K::left;
        case KEY_RIGHT: return K::right;
        case KEY_UP: return K::up;
        case KEY_DOWN: return K::down;
        case KEY_HOME: return K::home;
        case KEY_END: return K::end;
        case KEY_PAGEUP: return K::pageUp;
        case KEY_PAGEDOWN: return K::pageDown;
        case KEY_ENTER: case KEY_RETURN: return K::enter;
        case KEY_ESCAPE: return K::escape;
        case KEY_TAB: return K::tab;
        default: break;
    }
    return ch == 8 ? K::backspace : ch == 127 ? K::del : ch == 13 || ch == 3 ? K::enter : ch == 27 ? K::escape : ch == 9 ? K::tab : K::none;
}
void keyDown(PA_PluginParameters p, View& v) {
    PA_Unichar ch = 0;
    PA_KeyCode code = KEY_OTHER;
    char alt = 0, command = 0, shift = 0;
    PA_GetKey(p, &ch, &code, &alt, &command, &shift);
    v.modifiers = modifiersOf(rawEvent(p)) | (command ? ui::command : 0u) | (alt ? ui::option : 0u) | (shift ? ui::shift : 0u);
    ui::Input e{ui::Input::Type::key};
    e.modifiers = v.modifiers;
    e.key = keyOf(code, ch);
    bool taken = false;
    if (e.key != ui::Key::none) taken = v.editor->handle(e);
    else if (ch >= 0x20) {
        if (ch >= 0xD800 && ch < 0xDC00) { v.high = char16_t(ch); return; }
        e.type = ui::Input::Type::text;
        if (char16_t high = std::exchange(v.high, u'\0'); high && ch >= 0xDC00 && ch < 0xE000) e.text += high;
        e.text += char16_t(ch);
        taken = v.editor->handle(e);
    }
    if (taken) return;
    if (e.key == ui::Key::tab) { if (v.modifiers & ui::shift) PA_GotoPreviousField(p); else PA_GotoNextField(p); }
    else PA_DontTakeEvent(p);
}
void syncTextInput(View& v) {
    bool want = v.editing();
    if (want) v.input->begin(v, v.rect);
    else if (v.input->active()) v.input->end();
}
void editCommand(View& v, PA_AreaEvent e) {
    std::int32_t code = e == eAE_UndoCommand ? 2001 : e == eAE_RedoCommand ? detail::kRedo : e == eAE_CutCommand ? 2003 : e == eAE_CopyCommand ? 2004
                      : e == eAE_PasteCommand ? 2005 : e == eAE_ClearCommand ? 2006 : 2009;
    if (v.editor->usesKeyboard()) {                                               // a panel's field
        if (code == 2005) v.insertText(toUtf16(readClipboardText()));
        return;
    }
    v.editor->report(runMenu(host(), v.area, code));
}

}  // namespace

void areaEvent(PA_PluginParameters p) {
    PA_AreaEvent event = PA_GetAreaEvent(p);
    if (tracing() && event != eAE_Idle && event != eAE_Cursor && event != eAE_EndExecutionCycle && event != eAE_UpdateEditCommands) std::fprintf(stderr, "DR sdk %d\n", int(event));
    switch (event) {
        case eAE_InitArea: case eAE_InitAdvancedProperties:                      // forms send the second, windows the first
            if (!viewFor(p)) open(p, event == eAE_InitArea);
            return;
        case eAE_DesignUpdate: designPicture(p); return;
        case eAE_IsFocusable: PA_SetAreaFocusable(p, 1); return;
        default: break;
    }
    ViewPtr v = viewFor(p);
    if (!v) { PA_DontTakeEvent(p); return; }
    if (v->printing && printEvent(p, v, event)) return;
    auto mouse = [&](ui::Input::Type type) {
        ui::Input e{type};
        short x = 0, y = 0;
        PA_GetClick(p, &x, &y);
        v->rect = rectOf(p);
        e.at = v->at = {x - v->rect.x, y - v->rect.y};
        e.modifiers = v->modifiers = modifiersOf(rawEvent(p));
        return e;
    };
    using T = ui::Input::Type;
    bool redraw = false;
    switch (event) {
        case eAE_Deinit: close(p, v); return;
        case eAE_Update:
            update(p, *v);
            if (!v->created && !v->fullWindow) { std::lock_guard g(v->area->mutex); v->area->event(1); }
            v->created = true;
            return;                                                              // methods run on the next event, not while drawing
        case eAE_Scroll: case eAE_ShowHide: case eAE_PageChange: v->rect = rectOf(p); redraw = true; break;
        case eAE_MouseDown: {
            ui::Input e = mouse(T::mouseDown);
            auto now = Clock::now();
            bool near = std::fabs(e.at.x - v->clickedAt.x) < 4 && std::fabs(e.at.y - v->clickedAt.y) < 4 && now - v->clicked < std::chrono::milliseconds(450);
            v->clicks = near ? v->clicks + 1 : 1;
            v->clicked = now;
            v->clickedAt = e.at;
            e.clicks = v->clicks;
            v->buttonDown = true;
            v->send(e);
            redraw = true;
            break;
        }
        case eAE_MouseUp: v->buttonDown = false; v->send(mouse(T::mouseUp)); redraw = true; break;
        case eAE_Cursor: v->send(mouse(T::mouseMove)); setCursor(v->editor->cursor()); break;
        case eAE_MouseWheel: { ui::Input e = mouse(T::wheel); (e.modifiers & ui::shift ? e.dx : e.dy) = PA_GetMouseWheelIncrement(p) * 30.0; v->send(e); redraw = true; break; }
        case eAE_KeyDown: case eAE_AutoKey: keyDown(p, *v); redraw = true; break;
        case eAE_Select: v->send(ui::Input{T::focusIn}); redraw = true; break;
        case eAE_Deselect:
            if (v->input->ownsFocus()) break;                                    // our own input view took the focus
            v->send(ui::Input{T::focusOut});
            redraw = true;
            break;
        case eAE_UndoCommand: case eAE_RedoCommand: case eAE_CutCommand: case eAE_CopyCommand: case eAE_PasteCommand:
        case eAE_ClearCommand: case eAE_SelectAllCommand: editCommand(*v, event); redraw = true; break;
        case eAE_UpdateEditCommands: {
            std::lock_guard g(v->area->mutex);
            auto on = [&](std::int32_t c) { return char(menuState(*v->area, c).enabled); };
            PA_UpdateEditMenu(on(2001), on(detail::kRedo), on(2003), on(2004), on(2005), on(2006), on(2009));
            break;
        }
        case eAE_LoadRecord: if (!v->fullWindow) loadRecord(*v); redraw = true; break;
        case eAE_SaveRecord: if (!v->fullWindow) saveRecord(*v); break;
        case eAE_EndExecutionCycle: bindIn(host(), v->area); break;
        case eAE_Idle: break;
        default: PA_DontTakeEvent(p); return;
    }
    if (v->buttonDown && event != eAE_MouseDown && !mouseButtonDown()) {          // 4D does not always send the mouse up
        v->buttonDown = false;
        ui::Input up{T::mouseUp};
        up.at = v->at;
        v->send(up);
        redraw = true;
    }
    syncTextInput(*v);
    work(p, v);
    { std::lock_guard g(gViews); if (!views.count(v->ref)) return; }             // closed by a method
    if (redraw || v->editor->wantsFrame()) PA_RequestRedraw(p);
}

std::optional<Rect> areaRect(AreaId id) {
    std::lock_guard g(gViews);
    for (std::int32_t key : {-1000 - id, id}) if (auto i = views.find(key); i != views.end()) return i->second->rect;
    return {};
}

void SdkHost::openFullWindow(const std::shared_ptr<Area>& area) {
    if (!area || !cooperative()) throw detail::Fail{Err::disabled};
    if (gFull.dialog) {                                                           // the command also returns to the form
        if (gFull.area != area->id || gFull.process != process()) throw detail::Fail{Err::disabled};
        PA_Dial4DCancelValidate(gFull.dialog, 0);
        return;
    }
    if (!areaRect(area->id)) throw detail::Fail{Err::disabled};                   // offscreen
    std::u16string form = u"draw_window", title = toUtf16(area->name.empty() ? "4D Draw" : area->name);
    gFull = {area, nullptr, area->id, process()};
    PA_Dial4D d = PA_OpenDialog(PA_NewDialog(), unichars(form), unichars(title), 1);
    gFull.opening.reset();
    if (tracing()) std::fprintf(stderr, "DR full window %p error %d\n", static_cast<void*>(d), int(PA_GetLastError()));
    if (!d) { gFull = {}; throw detail::Fail{Err::disabled}; }
    gFull.dialog = d;
    PA_Unichar variable[256] = {};
    while (PA_ModalDialog(d, variable) == 0) {}
    PA_CloseDialog(d);
    gFull = {};
}

void stop() {
    { std::lock_guard g(gViews); views.clear(); }
    Registry::shared().clear();
}

}  // namespace dr::plugin
