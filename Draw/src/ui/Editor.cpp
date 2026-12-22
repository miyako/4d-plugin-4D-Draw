// The editor: input and interaction. Every edit goes through the core.
#include "EditorImpl.h"
#include "../core/Route.h"
#include "imgui.h"
#include "ImGuiSkia.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace dr::ui {

using namespace detail;

// ---- public interface -------------------------------------------------------------------------------------

Editor::Editor(std::shared_ptr<Area> a) : impl_(std::make_unique<EditorImpl>(std::move(a))) {}
Editor::~Editor() = default;
#define LOCK std::lock_guard g(impl_->area->mutex)
void Editor::setViewport(double w, double h, double s) {
    LOCK;
    auto& i = *impl_;
    if (w != i.width || h != i.height || s != i.scale) i.frames = std::max(i.frames, 2);
    bool first = i.width <= 0;
    i.width = std::max(1.0, w);
    i.height = std::max(1.0, h);
    i.scale = s > 0 ? s : 1;
    i.layoutChrome();
    // The first view shows the top left of the page with a margin; later the user decides.
    if (first && i.area->scroll == Point{-54, -54}) scrollTo(*i.area, {-12, -12}); else scrollTo(*i.area, i.area->scroll);
}
void Editor::setDark(bool d) { LOCK; if (impl_->dark != d) { impl_->dark = d; impl_->frames = std::max(impl_->frames, 2); } }
void Editor::setLanguage(const std::string& l) { LOCK; if (impl_->hostLanguage != l) { impl_->hostLanguage = l; impl_->frames = std::max(impl_->frames, 2); } }
bool Editor::handle(const Input& e) { LOCK; return impl_->handleInput(e); }
bool Editor::render(void* p, int w, int h, std::size_t row) { LOCK; return impl_->render(p, w, h, row); }
bool Editor::wantsFrame() const {
    LOCK;
    const auto& i = *impl_;
    if (i.frames > 0 || i.area->redraws != i.shownRedraws) return true;
    if (!i.message.empty() && std::chrono::steady_clock::now() > i.messageUntil) return true;
    return i.area->updating && (i.area->document.revision() != i.shownRevision || i.viewKey() != i.shownView || i.area->panel);
}
bool Editor::editingText() const { LOCK; return impl_->area->edit.has_value(); }
std::optional<Rect> Editor::caret() const { LOCK; return impl_->caretRect(); }
std::string Editor::cursor() const { LOCK; return impl_->cursorName; }
bool Editor::openPanel(std::int32_t code) { LOCK; if (!isPanelCode(code) && code != 1001) return false; impl_->openPanel(code); return true; }
std::vector<std::int32_t> Editor::takeMenuCommands() { LOCK; return std::exchange(impl_->commands, {}); }
std::vector<std::function<Err(Host&)>> Editor::takeCalls() { LOCK; return std::exchange(impl_->calls, {}); }
void Editor::report(Err e) { if (e == Err::ok || e == Err::cancelled) return; LOCK; impl_->say(e); }
bool Editor::typing() const { LOCK; return impl_->area->edit.has_value() || impl_->panel || impl_->menuOpen; }
bool Editor::usesKeyboard() const { LOCK; return impl_->panel || impl_->menuOpen; }
#undef LOCK

// ---- set-up ----------------------------------------------------------------------------------------------------

EditorImpl::EditorImpl(std::shared_ptr<Area> a) : area(std::move(a)) {
    ImGuiContext* previous = ImGui::GetCurrentContext();
    imgui = ImGui::CreateContext();
    ImGui::SetCurrentContext(imgui);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.BackendRendererName = "4d-draw-skia";
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
#if defined(__APPLE__)
    io.ConfigMacOSXBehaviors = true;
#endif
    loadPlatformFont(13);
    ImGui::SetCurrentContext(previous);
}
EditorImpl::~EditorImpl() {
    closePdf();
    ImGuiContext* previous = ImGui::GetCurrentContext();
    ImGui::DestroyContext(imgui);
    if (previous != imgui) ImGui::SetCurrentContext(previous);
}
bool EditorImpl::button() const { return area->kind == Area::Kind::form && area->buttonAllowed && (width < 300 || height < 150); }
void EditorImpl::layoutChrome() {
    double x = 0, y = 0, r = width, b = height;
    menuBar = tools = status = rulerH = rulerV = barH = barV = {};
    if (!button()) {
        if (shows(5)) { menuBar = {0, 0, width, 23}; y = 23; }
        if (shows(4)) { status = {0, b - 20, width, 20}; b -= 20; }
        if (shows(6)) {
            int perColumn = std::max(1, int((b - y - 4) / 28)), columns = (kToolCount + perColumn - 1) / perColumn;
            tools = {0, y, columns * 28.0 + 4, b - y};
            x = tools.width;
        }
        if (shows(7)) { r -= 14; b -= 14; }
        if (shows(1)) {
            rulerH = {x + 18, y, r - x - 18, 18};
            rulerV = {x, y + 18, 18, b - y - 18};
            x += 18;
            y += 18;
        }
        if (shows(7)) { barV = {r, y, 14, b - y}; barH = {x, b, r - x, 14}; }
    }
    canvas = {x, y, std::max(1.0, r - x), std::max(1.0, b - y)};
    area->canvas = {canvas.x, canvas.y};
    area->viewWidth = canvas.width;
    area->viewHeight = canvas.height;
}
Point EditorImpl::snap(Point p) const {
    const Settings& s = area->document.state().settings;
    if (!s.ruler.snap) return p;
    double g = gridStep(s);
    return {s.origin.x + std::round((p.x - s.origin.x) / g) * g, s.origin.y + std::round((p.y - s.origin.y) / g) * g};
}
void EditorImpl::say(Err e) {
    message = area->options.language == "auto" ? tr(hostLanguage, ("error." + std::to_string(int(e))).c_str()) : t(("error." + std::to_string(int(e))).c_str());
    if (message.rfind("error.", 0) == 0) message = errorMessage(e);
    messageUntil = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    frames = std::max(frames, 1);
}
void EditorImpl::queue(std::int32_t code) {
    if (code != kRedo && !(code >= 1 && code <= kToolCount) && !available(code)) return;
    const Document& d = area->document;
    if (code == 1001 && d.modified() && d.state().settings.preferences.confirm && !d.state().objects.empty()) { openPanel(1001); return; }
    if (code == 2001 || code == kRedo) endText();
    commands.push_back(code);
}

// ---- selection --------------------------------------------------------------------------------------------------

void EditorImpl::select(Ids ids) {
    Ids now = area->document.selection();
    Ids a = now, b = ids;
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    if (a == b) return;
    area->document.select(std::move(ids));
    event(1024);
}
ObjectPtr EditorImpl::hit(Point p, bool background) const {
    const auto& v = area->document.state().objects;
    double tolerance = 3 / k();
    for (std::size_t i = v.size(); i-- > 0;) if ((background || !v[i]->background) && hitTest(*v[i], p, tolerance) && visible(area->document, *v[i])) return v[i];
    return nullptr;
}
EditorImpl::Port EditorImpl::portAt(Point p, ObjectId except) const {
    const auto& v = area->document.state().objects;
    double near = 9 / k();
    Port best;
    double least = near;
    // A label usually lies on the box that is meant: texts come second.
    for (bool texts : {false, true}) for (std::size_t i = v.size(); i-- > 0;) {
        const Object& o = *v[i];
        if ((o.type == ObjectType::text) != texts) continue;
        auto* s = std::get_if<Segment>(&o.shape);
        if (o.id == except || (s && s->connector)) continue;
        Rect b = boundary(o);
        if (p.x < b.x - near || p.y < b.y - near || p.x > b.right() + near || p.y > b.bottom() + near || !visible(area->document, o)) continue;
        auto ports = portPoints(o);
        for (std::size_t n = 0; n < ports.size(); ++n) if (double r = std::hypot(ports[n].x - p.x, ports[n].y - p.y); r < least) { least = r; best.object = v[i]; best.at.object = o.id; best.at.port = Attachment::Port(n + 1); }
        if (!best.object && (hitTest(o, p, 3 / k()) || (p.x >= b.x && p.y >= b.y && p.x <= b.right() && p.y <= b.bottom()))) { best.object = v[i]; best.at.object = o.id; best.at.port = Attachment::Port::automatic; return best; }
        if (best.object) return best;
    }
    return best;
}
// Sets the position of the middle part of an elbow to the nearest one possible.
void EditorImpl::bend(Object& o, Point p) const {
    auto& s = std::get<Segment>(o.shape);
    const Document& d = area->document;
    ObjectPtr a = s.connector->from.object ? d.find(s.connector->from.object) : nullptr, b = s.connector->to.object ? d.find(s.connector->to.object) : nullptr;
    Segment best = s;
    double least = 1e18;
    for (int i = 0; i <= 50; ++i) {
        Segment t = s;
        auto c = std::make_shared<Connector>(*s.connector);
        c->bend = i / 50.0;
        t.connector = std::move(c);
        route(t, a.get(), b.get());
        const auto& q = t.connector->points;
        if (q.size() < 4) continue;
        std::size_t m = q.size() / 2;
        double r = std::fabs(q[m].x - q[m - 1].x) < 1e-6 ? std::fabs(p.x - q[m].x) : std::fabs(p.y - q[m].y);
        if (r < least - 1e-9) { least = r; best = t; }
    }
    s = best;
    o.frame = pathBounds(segmentPath(s), {});
}
// The drag as a transaction on a copy: connectors move as they will when it ends.
void EditorImpl::follow() {
    following.clear();
    const Snapshot& now = area->document.state();
    if (preview.empty()) return;
    Document copy;
    copy.load(now);
    std::vector<ObjectPtr> before = copy.state().objects;
    copy.transact("", [&](Document& t) { for (const auto& [id, o] : preview) t.replace(id, o); return Err::ok; });
    const auto& after = copy.state().objects;
    for (std::size_t i = 0; i < after.size() && i < before.size(); ++i) if (after[i] != before[i] && !preview.count(after[i]->id)) following[after[i]->id] = after[i];
}
std::vector<Point> EditorImpl::handles(const Object& o) const {
    std::vector<Point> v;
    if (!o.handles) return v;
    Matrix m = placement(o);
    if (area->mode == Area::Mode::reshape) {
        if (auto* p = std::get_if<Polygon>(&o.shape)) { for (const Vertex& k : p->vertices) v.push_back(dr::apply(m, {k.x, k.y})); return v; }
        if (auto* a = std::get_if<Arc>(&o.shape)) {
            Point c = o.frame.center();
            for (double d : {a->start, a->start + a->length}) {
                double r = d * kPi / 180, x = std::cos(r) * o.frame.width / 2, y = -std::sin(r) * o.frame.height / 2;
                v.push_back(dr::apply(m, {c.x + (o.flipH ? -x : x), c.y + (o.flipV ? -y : y)}));
            }
            return v;
        }
    }
    if (auto* s = std::get_if<Segment>(&o.shape); s && (area->mode != Area::Mode::rotate || s->connector)) {
        v = {dr::apply(m, s->from), dr::apply(m, s->to)};
        if (s->connector && s->connector->route == Connector::Route::elbow && s->connector->points.size() >= 4) {      // the middle part
            const auto& q = s->connector->points;
            std::size_t n = q.size() / 2;
            v.push_back({(q[n - 1].x + q[n].x) / 2, (q[n - 1].y + q[n].y) / 2});
        }
        return v;
    }
    Rect f = o.frame;
    double x[] = {f.x, f.center().x, f.right()}, y[] = {f.y, f.center().y, f.bottom()};
    static const int at[8][2] = {{0, 0}, {1, 0}, {2, 0}, {2, 1}, {2, 2}, {1, 2}, {0, 2}, {0, 1}};
    for (auto& i : at) v.push_back(dr::apply(m, {x[i[0]], y[i[1]]}));
    return v;
}
EditorImpl::HandleHit EditorImpl::handleAt(Point view) const {
    const Document& d = area->document;
    const auto& sel = d.selection();
    if (sel.size() > 500 || !area->enterable) return {};
    for (std::size_t n = sel.size(); n-- > 0;) {
        ObjectPtr o = d.find(sel[n]);
        if (!o || o->hidden) continue;
        auto v = handles(*o);
        for (std::size_t i = v.size(); i-- > 0;) { Point p = toView(v[i]); if (std::fabs(p.x - view.x) <= 5 && std::fabs(p.y - view.y) <= 5) return {o->id, int(i)}; }
    }
    return {};
}
Rect EditorImpl::resized(const Object& o, int h, Point p, bool proportional) const {
    static const int at[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}};
    Rect f = o.frame;
    Point q = dr::apply(invert(placement(o)), o.rotation == 0 ? snap(p) : p);
    int hx = at[h][0], hy = at[h][1];
    double l = f.x, t = f.y, r = f.right(), b = f.bottom();
    const double least = 1;
    if (hx < 0) l = std::min(q.x, r - least);
    if (hx > 0) r = std::max(q.x, l + least);
    if (hy < 0) t = std::min(q.y, b - least);
    if (hy > 0) b = std::max(q.y, t + least);
    if (lockV && hx) { t = f.y; b = f.bottom(); }
    if (lockH && hy) { l = f.x; r = f.right(); }
    if (proportional && f.width > 0 && f.height > 0) {
        double s = hx && hy ? std::max((r - l) / f.width, (b - t) / f.height) : hx ? (r - l) / f.width : (b - t) / f.height;
        double w = f.width * s, k = f.height * s;
        if (hx < 0) l = r - w; else if (hx > 0) r = l + w; else { l = f.center().x - w / 2; r = l + w; }
        if (hy < 0) t = b - k; else if (hy > 0) b = t + k; else { t = f.center().y - k / 2; b = t + k; }
    }
    return {l, t, r - l, b - t};
}
Err EditorImpl::commit(const char* label, int lock) {
    if (preview.empty()) return Err::ok;
    auto p = std::exchange(preview, {});
    following.clear();
    Document& d = area->document;
    return d.transact(label, [&](Document& t) {
        bool any = false;
        for (auto& [id, o] : p) { if (!t.find(id) || locked(t, id, lock)) continue; any = true; if (Err e = t.replace(id, std::move(o)); e != Err::ok) return e; }
        return any ? Err::ok : Err::allLocked;
    });
}

// ---- input dispatch ------------------------------------------------------------------------------------------------

static bool inside(const Rect& r, Point p) { return p.x >= r.x && p.x < r.right() && p.y >= r.y && p.y < r.bottom(); }

bool EditorImpl::handleInput(const Input& e) {
    ImGuiContext* previous = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(imgui);
    struct Restore { ImGuiContext* c; ~Restore() { ImGui::SetCurrentContext(c); } } restore{previous};
    ImGuiIO& io = ImGui::GetIO();
    if (area->panel) openPanel(std::exchange(area->panel, 0));
    bool used = true, overlay = panel || menuOpen;
    modifiers = e.modifiers;
    layoutChrome();
    using T = Input::Type;
    if (e.type != T::mouseMove || overlay || inside(menuBar, e.at)) frames = std::max(frames, 3);
    // ImGui swaps Ctrl and Cmd itself on macOS.
#if defined(__APPLE__)
    io.AddKeyEvent(ImGuiMod_Super, e.modifiers & command);
    io.AddKeyEvent(ImGuiMod_Ctrl, e.modifiers & control);
#else
    io.AddKeyEvent(ImGuiMod_Ctrl, e.modifiers & command);
#endif
    io.AddKeyEvent(ImGuiMod_Shift, e.modifiers & shift);
    switch (e.type) {
        case T::mouseDown:
            io.AddMousePosEvent(float(e.at.x * scale), float(e.at.y * scale));
            io.AddMouseButtonEvent(0, true);
            if (!focused) { focused = true; io.AddFocusEvent(true); event(4); }
            if (button()) { drag = Drag::chrome; break; }
            if (overlay || inside(menuBar, e.at)) { drag = Drag::chrome; if (inside(menuBar, e.at)) endText(); }
            else mouseDown(e);
            break;
        case T::mouseMove:
            io.AddMousePosEvent(float(e.at.x * scale), float(e.at.y * scale));
            if (drag == Drag::none) {
                lastView = e.at;
                if (overlay || inside(menuBar, e.at) || button()) cursorName = "arrow"; else hover(e.at);
                if (area->tool == kToolCount || shows(1) || (shows(4) && area->document.selection().empty())) frames = std::max(frames, 1);
            } else if (drag != Drag::chrome) mouseMove(e);
            if (!points.empty()) frames = std::max(frames, 1);
            break;
        case T::mouseUp:
            io.AddMousePosEvent(float(e.at.x * scale), float(e.at.y * scale));
            io.AddMouseButtonEvent(0, false);
            if (button()) { if (drag == Drag::chrome) commands.push_back(1011); }
            else if (drag != Drag::none && drag != Drag::chrome) mouseUp(e);
            drag = Drag::none;
            break;
        case T::wheel:
            if (overlay) { io.AddMouseWheelEvent(float(e.dx / 40), float(e.dy / 40)); break; }
            if (button()) return false;
            if (e.modifiers & command) {                        // keeps the point under the pointer
                Point p = toDoc(e.at);
                double z = std::clamp(area->zoom * std::exp(e.dy / 200), 5.0, 6400.0);
                area->zoom = z;
                scrollTo(*area, {p.x - (e.at.x - canvas.x) / k(), p.y - (e.at.y - canvas.y) / k()});
            } else scrollTo(*area, {area->scroll.x - e.dx / k(), area->scroll.y - e.dy / k()});
            break;
        case T::text:
            if (overlay) {
                if (e.modifiers & command) {                    // field shortcuts reach ImGui as keys
                    static const std::pair<char16_t, ImGuiKey> keys[] = {{u'a', ImGuiKey_A}, {u'c', ImGuiKey_C}, {u'v', ImGuiKey_V}, {u'x', ImGuiKey_X}, {u'z', ImGuiKey_Z}};
                    for (auto [c, key] : keys) if (!e.text.empty() && e.text[0] == c) { io.AddKeyEvent(key, true); io.AddKeyEvent(key, false); }
                } else {
                    for (char32_t c : [&] { std::u32string s; for (std::size_t i = 0; i < e.text.size(); ++i) { char32_t c = e.text[i]; if (c >= 0xD800 && c < 0xDC00 && i + 1 < e.text.size()) c = 0x10000 + ((c - 0xD800) << 10) + (e.text[++i] - 0xDC00); s += c; } return s; }()) io.AddInputCharacter(c);
                    if (e.text == u" ") { io.AddKeyEvent(ImGuiKey_Space, true); io.AddKeyEvent(ImGuiKey_Space, false); }
                }
                break;
            }
            if (e.modifiers & command) { used = shortcut(e); break; }
            if (drag != Drag::none) {
                GlobalPreferences p = globalPreferences();
                std::string c = lower(toUtf8(e.text));
                if (c == lower(p.horizontal)) { lockH = !lockH; lockV = false; updateDrag(lastView); }
                else if (c == lower(p.vertical)) { lockV = !lockV; lockH = false; updateDrag(lastView); }
                break;
            }
            if (area->edit && area->enterable) { marked.clear(); insert(e.text, true); }
            else used = false;
            break;
        case T::marked:
            if (area->edit && area->enterable && !overlay) {
                if (marked.empty() && !e.text.empty() && area->edit->first != area->edit->last) insert(u"", true);   // the selection is replaced
                marked = e.text;
                markedCaret = std::clamp<std::int32_t>(e.caretInMarked, 0, std::int32_t(marked.size()));
            } else used = false;
            break;
        case T::key:
            if (overlay) {
                static const std::map<Key, ImGuiKey> keys{{Key::backspace, ImGuiKey_Backspace}, {Key::del, ImGuiKey_Delete}, {Key::left, ImGuiKey_LeftArrow}, {Key::right, ImGuiKey_RightArrow}, {Key::up, ImGuiKey_UpArrow}, {Key::down, ImGuiKey_DownArrow},
                    {Key::home, ImGuiKey_Home}, {Key::end, ImGuiKey_End}, {Key::pageUp, ImGuiKey_PageUp}, {Key::pageDown, ImGuiKey_PageDown}, {Key::enter, ImGuiKey_Enter}, {Key::escape, ImGuiKey_Escape}, {Key::tab, ImGuiKey_Tab}};
                if (auto i = keys.find(e.key); i != keys.end()) { io.AddKeyEvent(i->second, true); io.AddKeyEvent(i->second, false); }
                break;
            }
            used = keyDown(e);
            break;
        case T::focusIn:
            io.AddFocusEvent(true);
            if (!focused) event(4);
            focused = true;
            break;
        case T::focusOut:
            io.AddFocusEvent(false);
            cancelDrag();
            marked.clear();
            endText();
            if (focused) event(8);
            focused = false;
            break;
    }
    return used;
}
void EditorImpl::hover(Point v) {
    std::string c = "arrow";
    if (inside(canvas, v)) {
        Point p = toDoc(v);
        if (!area->enterable) c = "arrow";
        else if (area->tool == 2) c = "ibeam";
        else if (area->tool != 1) c = "cross";
        else if (auto h = handleAt(v); h.object) {
            auto o = area->document.find(h.object);
            if (area->mode == Area::Mode::rotate) c = "rotate";
            else if (area->mode == Area::Mode::reshape || o->type == ObjectType::line) c = "cross";
            else {
                static const char* names[] = {"resize-nwse", "resize-ns", "resize-nesw", "resize-ew"};
                int turn = int(std::lround(o->rotation / 45)) % 4;
                c = names[(h.index % 4 + 4 - turn) % 4];
            }
        } else if (auto* t = editedText(); t && editedObject() && hitTest(*editedObject(), p, 3 / k())) c = "ibeam";
        else if (hit(p)) c = "move";
    }
    cursorName = c;
}

// ---- mouse -------------------------------------------------------------------------------------------------------------

void EditorImpl::cancelDrag() {
    if (drag == Drag::chrome || drag == Drag::none) return;
    preview.clear();
    following.clear();
    ghost.reset();
    if (drag == Drag::freehand) points.clear();
    drag = Drag::none;
    lockH = lockV = false;
}
void EditorImpl::mouseDown(const Input& e) {
    startView = lastView = e.at;
    start = last = toDoc(e.at);
    moved = lockH = lockV = false;
    pressed = 0;
    preview.clear();
    ghost.reset();
    if (inside(tools, e.at)) {
        int perColumn = std::max(1, int((tools.height - 4) / 28)), i = int((e.at.x - tools.x - 2) / 28) * perColumn + int((e.at.y - tools.y - 2) / 28);
        drag = Drag::chrome;
        if (i < 0 || i >= kToolCount || !available(i + 1)) return;
        toolKept = e.clicks >= 2;
        endText();
        points.clear();
        commands.push_back(i + 1);
        return;
    }
    if (inside(barV, e.at)) { drag = Drag::barV; barStart = area->scroll.y; mouseMove(e); return; }
    if (inside(barH, e.at)) { drag = Drag::barH; barStart = area->scroll.x; mouseMove(e); return; }
    if (!inside(canvas, e.at)) { drag = Drag::chrome; return; }
    area->lastClick = start;
    Document& d = area->document;
    if (e.clicks == 2) event(2048);
    if (e.modifiers & command) event(64);
    int tool = area->enterable ? area->tool : 1;

    if (tool == 8) {                                            // polygon: a click adds a vertex
        endText();
        Point p = snap(start);
        if (!points.empty()) {
            Point a = toView({points.front().x, points.front().y});
            if (points.size() >= 3 && std::hypot(a.x - e.at.x, a.y - e.at.y) <= 6) { finishPolygon(true); drag = Drag::chrome; return; }
            if (e.clicks >= 2) { finishPolygon(false); drag = Drag::chrome; return; }
            if (e.modifiers & shift) { double dx = p.x - points.back().x, dy = p.y - points.back().y, r = std::round(std::atan2(dy, dx) / (kPi / 4)) * kPi / 4, l = std::hypot(dx, dy); p = {points.back().x + std::cos(r) * l, points.back().y + std::sin(r) * l}; }
        }
        points.push_back({p.x, p.y, false});
        drag = Drag::chrome;
        return;
    }
    if (tool == 9) { endText(); points = {{start.x, start.y, false}}; drag = Drag::freehand; return; }

    // A click inside the text being edited, or on another text with the text tool.
    if (auto o = editedObject(); o && hitTest(*o, start, 3 / k())) {
        std::int32_t i = textIndex(start);
        const Text& t = std::get<Text>(o->shape);
        if (e.clicks == 1) setCaret(i, e.modifiers & shift);
        else {                                                  // a word, then everything
            std::int32_t a = 0, b = std::int32_t(t.content.size());
            if (e.clicks == 2) {
                auto word = [&](std::int32_t n) { char16_t c = t.content[std::size_t(n)]; return c == u'_' || c >= 0x80 ? c != 0x3000 && c != 0x3001 && c != 0x3002 : (c >= u'0' && c <= u'9') || (c >= u'A' && c <= u'Z') || (c >= u'a' && c <= u'z'); };
                a = b = std::min(i, b);
                while (a > 0 && word(a - 1)) --a;
                while (b < std::int32_t(t.content.size()) && word(b)) ++b;
                if (a == b && b < std::int32_t(t.content.size())) ++b;
            }
            Displayed s = shown(d, t);
            clusterRange(s, t, a, b);
            area->edit->first = anchor = a;
            area->edit->last = b;
            area->typing.reset();
        }
        drag = Drag::text;
        return;
    }
    if (tool == 2) {
        endText();
        if (auto o = hit(start); o && o->type == ObjectType::text) {
            if (e.clicks == 1) { beginText(o->id, start); drag = Drag::text; }
            return;
        }
        drag = Drag::create;
        return;
    }
    endText();
    if (tool == kToolCount) { drag = Drag::create; return; }
    if (tool >= 3 && tool <= 7) { start = last = snap(start); drag = Drag::create; return; }

    // The pointer.
    if (auto h = handleAt(e.at); h.object && !(e.modifiers & command && area->mode == Area::Mode::select)) {
        Object o = object(d, h.object);
        target = h.object;
        handle = h.index;
        if (area->mode == Area::Mode::rotate) { drag = Drag::rotate; Point c = o.frame.center(); angle = std::atan2(-(start.y - c.y), start.x - c.x) * 180 / kPi; return; }
        if (area->mode == Area::Mode::reshape && o.type == ObjectType::polygon) {
            if ((e.modifiers & command) && (e.modifiers & option)) {   // removes the vertex
                auto v = std::get<Polygon>(o.shape).vertices;
                drag = Drag::chrome;
                if (v[std::size_t(handle)].control) return;
                std::size_t a = std::size_t(handle), b = a + 1;        // with the curve that leads to it
                while (a > 0 && v[a - 1].control) --a;
                if (a == 0) while (b < v.size() && v[b].control) ++b;
                v.erase(v.begin() + std::ptrdiff_t(a), v.begin() + std::ptrdiff_t(b));
                if (!validVertices(v, std::get<Polygon>(o.shape).closed)) return;
                setVertices(o, std::move(v));
                preview[target] = std::move(o);
                Err r = commit("Reshape", 25);
                apply(r);
                if (r == Err::ok) event(4096);
                return;
            }
            drag = Drag::vertex;
            return;
        }
        if (area->mode == Area::Mode::reshape && o.type == ObjectType::arc) { drag = handle ? Drag::arcEnd : Drag::arcStart; return; }
        if (area->mode == Area::Mode::reshape && o.type != ObjectType::line) return;
        drag = Drag::resize;
        return;
    }
    ObjectPtr o = hit(start);
    if (!o) {
        if (!(e.modifiers & shift)) { if (e.clicks == 1) select({}); area->mode = area->mode == Area::Mode::select ? area->mode : Area::Mode::select; }
        drag = e.modifiers & option ? Drag::crossing : Drag::marquee;
        return;
    }
    Ids sel = d.selection();
    bool in = std::find(sel.begin(), sel.end(), o->id) != sel.end();
    if (e.clicks == 2 && !(e.modifiers & (shift | command))) {
        if (!in) select({o->id});
        drag = Drag::chrome;
        if (area->enterable && available(4018)) queue(4018);
        return;
    }
    if (area->mode == Area::Mode::reshape && (e.modifiers & command) && in && o->type == ObjectType::polygon) {   // adds a vertex on the nearest straight side
        drag = Drag::chrome;
        Object n = *o;
        auto v = std::get<Polygon>(n.shape).vertices;
        bool closed = std::get<Polygon>(n.shape).closed;
        Point p = dr::apply(invert(placement(n)), start);
        double best = 1e18;
        std::size_t at = 0;
        for (std::size_t i = 0; i < v.size(); ++i) {
            std::size_t j = i + 1;
            if (j == v.size()) { if (!closed) break; j = 0; }
            if (v[i].control || v[j].control) continue;
            double dx = v[j].x - v[i].x, dy = v[j].y - v[i].y, l = dx * dx + dy * dy, u = l > 0 ? std::clamp(((p.x - v[i].x) * dx + (p.y - v[i].y) * dy) / l, 0.0, 1.0) : 0;
            double q = std::hypot(v[i].x + u * dx - p.x, v[i].y + u * dy - p.y);
            if (q < best) { best = q; at = i + 1; }
        }
        if (at) { v.insert(v.begin() + std::ptrdiff_t(at), {p.x, p.y, false}); setVertices(n, std::move(v)); preview[n.id] = std::move(n); Err r = commit("Reshape", 25); apply(r); if (r == Err::ok) event(4096); }
        return;
    }
    if (locked(d, o->id, 7)) {      // can't be dragged, such as a plan under the drawing: a drag selects what is on it
        pressed = o->id;                    // and a click selects it, when the button goes up
        drag = e.modifiers & option ? Drag::crossing : Drag::marquee;
        return;
    }
    if (e.modifiers & shift) {
        if (in) std::erase(sel, o->id); else sel.push_back(o->id);
        select(sel);
        in = !in;
    } else if (!in) { select({o->id}); in = true; }
    drag = in && area->enterable ? Drag::move : Drag::chrome;
}

void EditorImpl::mouseMove(const Input& e) {
    if (std::hypot(e.at.x - startView.x, e.at.y - startView.y) > 3) moved = true;
    lastView = e.at;
    const Settings& s = area->document.state().settings;
    if (s.preferences.autoScroll && !inside(canvas, e.at) && drag != Drag::barH && drag != Drag::barV) {
        double dx = e.at.x < canvas.x ? e.at.x - canvas.x : e.at.x > canvas.right() ? e.at.x - canvas.right() : 0, dy = e.at.y < canvas.y ? e.at.y - canvas.y : e.at.y > canvas.bottom() ? e.at.y - canvas.bottom() : 0;
        scrollTo(*area, {area->scroll.x + std::clamp(dx, -40.0, 40.0) / k(), area->scroll.y + std::clamp(dy, -40.0, 40.0) / k()});
    }
    updateDrag(e.at);
}
static Point diagonal(Point a, Point b) {                       // to the nearest multiple of 45 degrees
    double dx = b.x - a.x, dy = b.y - a.y, r = std::round(std::atan2(dy, dx) / (kPi / 4)) * kPi / 4, l = dx * std::cos(r) + dy * std::sin(r);
    return {a.x + std::cos(r) * l, a.y + std::sin(r) * l};
}
void EditorImpl::updateDrag(Point v) {
    frames = std::max(frames, 1);
    last = toDoc(v);
    Document& d = area->document;
    const Settings& s = d.state().settings;
    switch (drag) {
        case Drag::barV: { double from = -s.page.top - 18, total = s.height + s.page.top + s.page.bottom + 36, vis = canvas.height / k(); scrollTo(*area, {area->scroll.x, from + (v.y - barV.y) / std::max(1.0, barV.height) * total - vis / 2}); return; }
        case Drag::barH: { double from = -s.page.left - 18, total = s.width + s.page.left + s.page.right + 36, vis = canvas.width / k(); scrollTo(*area, {from + (v.x - barH.x) / std::max(1.0, barH.width) * total - vis / 2, area->scroll.y}); return; }
        case Drag::text: { std::int32_t i = textIndex(last); if (moved) setCaret(i, true); return; }
        case Drag::freehand: if (std::hypot(last.x - points.back().x, last.y - points.back().y) * k() >= 1.5) points.push_back({last.x, last.y, false}); return;
        case Drag::marquee: case Drag::crossing: case Drag::none: case Drag::chrome: return;
        default: break;
    }
    if (!moved) return;
    if (drag == Drag::create && area->tool == kToolCount) {
        Port from = portAt(start), to = portAt(last, from.at.object);
        Object o;
        o.type = ObjectType::line;
        Segment g{{}, from.object ? start : snap(start), to.object ? last : snap(last), {}};
        auto c = std::make_shared<Connector>();
        c->route = connectorRoute;
        c->from = from.at;
        c->to = to.at;
        g.connector = std::move(c);
        route(g, from.object.get(), to.object.get());
        o.shape = std::move(g);
        applyDefaults(s.defaults, o);
        auto& n = std::get<Segment>(o.shape);
        if (n.endmarks.at == EndmarkAt::none) n.endmarks = {EndmarkKind::arrow, EndmarkAt::end};
        o.frame = pathBounds(segmentPath(n), {});
        ghost = std::move(o);
        return;
    }
    if (drag == Drag::create) {
        Point a = start, b = snap(last);
        if (area->tool == 3) { if (modifiers & shift) b = diagonal(a, b); }
        else if (modifiers & shift && area->tool != 2) { double k1 = std::max(std::fabs(b.x - a.x), std::fabs(b.y - a.y)); b = {a.x + std::copysign(k1, b.x - a.x), a.y + std::copysign(k1, b.y - a.y)}; }
        if (lockH) b.x = a.x;
        if (lockV) b.y = a.y;
        if (s.drawFromCenter && area->tool != 2) a = {2 * a.x - b.x, 2 * a.y - b.y};
        Object o;
        o.frame = {std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(b.x - a.x), std::fabs(b.y - a.y)};
        switch (area->tool) {
            case 3: o.type = ObjectType::line; o.shape = Segment{{}, a, b, {}}; break;
            case 4: o.type = ObjectType::rectangle; o.shape = Rectangle{}; break;
            case 5: o.type = ObjectType::rectangle; o.shape = Rectangle{{}, {}, s.defaults.cornerRadius}; break;
            case 6: o.type = ObjectType::oval; o.shape = Oval{}; break;
            case 7: {                                            // a quarter of an oval between the two points
                bool right = b.x >= a.x, down = b.y >= a.y;
                double w = std::fabs(b.x - a.x), h = std::fabs(b.y - a.y);
                o.type = ObjectType::arc;
                o.frame = {right ? a.x - w : a.x - w, down ? b.y - h : b.y - h, 2 * w, 2 * h};
                o.frame = {a.x - w, b.y - h, 2 * w, 2 * h};
                o.shape = Arc{{}, {}, right ? (down ? 0.0 : 270.0) : (down ? 90.0 : 180.0), 90};
                break;
            }
            default: o.type = ObjectType::text; o.shape = Text{}; break;
        }
        applyDefaults(s.defaults, o);
        ghost = std::move(o);
        return;
    }
    preview.clear();
    if (drag == Drag::move) {
        Rect u = unionBounds(d, d.selection());
        double dx = last.x - start.x, dy = last.y - start.y;
        if (modifiers & shift) { Point p = diagonal({0, 0}, {dx, dy}); dx = p.x; dy = p.y; }
        if (lockH) dx = 0;
        if (lockV) dy = 0;
        Point p = snap({u.x + dx, u.y + dy});
        if (dx != 0) dx = p.x - u.x;
        if (dy != 0) dy = p.y - u.y;
        for (ObjectId id : d.selection()) { if (locked(d, id, 7)) continue; Object o = object(d, id); translate(o, dx, dy); preview[id] = std::move(o); }
        spare = preview.empty();
        follow();
        return;
    }
    ObjectPtr p = d.find(target);
    if (!p) { cancelDrag(); return; }
    Object o = *p;
    if (drag == Drag::resize) {
        if (auto* g = std::get_if<Segment>(&o.shape); g && g->connector) {
            if (handle == 2) bend(o, last);
            else {
                auto c = std::make_shared<Connector>(*g->connector);
                ObjectId other = (handle ? c->from : c->to).object;
                Port at = portAt(last, other);
                at.at.gap = (handle ? c->to : c->from).gap;
                if (!at.object) at.at = {};
                (handle ? c->to : c->from) = at.at;
                (handle ? g->to : g->from) = at.object ? last : snap(last);
                g->connector = std::move(c);
                ObjectPtr far = other ? d.find(other) : nullptr;
                route(*g, handle ? far.get() : at.object.get(), handle ? at.object.get() : far.get());
                o.frame = pathBounds(segmentPath(*g), {});
            }
            auto c = std::make_shared<Connector>(*g->connector);
            c->stale = true;                                    // the commit routes it again and keeps what it is attached to
            g->connector = std::move(c);
        } else if (g) {
            Matrix m = invert(placement(o));
            Point q = snap(last), a = g->from, b = g->to, fixed = dr::apply(placement(o), handle ? a : b);
            if (modifiers & shift) q = diagonal(fixed, q);
            if (lockH) q.x = dr::apply(placement(o), handle ? b : a).x;
            if (lockV) q.y = dr::apply(placement(o), handle ? b : a).y;
            (handle ? b : a) = dr::apply(m, q);
            setEndpoints(o, a, b);
        } else {
            setFrame(o, resized(o, handle, last, modifiers & shift));
            layout(o, s.showValues);
        }
    } else if (drag == Drag::rotate) {
        Point c = o.frame.center();
        double now = std::atan2(-(last.y - c.y), last.x - c.x) * 180 / kPi, by = now - angle, to = std::round(o.rotation + by);
        if (modifiers & shift) to = std::round(to / 15) * 15;
        rotateBy(o, to - o.rotation);
    } else if (drag == Drag::vertex) {
        auto v = std::get<Polygon>(o.shape).vertices;
        Point q = dr::apply(invert(placement(o)), snap(last));
        std::size_t i = std::size_t(handle);
        double dx = q.x - v[i].x, dy = q.y - v[i].y;
        if (lockH) dx = 0;
        if (lockV) dy = 0;
        v[i].x += dx;
        v[i].y += dy;
        if (!v[i].control) for (std::size_t n : {i - 1, i + 1}) if (n < v.size() && v[n].control) { v[n].x += dx; v[n].y += dy; }     // curves keep their shape at the vertex
        setVertices(o, std::move(v));
    } else if (drag == Drag::arcStart || drag == Drag::arcEnd) {
        Arc& a = std::get<Arc>(o.shape);
        Point q = dr::apply(invert(placement(o)), last), c = o.frame.center();
        double x = (q.x - c.x) / std::max(1e-6, o.frame.width), y = (c.y - q.y) / std::max(1e-6, o.frame.height);
        if (o.flipH) x = -x;
        if (o.flipV) y = -y;
        double r = std::round(normalizeAngle(std::atan2(y, x) * 180 / kPi));
        if (modifiers & shift) r = std::round(r / 15) * 15;
        double end = a.start + a.length;
        if (drag == Drag::arcStart) { a.length = normalizeAngle(end - r); a.start = std::fmod(r, 360); } else a.length = normalizeAngle(r - a.start);
        if (a.length < 1) a.length = 1;
        if (a.length > 359) a.length = 359;
    }
    preview[target] = std::move(o);
    follow();
}
void EditorImpl::createObject(Object o) {
    Document& d = area->document;
    ObjectId id = 0;
    Err e = d.transact("Draw", [&](Document& t) { if (t.state().objects.size() >= kMaxObjects) return Err::tooManyObjects; id = t.add(std::move(o)); t.select({id}); return Err::ok; });
    apply(e);
    if (e == Err::ok) { event(16); event(1024); }
    if (!toolKept) area->tool = 1;
}
void EditorImpl::finishPolygon(bool closed) {
    auto v = std::exchange(points, {});
    v.erase(std::unique(v.begin(), v.end(), [](const Vertex& a, const Vertex& b) { return a.x == b.x && a.y == b.y; }), v.end());
    if (v.size() < 3) { if (v.size() == 2) { Object o; o.type = ObjectType::line; o.frame = vertexBounds(v); o.shape = Segment{{}, {v[0].x, v[0].y}, {v[1].x, v[1].y}, {}}; applyDefaults(area->document.state().settings.defaults, o); createObject(std::move(o)); } return; }
    Object o;
    o.type = ObjectType::polygon;
    o.frame = vertexBounds(v);
    o.shape = Polygon{{}, {}, std::move(v), closed, false};
    applyDefaults(area->document.state().settings.defaults, o);
    createObject(std::move(o));
}
// Douglas-Peucker: a freehand line keeps its shape with far fewer vertices.
static void simplify(const std::vector<Vertex>& v, std::size_t a, std::size_t b, double tolerance, std::vector<bool>& keep) {
    std::vector<std::pair<std::size_t, std::size_t>> stack{{a, b}};
    while (!stack.empty()) {
        auto [i, j] = stack.back();
        stack.pop_back();
        double best = tolerance, dx = v[j].x - v[i].x, dy = v[j].y - v[i].y, l = std::hypot(dx, dy);
        std::size_t at = 0;
        for (std::size_t n = i + 1; n < j; ++n) {
            double q = l > 0 ? std::fabs((v[n].x - v[i].x) * dy - (v[n].y - v[i].y) * dx) / l : std::hypot(v[n].x - v[i].x, v[n].y - v[i].y);
            if (q > best) { best = q; at = n; }
        }
        if (at) { keep[at] = true; stack.push_back({i, at}); stack.push_back({at, j}); }
    }
}
void EditorImpl::mouseUp(const Input& e) {
    if (e.at.x != lastView.x || e.at.y != lastView.y) mouseMove(e);
    Drag was = std::exchange(drag, Drag::none);
    Document& d = area->document;
    const Settings& s = d.state().settings;
    auto finish = [&](const char* label, int lock, std::int32_t code) {
        if (!moved) { preview.clear(); return; }
        if (preview.empty()) { if (spare && s.preferences.lockAlerts) say(Err::allLocked); spare = false; return; }
        Err r = commit(label, lock);
        if (r == Err::ok) event(code); else if (r != Err::allLocked || s.preferences.lockAlerts) say(r);
    };
    switch (was) {
        case Drag::move: finish("Move", 7, 128); break;
        case Drag::resize: finish("Resize", 5, 256); break;
        case Drag::rotate: finish("Rotate", 11, 512); break;
        case Drag::vertex: case Drag::arcStart: case Drag::arcEnd: finish("Reshape", 25, 4096); break;
        case Drag::create:
            if (area->tool == 2) {
                Object o;
                o.type = ObjectType::text;
                o.shape = Text{};
                applyDefaults(s.defaults, o);
                Text& k = std::get<Text>(o.shape);
                bool drawn = ghost && ghost->frame.width > 8;
                o.frame = drawn ? ghost->frame : Rect{start.x, start.y, std::clamp(s.width - start.x, 36.0, 216.0), 0};
                if (!drawn) k.fixedFrame = false;
                layout(o, false);
                if (!drawn) o.frame.y = std::max(0.0, start.y - o.frame.height / 2);
                ghost.reset();
                ObjectId id = 0;
                typingLabel = "Text " + std::to_string(d.state().nextId);
                Err r = d.transactMerging(typingLabel, [&](Document& t) { id = t.add(std::move(o)); return Err::ok; });
                apply(r);
                if (r != Err::ok) break;
                newText = true;
                select({id});
                std::string label = typingLabel;
                beginText(id, {});
                typingLabel = label;
                newText = true;
                if (!toolKept) area->tool = 1;
            } else if (ghost && area->tool == kToolCount) {
                Object o = std::move(*ghost);
                ghost.reset();
                if (moved) createObject(std::move(o));
            } else if (ghost && (ghost->frame.width > 0 || ghost->frame.height > 0)) {
                Object o = std::move(*ghost);
                ghost.reset();
                if (o.type == ObjectType::line || (o.frame.width > 0 && o.frame.height > 0)) createObject(std::move(o));
            } else if (!toolKept) { area->tool = 1; select({}); }
            ghost.reset();
            break;
        case Drag::freehand: {
            auto v = std::exchange(points, {});
            if (v.size() < 3) break;
            bool closed = std::hypot(v.front().x - v.back().x, v.front().y - v.back().y) * k() < 6;
            std::vector<bool> keep(v.size(), false);
            keep.front() = keep.back() = true;
            simplify(v, 0, v.size() - 1, 0.4 / k(), keep);
            std::vector<Vertex> w;
            for (std::size_t i = 0; i < v.size(); ++i) if (keep[i]) w.push_back(v[i]);
            if (closed && w.size() > 3) w.pop_back();
            points = std::move(w);
            finishPolygon(closed);
            break;
        }
        case Drag::marquee: case Drag::crossing: {
            ObjectId under = std::exchange(pressed, 0);
            if (!moved) {
                if (!under) break;
                Ids now = modifiers & shift ? d.selection() : Ids{};
                if (auto i = std::find(now.begin(), now.end(), under); i != now.end()) now.erase(i); else now.push_back(under);
                select(now);
                break;
            }
            Ids found;
            bool touched = (globalPreferences().selection == 2) != bool(modifiers & command);
            if (was == Drag::crossing) {
                Object line;                                    // every object the line crosses
                int steps = std::max(2, int(std::hypot(last.x - start.x, last.y - start.y) * k()));
                for (const auto& o : d.state().objects) {
                    if (o->background || !visible(d, *o)) continue;
                    for (int i = 0; i <= steps; ++i) if (hitTest(*o, {start.x + (last.x - start.x) * i / steps, start.y + (last.y - start.y) * i / steps}, 1 / k())) { found.push_back(o->id); break; }
                }
            } else {
                Rect r{std::min(start.x, last.x), std::min(start.y, last.y), std::fabs(last.x - start.x), std::fabs(last.y - start.y)};
                for (const auto& o : d.state().objects) if (!o->background && visible(d, *o) && (touched ? intersects(r, boundary(*o)) : contains(r, boundary(*o)))) found.push_back(o->id);
            }
            std::erase(found, under);
            if (modifiers & shift) {
                Ids now = d.selection();
                for (ObjectId id : found) if (auto i = std::find(now.begin(), now.end(), id); i != now.end()) now.erase(i); else now.push_back(id);
                found = now;
            }
            select(found);
            break;
        }
        default: break;
    }
    lockH = lockV = moved = false;
    hover(e.at);
}

// ---- keyboard ---------------------------------------------------------------------------------------------------------------

void EditorImpl::nudge(double dx, double dy, bool resize) {
    Document& d = area->document;
    if (d.selection().empty()) return;
    preview.clear();
    for (ObjectId id : d.selection()) {
        if (locked(d, id, resize ? 5 : 7)) continue;
        Object o = object(d, id);
        if (!resize) translate(o, dx, dy);
        else {
            Rect f = o.frame;
            if (f.width + dx < 1 && dx != 0) continue;
            if (f.height + dy < 1 && dy != 0) continue;
            f.width += dx;
            f.height += dy;
            setFrame(o, f);
            layout(o, d.state().settings.showValues);
        }
        preview[id] = std::move(o);
    }
    if (preview.empty()) { if (d.state().settings.preferences.lockAlerts) say(Err::allLocked); return; }
    Err e = commit(resize ? "Resize" : "Move", resize ? 5 : 7);
    apply(e);
    if (e == Err::ok) event(resize ? 256 : 128);
}
bool EditorImpl::keyDown(const Input& e) {
    if (button()) return false;
    if (area->edit && textKey(e)) return true;
    Document& d = area->document;
    if (e.key == Key::escape) {
        if (drag != Drag::none) cancelDrag();
        else if (!points.empty()) points.clear();
        else if (area->mode != Area::Mode::select) area->mode = Area::Mode::select;
        else if (area->tool != 1) { area->tool = 1; toolKept = false; }
        else if (!d.selection().empty()) select({});
        else if (shows(5)) openMenu = 2;                         // the menus from the keyboard
        else return false;
        return true;
    }
    if (e.key == Key::enter) {
        if (!points.empty()) { finishPolygon(e.modifiers & command); return true; }
        if (e.modifiers & command) { openMenu = 2; return true; }
        if (area->enterable && d.selection().size() == 1 && d.find(d.selection()[0])->type == ObjectType::text) { beginText(d.selection()[0], {}); return true; }
        return false;
    }
    if (!area->enterable) return false;
    if (e.key == Key::backspace || e.key == Key::del) {
        if (!points.empty()) { points.pop_back(); return true; }
        if (d.selection().empty()) return false;
        queue(2006);
        return true;
    }
    double dx = e.key == Key::left ? -1 : e.key == Key::right ? 1 : 0, dy = e.key == Key::up ? -1 : e.key == Key::down ? 1 : 0;
    if (dx != 0 || dy != 0) {
        if (d.selection().empty()) return false;
#if defined(__APPLE__)
        bool grid = e.modifiers & (control | shift);
#else
        bool grid = e.modifiers & shift;
#endif
        double step = grid ? gridStep(d.state().settings) : 1;
        nudge(dx * step, dy * step, e.modifiers & command);
        return true;
    }
    Rect v = visibleRect(*area);
    if (e.key == Key::pageUp || e.key == Key::pageDown) { scrollTo(*area, {v.x, v.y + (e.key == Key::pageUp ? -1 : 1) * v.height * 0.9}); return true; }
    if (e.key == Key::home) { scrollTo(*area, {-1e6, -1e6}); return true; }
    if (e.key == Key::end) { scrollTo(*area, {1e6, 1e6}); return true; }
    return false;
}
bool EditorImpl::shortcut(const Input& e) {
    if (e.text.empty()) return false;
    char16_t c = e.text[0];
    if (c >= u'A' && c <= u'Z') c = char16_t(c + 32);
    bool up = e.modifiers & shift;
    std::int32_t code = 0;
    switch (c) {
        case u'z': code = up ? kRedo : 2001; break;
        case u'y': code = kRedo; break;
        case u'x': code = 2003; break;
        case u'c': code = 2004; break;
        case u'v': code = 2005; break;
        case u'd': code = 2007; break;
        case u'a': code = 2009; break;
        case u'b': code = 10002; break;
        case u'i': code = 10003; break;
        case u'u': code = 10004; break;
        case u'g': code = up ? 5012 : 5011; break;
        case u's': code = up ? 1004 : 1003; break;
        case u'o': code = 1002; break;
        case u'n': code = 1001; break;
        case u'p': code = 1009; break;
        case u'+': case u'=': code = 6004; break;
        case u'-': code = 6003; break;
        case u'0': code = 6001; break;
        case u']': code = up ? 5001 : 5003; break;
        case u'[': code = up ? 5002 : 5004; break;
        default: return false;
    }
    queue(code);
    return true;
}

// ---- text --------------------------------------------------------------------------------------------------------------------------

ObjectPtr EditorImpl::editedObject() const { auto& e = area->edit; if (!e) return nullptr; auto o = area->document.find(e->object); return o && o->type == ObjectType::text ? o : nullptr; }
const Text* EditorImpl::editedText() const { auto o = editedObject(); return o ? &std::get<Text>(o->shape) : nullptr; }
void EditorImpl::beginText(ObjectId id, std::optional<Point> at) {
    Object o = object(area->document, id);
    if (o.rotation != 0 || o.flipH || o.flipV) { say(Err::rotatedText); return; }
    if (locked(area->document, id, 23)) { say(Err::editingLocked); return; }
    endText();
    std::int32_t n = std::int32_t(std::get<Text>(o.shape).content.size());
    area->edit = Area::Edit{id, at ? 0 : n, n};
    if (at) area->edit->first = area->edit->last = textIndex(*at);
    else area->edit->first = n;
    anchor = area->edit->first;
    area->typing.reset();
    typingLabel = "Typing " + std::to_string(id) + "/" + std::to_string(area->document.revision());
    newText = false;
    marked.clear();
    select({area->document.topLevel(id)});
}
void EditorImpl::endText() {
    marked.clear();
    if (!area->edit) return;
    auto o = editedObject();
    area->edit.reset();
    area->typing.reset();
    caretX.reset();
    Document& d = area->document;
    if (o && std::get<Text>(o->shape).content.empty() && d.topLevel(o->id) == o->id) {      // an empty text box leaves nothing behind
        ObjectId id = o->id;
        if (newText) d.transactMerging(typingLabel, [&](Document& t) { return t.remove(id); });
        else if (d.transact("Clear", [&](Document& t) { return t.remove(id); }) == Err::ok) event(32);
    } else if (newText) event(16);
    newText = false;
    d.breakTyping();
}
void EditorImpl::insert(std::u16string_view with, bool typed) {
    auto o = editedObject();
    if (!o) { area->edit.reset(); return; }
    Object n = *o;
    auto e = *area->edit;
    std::u16string s = plainText(with);
    replaceText(std::get<Text>(n.shape), e.first, e.last, s, area->typing);
    layout(n, area->document.state().settings.showValues);
    Document& d = area->document;
    auto fn = [&](Document& t) { return t.replace(n.id, std::move(n)); };
    if (!typed) d.breakTyping();
    Err r = typed ? d.transactMerging(typingLabel, fn) : d.transact("Text", fn);
    apply(r);
    if (r != Err::ok) return;
    area->edit->first = area->edit->last = anchor = e.first + std::int32_t(s.size());
    area->typing.reset();
    caretX.reset();
}
void EditorImpl::eraseText(bool forward, bool word) {
    const Text* t = editedText();
    if (!t) return;
    auto& e = *area->edit;
    if (e.first == e.last) {
        std::int32_t n = std::int32_t(t->content.size()), a = e.first, b = e.last;
        auto space = [&](std::int32_t i) { return t->content[std::size_t(i)] == u' '; };
        if (forward) { if (b >= n) return; ++b; if (word) while (b < n && !space(b)) ++b; }
        else { if (a <= 0) return; --a; if (word) { while (a > 0 && space(a)) --a; while (a > 0 && !space(a - 1)) --a; } }
        Displayed s = shown(area->document, *t);
        clusterRange(s, *t, a, b);
        e.first = a;
        e.last = b;
    }
    insert(u"", true);
}
std::int32_t EditorImpl::textIndex(Point p) const {
    auto o = editedObject();
    if (!o) return 0;
    const Text& t = std::get<Text>(o->shape);
    Displayed s = shown(area->document, t);
    return s.toContent(services().text().hit(s.text, o->frame.width, {p.x - o->frame.x, p.y - o->frame.y}).index, true);
}
void EditorImpl::setCaret(std::int32_t to, bool extend) {
    const Text* t = editedText();
    if (!t) return;
    to = std::clamp(to, 0, std::int32_t(t->content.size()));
    if (!extend) anchor = to;
    std::int32_t a = std::min(anchor, to), b = std::max(anchor, to);
    Displayed s = shown(area->document, *t);
    clusterRange(s, *t, a, b);
    area->edit->first = a;
    area->edit->last = b;
    area->typing.reset();
    area->document.breakTyping();
    typingLabel = newText ? typingLabel : "Typing " + std::to_string(area->edit->object) + "/" + std::to_string(area->document.revision()) + "/" + std::to_string(a);
}
bool EditorImpl::textKey(const Input& e) {
    auto o = editedObject();
    if (!o) { area->edit.reset(); return false; }
    const Text& t = std::get<Text>(o->shape);
    Displayed s = shown(area->document, t);
    TextEngine& engine = services().text();
    std::int32_t n = std::int32_t(t.content.size()), moving = anchor == area->edit->first ? area->edit->last : area->edit->first;
    bool extend = e.modifiers & shift, all = e.modifiers & command, word = e.modifiers & (option | control);
    auto step = [&](std::int32_t i, bool right) {
        auto letter = [&](std::int32_t k) { char16_t c = t.content[std::size_t(k)]; return c != u' ' && c != u'\n' && c != 0x3000; };
        if (word) {
            if (right) { while (i < n && !letter(i)) ++i; while (i < n && letter(i)) ++i; } else { while (i > 0 && !letter(i - 1)) --i; while (i > 0 && letter(i - 1)) --i; }
            return i;
        }
        std::int32_t v = s.fromContent(i) + (right ? 1 : -1);
        if (v < 0 || v > std::int32_t(s.text.content.size())) return i;
        v = right ? engine.clusterEnd(s.text, v) : engine.clusterStart(s.text, v);
        return s.toContent(v, right);
    };
    auto line = [&](std::int32_t i) {
        std::int32_t v = s.fromContent(i);
        auto l = engine.lines(s.text, o->frame.width);
        std::size_t k = 0;
        while (k + 1 < l.size() && l[k + 1].start <= v) ++k;
        return std::pair{l, k};
    };
    std::int32_t to = moving;
    switch (e.key) {
        case Key::left: case Key::right: {
            // The visual side of a character in right-to-left text is the other one.
            bool right = e.key == Key::right;
            if (!extend && area->edit->first != area->edit->last && !all) { to = right ? area->edit->last : area->edit->first; break; }
            if (all) { auto [l, k] = line(moving); to = s.toContent(right ? l[k].start + l[k].length : l[k].start, right); break; }
            std::int32_t v = s.fromContent(moving);
            if (!word && v < std::int32_t(s.text.content.size())) {
                auto a = engine.caret(s.text, o->frame.width, v);
                std::int32_t f = s.fromContent(step(moving, true)), b = s.fromContent(step(moving, false));
                auto ca = engine.caret(s.text, o->frame.width, f), cb = engine.caret(s.text, o->frame.width, b);
                if (ca.y == a.y && cb.y == a.y && f != v && b != v && (ca.x < a.x) && (cb.x > a.x)) right = !right;
            }
            to = step(moving, right);
            break;
        }
        case Key::up: case Key::down: {
            if (all) { to = e.key == Key::up ? 0 : n; break; }
            Rect c = engine.caret(s.text, o->frame.width, s.fromContent(moving));
            if (!caretX) caretX = c.x;
            double y = e.key == Key::up ? c.y - 2 : c.bottom() + 2;
            double keep = *caretX;
            if (y < 0) to = 0;
            else if (y >= engine.height(s.text, o->frame.width)) to = n;
            else to = s.toContent(engine.hit(s.text, o->frame.width, {keep, y}).index, true);
            setCaret(to, extend);
            caretX = keep;
            return true;
        }
        case Key::home: case Key::end: { if (all) { to = e.key == Key::home ? 0 : n; break; } auto [l, k] = line(moving); to = e.key == Key::home ? s.toContent(l[k].start, false) : s.toContent(l[k].start + l[k].length, true); break; }
        case Key::backspace: eraseText(false, word); return true;
        case Key::del: eraseText(true, word); return true;
        case Key::enter: if (e.modifiers & command) { endText(); return true; } insert(u"\n", true); return true;
        case Key::tab: insert(u"\t", true); return true;
        case Key::escape: if (!marked.empty()) marked.clear(); else endText(); return true;
        default: return false;
    }
    setCaret(to, extend);
    caretX.reset();
    return true;
}
// The object with the composition in it, underlined. caret: displayed position.
Object EditorImpl::withMarked(const Object& o, std::int32_t& caret) const {
    Object n = o;
    Text& t = std::get<Text>(n.shape);
    std::int32_t at = area->edit->first;
    TextStyle s = area->typing ? *area->typing : styleAt(t, std::max(0, at - 1));
    s.style |= underline;
    replaceText(t, at, area->edit->last, marked, s);
    layout(n, area->document.state().settings.showValues);
    caret = shown(area->document, t).fromContent(at + markedCaret);
    return n;
}
std::optional<Rect> EditorImpl::caretRect() const {
    auto o = editedObject();
    if (!o) return {};
    std::int32_t c;
    Object n = *o;
    if (!marked.empty()) n = withMarked(*o, c);
    else { const Text& t = std::get<Text>(o->shape); c = shown(area->document, t).fromContent(anchor == area->edit->first ? area->edit->last : area->edit->first); }
    Rect r = services().text().caret(shown(area->document, std::get<Text>(n.shape)).text, n.frame.width, c);
    Point p = toView({n.frame.x + r.x, n.frame.y + r.y});
    return Rect{p.x, p.y, 1, r.height * k()};
}

}  // namespace dr::ui
