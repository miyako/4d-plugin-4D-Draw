// Areas, files, fields, references, printing and the document extensions.
#include "Internal.h"
#include "Format.h"
#include "Json.h"
#include "Persistence.h"
#include "Styles.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace dr {

using namespace detail;

// ---- types and conversion -----------------------------------------------------------------------------

namespace detail {

std::string fileType(std::string t) {
    t = lower(t);
    if (!t.empty() && t[0] == '.') t.erase(0, 1);
    while (!t.empty() && t.back() == ' ') t.pop_back();
    if (t.empty() || t == "4dw" || t == "4drw") return "4dw";
    if (t == "jpg" || t == "jpeg") return "jpeg";
    if (t == "png" || t == "svg" || t == "pdf") return t;
    fail(Err::badFileType);
}
static bool looksLikeJson(const Bytes& b) {
    std::size_t i = b.size() >= 3 && b[0] == 0xEF ? 3 : 0;
    while (i < b.size() && (b[i] == ' ' || b[i] == '\n' || b[i] == '\r' || b[i] == '\t')) ++i;
    return i < b.size() && b[i] == '{';
}
static bool looksLikePicture(const Bytes& b) {
    auto starts = [&](std::string_view s) { return b.size() >= s.size() && std::equal(s.begin(), s.end(), b.begin(), [](char x, std::uint8_t y) { return std::uint8_t(x) == y; }); };
    if (starts("\x89PNG") || starts("\xFF\xD8\xFF") || starts("GIF8") || starts("RIFF")) return true;
    std::string_view head(reinterpret_cast<const char*>(b.data()), std::min<std::size_t>(b.size(), 4096));
    return head.find("<svg") != std::string_view::npos;
}
static void relayoutAll(Document& d) {                       // fonts may differ from the machine that wrote it
    for (const auto& o : Snapshot(d.state()).objects)
        for (ObjectId id : leaves(d, {o->id})) {
            Object k = object(d, id);
            if (k.type != ObjectType::text) continue;
            Rect f = k.frame;
            layout(k, d.state().settings.showValues);
            if (!(k.frame == f)) put(d, std::move(k));
        }
}
void loadInto(Area& a, const Bytes& b, const std::string& type, bool append, bool trusted) {
    if (b.size() > kMaxFile) fail(Err::badFileType);
    std::optional<Snapshot> doc;
    std::optional<Resource> picture;
    if (looksLikeJson(b)) doc = take(Document::parse(b));
    else if (looksLikePicture(b)) {
        auto e = services().embedded(b);
        if (e) doc = take(Document::parse(e.value));
        else if (e.error != Err::noPicture) fail(e.error);
        else picture = take(services().decode(b));
    } else fail(type == "4dw" || type.empty() ? Err::oldVersion : Err::badFileType);
    Document& d = a.document;
    std::vector<Object> native;
    bool asObjects = d.state().settings.preferences.openAsObjects;
    if (picture && picture->mime == "image/svg+xml" && asObjects) native = services().svgObjects(b);
    if (doc && !append) {
        if (trusted) setTrusted(*doc);
        d.load(std::move(*doc));
        // Frames of variable text follow the fonts that are installed here; not an edit.
        d.transact("", [&](Document& t) { relayoutAll(t); return Err::ok; });
        d.clearHistory();
        d.markSaved();
    } else {
        if (!append) { Snapshot s = d.state(); s.objects.clear(); s.resources.clear(); s.nextId = 1; d.load(std::move(s)); }
        check(d.transact("Import", [&](Document& t) {
            Ids ids;
            if (doc) ids = dr::detail::append(t, *doc, 0, 0, trusted);
            else if (!native.empty()) for (Object& o : native) ids.push_back(t.add(std::move(o)));
            else ids.push_back(addPicture(t, std::move(*picture), {0, 0}));
            if (append) t.select(ids);
            return Err::ok;
        }));
        if (!append) { d.clearHistory(); d.markSaved(); }
    }
    a.edit.reset();
    a.typing.reset();
    a.pendingPolygon.reset();
    ++a.redraws;
}
static Rect inkOf(const Document& d, const Ids& ids) {
    Rect r;
    bool first = true;
    for (ObjectId id : ids) { Rect b = inkBounds(*d.find(id)); r = first ? b : unite(r, b); first = false; }
    r.width = std::max(r.width, 1.0);
    r.height = std::max(r.height, 1.0);
    return r;
}
PrintRequest printRequest(const Snapshot& s, Layer layer) {
    PrintRequest p;
    const Settings& t = s.settings;
    p.paperWidth = t.page.paperWidth;
    p.paperHeight = t.page.paperHeight;
    p.left = t.page.left;
    p.top = t.page.top;
    double w = p.paperWidth - t.page.left - t.page.right, h = p.paperHeight - t.page.top - t.page.bottom;
    if (!(w > 1) || !(h > 1)) { w = t.width; h = t.height; }
    int across = std::max(1, int(std::ceil(t.width / w - 1e-6))), down = std::max(1, int(std::ceil(t.height / h - 1e-6)));
    Scene all = buildScene(s, services().text(), layer);
    for (int i = 0; i < across * down; ++i) {
        int x = t.preferences.leftToRight ? i % across : i / down, y = t.preferences.leftToRight ? i / across : i % down;
        Scene page = all;
        page.area = {x * w, y * h, std::min(w, t.width - x * w), std::min(h, t.height - y * h)};
        p.pages.push_back(std::move(page));
    }
    return p;
}
Bytes exportBytes(Area& a, const std::string& type, const Ids* only, const EncodeOptions& options) {
    Document& d = a.document;
    Snapshot s = only ? subset(d, *only) : d.state();
    std::string text;
    if (type == "4dw" || (options.embed && (type == "png" || type == "svg"))) text = toJson(s).dump();
    Bytes document(text.begin(), text.end());
    if (type == "4dw") return document;
    if (type == "pdf" && !only) {
        PrintRequest p = printRequest(s, Layer::all);
        return take(services().pdf(p.pages, p.pages[0].area.width, p.pages[0].area.height));
    }
    Scene scene = buildScene(s, services().text());
    if (only) scene.area = inkOf(d, *only);
    if (type == "png" || type == "jpeg") require(std::ceil(scene.area.width * options.scale) * std::ceil(scene.area.height * options.scale) <= 100e6, Err::bitmapTooLarge);
    return take(services().encode(scene, type, options, options.embed ? &document : nullptr));
}
static Point viewCenter(const Area& a) { Rect v = visibleRect(a); return v.center(); }
static Point clickPoint(const Area& a, std::int32_t where) {        // 0 last click, 1 centre of the view, 2 origin
    if (where == 2) return a.document.state().settings.origin;
    return where == 0 && a.lastClick ? *a.lastClick : viewCenter(a);
}
Ids pasteInto(Area& a, const PictureValue& p, double offset) {
    Document& d = a.document;
    Ids ids;
    auto e = services().embedded(p.bytes);
    std::optional<Resource> r;
    Snapshot s;
    if (e) s = take(Document::parse(e.value)); else r = take(services().decode(p.bytes));
    check(d.transact("Paste", [&](Document& t) {
        if (r) { Point c = viewCenter(a); double w = r->width, h = r->height; ids = {addPicture(t, std::move(*r), {c.x - w / 2, c.y - h / 2})}; }
        else ids = append(t, s, offset, offset, false);
        Ids shownIds;
        for (ObjectId id : ids) if (!t.find(id)->background) shownIds.push_back(id);
        t.select(shownIds);
        return Err::ok;
    }));
    return ids;
}
static Object textObject(const Document& d, Text t, Point at, double width) {
    Object o;
    o.type = ObjectType::text;
    o.shape = std::move(t);
    applyDefaults(d.state().settings.defaults, o);
    Text& k = std::get<Text>(o.shape);
    k.fixedFrame = k.expandUp = false;
    if (width <= 0) {
        width = 1;
        for (const auto& l : services().text().lines(shown(d, k).text, 1e6)) width = std::max(width, l.width);
        width = std::min(std::ceil(width) + 1, 432.0);
    }
    o.frame = {at.x, at.y, width, 0};
    layout(o, d.state().settings.showValues);
    return o;
}
ObjectId pasteText(Area& a, const std::string& text) {
    ObjectId id = 0;
    check(a.document.transact("Paste", [&](Document& t) {
        Text k;
        k.content = plainText(toUtf16(text));
        if (k.content.empty()) return Err::ok;
        Object o = textObject(t, std::move(k), viewCenter(a), 0);
        translate(o, -o.frame.width / 2, -o.frame.height / 2);
        id = t.add(std::move(o));
        t.select({id});
        return Err::ok;
    }));
    return id;
}
void newDrawing(Area& a) {
    auto d = Registry::shared().defaults();
    Snapshot s;
    if (d.get() == &a) s = freshSnapshot();
    else { std::lock_guard g(d->mutex); s = d->document.state(); }
    if (d.get() != &a && globalPreferences().grid == 2) s.settings.ruler.snap = true;
    a.document.load(std::move(s));
    a.edit.reset();
    a.typing.reset();
    a.pendingPolygon.reset();
    a.path.clear();
    a.pathType.clear();
    ++a.redraws;
}

// ---- print jobs ---------------------------------------------------------------------------------------

static std::map<std::int32_t, PrintRequest>& jobs() { static std::map<std::int32_t, PrintRequest> m; return m; }
void queuePrint(std::int32_t process, bool) { std::lock_guard g(globalMutex()); jobs().try_emplace(process); }
void forgetPrint(std::int32_t process) { std::lock_guard g(globalMutex()); jobs().erase(process); }
Err submitPrint(Host& host, PrintRequest p) {
    {
        std::lock_guard g(globalMutex());
        auto it = jobs().find(host.process());
        if (it != jobs().end()) {
            auto pages = std::move(it->second.pages);
            pages.insert(pages.end(), p.pages.begin(), p.pages.end());
            it->second = std::move(p);
            it->second.pages = std::move(pages);
            return Err::ok;
        }
    }
    return host.print(p);
}
Err flushPrint(Host& host) {
    PrintRequest p;
    {
        std::lock_guard g(globalMutex());
        auto it = jobs().find(host.process());
        if (it == jobs().end()) return Err::ok;
        p = std::move(it->second);
        jobs().erase(it);
    }
    return p.pages.empty() ? Err::ok : host.print(p);
}

}  // namespace detail

// ---- references ------------------------------------------------------------------------------------------

static bool sameSource(const Reference& a, const Reference& b) { return a.kind == b.kind && a.table == b.table && a.field == b.field && a.expression == b.expression && a.format == b.format; }
void refreshReferences(Host& host, const std::shared_ptr<Area>& area) {
    std::vector<Reference> todo;
    std::vector<std::pair<std::int32_t, std::int32_t>> pictures;
    {
        std::lock_guard g(area->mutex);
        const Document& d = area->document;
        if (!d.state().settings.showValues) return;
        const std::string& policy = area->options.expressions;
        std::function<void(const Object&)> visit = [&](const Object& o) {
            if (auto* k = std::get_if<Group>(&o.shape)) { for (const auto& c : k->children) visit(*c); return; }
            if (auto* p = std::get_if<Picture>(&o.shape)) if (p->reference) pictures.push_back({p->reference->table, p->reference->field});
            if (auto* t = std::get_if<Text>(&o.shape))
                for (const auto& r : t->references) {
                    bool allowed = r.kind == Reference::Kind::field || policy == "always" || (policy == "trusted" && r.trusted);
                    if (!std::any_of(todo.begin(), todo.end(), [&](const Reference& x) { return sameSource(x, r) && x.trusted == allowed; })) { todo.push_back(r); todo.back().trusted = allowed; }
                }
        };
        for (const auto& o : d.state().objects) visit(*o);
    }
    if (todo.empty() && pictures.empty()) return;
    for (Reference& r : todo) {                             // no lock is held while 4D runs
        r.value.reset();
        if (!r.trusted) continue;                           // stays visible as <<expression>>
        auto v = host.evaluate(r);
        r.value = v ? v.value : std::string();
        if (!v) setLastError(host.process(), Err::misc, v.value.empty() ? errorMessage(Err::misc) : v.value);
    }
    std::map<std::pair<std::int32_t, std::int32_t>, Resource> images;
    for (const auto& f : pictures) {
        if (images.count(f)) continue;
        auto p = host.pictureField(f.first, f.second);
        if (!p || p.value.bytes.empty()) continue;
        auto r = services().decode(p.value.bytes);
        if (r) images[f] = r.value;
    }
    std::lock_guard g(area->mutex);
    Document& d = area->document;
    std::map<std::pair<std::int32_t, std::int32_t>, std::string> keys;
    for (auto& [f, r] : images) keys[f] = d.keepResource(r);
    const std::string& policy = area->options.expressions;
    d.refresh([&](Object& o) {
        bool changed = false;
        if (auto* p = std::get_if<Picture>(&o.shape)) {
            auto it = keys.find({p->reference->table, p->reference->field});
            std::string key = it == keys.end() ? "" : it->second;
            if (p->resource != key) { p->resource = key; return true; }
            return false;
        }
        for (auto& r : std::get<Text>(o.shape).references) {
            bool allowed = r.kind == Reference::Kind::field || policy == "always" || (policy == "trusted" && r.trusted);
            for (const auto& t : todo) if (sameSource(t, r) && t.trusted == allowed && t.value != r.value) { r.value = t.value; changed = true; }
        }
        if (changed) layout(o, true);
        return changed;
    });
}

// ---- fields ------------------------------------------------------------------------------------------------

Result<PictureValue> areaPicture(const std::shared_ptr<Area>& area, std::int32_t scope, std::int32_t method) {
    Result<PictureValue> r;
    std::lock_guard g(area->mutex);
    try {
        Ids ids;
        if (scope != -2) ids = take(area->document.resolve(scope));
        bool svg = area->options.pictureFormat == "svg";
        EncodeOptions e;
        e.scale = area->options.pictureScale;
        e.embed = method != 1;
        r.value.mime = svg && method != 2 ? "image/svg+xml" : "image/png";
        if (method == 2) {                                   // data only: a 1 x 1 picture that carries the document
            Scene dot;
            dot.area = {0, 0, 1, 1};
            e.scale = 1;
            std::string text = toJson(scope == -2 ? area->document.state() : subset(area->document, ids)).dump();
            Bytes document(text.begin(), text.end());
            r.value.bytes = take(services().encode(dot, "png", e, &document));
        } else r.value.bytes = exportBytes(*area, svg ? "svg" : "png", scope == -2 ? nullptr : &ids, e);
    } catch (const Fail& f) { r.value = {}; r.error = f.code; }
    return r;
}
Err saveToField(Host& host, const std::shared_ptr<Area>& area, std::int32_t scope, std::int32_t table, std::int32_t field, std::int32_t method) {
    auto info = host.fieldInfo(table, field);
    if (!info) return info.error;
    using K = FieldInfo::Kind;
    K k = info.value.kind;
    if (k == K::picture) {
        auto p = areaPicture(area, scope, method);
        if (!p) return p.error;
        return host.writeField(table, field, {p.value});
    }
    if (k != K::blob && k != K::text && k != K::object) return Err::badFieldType;
    std::string text;
    {
        std::lock_guard g(area->mutex);
        Ids ids;
        if (scope != -2) { auto r = area->document.resolve(scope); if (!r) return r.error; ids = r.value; }
        text = toJson(scope == -2 ? area->document.state() : subset(area->document, ids)).dump();
    }
    if (k == K::blob) return host.writeField(table, field, {Bytes(text.begin(), text.end())});
    if (k == K::text) return host.writeField(table, field, {text});
    return host.writeField(table, field, {JsonText{text}});
}
Err loadFromField(Host& host, const std::shared_ptr<Area>& area, std::int32_t table, std::int32_t field) {
    auto info = host.fieldInfo(table, field);
    if (!info) return info.error;
    using K = FieldInfo::Kind;
    K k = info.value.kind;
    if (k != K::picture && k != K::blob && k != K::text && k != K::object) return Err::badFieldType;
    Bytes b;
    if (k == K::picture) { auto p = host.pictureField(table, field); if (!p) return p.error; b = std::move(p.value.bytes); }
    else {
        auto v = host.readField(table, field);
        if (!v) return v.error;
        if (auto* x = std::get_if<Bytes>(&v.value.v)) b = *x;
        else if (auto* s = std::get_if<std::string>(&v.value.v)) b.assign(s->begin(), s->end());
        else if (auto* j = std::get_if<JsonText>(&v.value.v)) b.assign(j->utf8.begin(), j->utf8.end());
    }
    if (b.empty()) return k == K::picture ? Err::noPicture : Err::badFileType;
    if (k != K::picture && !looksLikeJson(b)) return Err::badFileType;
    {
        std::lock_guard g(area->mutex);
        try { loadInto(*area, b, "4dw", false, true); } catch (const Fail& f) { return f.code; }
    }
    refreshReferences(host, area);
    return Err::ok;
}
Err loadBytes(Host& host, const std::shared_ptr<Area>& area, const Bytes& b, const std::string& path, bool trusted) {
    {
        std::lock_guard g(area->mutex);
        try { loadInto(*area, b, "4dw", false, trusted); } catch (const Fail& f) { return f.code; }
        area->path = path;
    }
    refreshReferences(host, area);
    return Err::ok;
}

Err printMerge(Host& host, const std::shared_ptr<Area>& area, std::int32_t table, bool message, bool dialog) {
    PrintRequest job;
    bool values;
    {
        std::lock_guard g(area->mutex);
        values = area->document.state().settings.showValues;
        if (area->document.state().objects.empty()) return Err::emptyDocument;
        // Merging shows values, whatever the area shows; not an edit.
        Snapshot s = area->document.state();
        s.settings.showValues = true;
        job.paperWidth = s.settings.page.paperWidth;
        job.paperHeight = s.settings.page.paperHeight;
        job.left = s.settings.page.left;
        job.top = s.settings.page.top;
    }
    auto copy = std::make_shared<Area>();
    {
        std::lock_guard g(area->mutex);
        Snapshot s = area->document.state();
        s.settings.showValues = true;
        copy->options = area->options;
        copy->document.load(std::move(s));
    }
    (void)values;
    Err e = host.eachRecord(table, [&] {
        refreshReferences(host, copy);
        PrintRequest p = printRequest(copy->document.state(), Layer::all);
        job.pages.insert(job.pages.end(), p.pages.begin(), p.pages.end());
        return Err::ok;
    });
    if (e != Err::ok || job.pages.empty()) return e;
    job.cancellable = message;
    job.dialog = dialog;
    return submitPrint(host, std::move(job));
}

namespace {

// ---- Areas -------------------------------------------------------------------------------------------------

void newOffscreen(Ctx& c) { c.result({0}); c.result({Registry::shared().create(Area::Kind::offscreen)}); }
void deleteOffscreen(Ctx& c) {
    c.open();
    require(c.area->kind == Area::Kind::offscreen && c.area->id > 0, Err::badArea);
    AreaId id = c.area->id;
    c.unlock();
    check(Registry::shared().destroy(id));
}
void newDrawingCommand(Ctx& c) { c.open(); newDrawing(*c.area); }
void areaToArea(Ctx& c) {
    c.open();
    std::int32_t from = c.i(0), to = c.i(1), what = c.i(2);
    require(Registry::shared().get(to) != nullptr, Err::badArea);
    require(from != to, Err::sameArea);
    require(what >= 1 && what <= 3, Err::badCopyScope);
    Snapshot s = c.doc().state();                           // the source is released before the destination is locked
    c.open(to);
    c.edit([&](Document& d) {
        if (what & 1) d.setSettings(s.settings);
        if (what & 2) append(d, s, 0, 0, false);
    });
}
void openDocument(Ctx& c) {
    c.open();
    auto area = c.area;
    std::string path = c.s(1);
    std::int32_t mode = c.i(2);
    require(mode == 0 || mode == 1, Err::outOfRange);
    c.unlock();
    if (path.empty()) {
        require(c.host.mayUseInterface(), Err::disabled);
        std::string type;
        path = take(c.host.chooseFile(false, type));
    }
    Bytes b = take(c.host.readFile(path));
    std::string type;
    if (auto dot = path.rfind('.'); dot != std::string::npos) type = lower(path.substr(dot + 1));
    c.relock();
    loadInto(*area, b, type == "4dw" || type == "4drw" ? "4dw" : type.empty() ? "4dw" : type, mode == 1, false);
    if (!mode) { area->path = path; area->pathType = type.empty() ? "4dw" : type; }
    c.unlock();
    refreshReferences(c.host, area);
}
void saveDocument(Ctx& c) {
    c.open();
    auto area = c.area;
    std::string path = c.s(1), type = fileType(c.s(2));
    std::int32_t scope = c.i(3);
    require(scope == 0 || scope == 1, Err::outOfRange);
    Ids ids;
    if (scope) ids = c.scope(0);
    if (path.empty()) {
        c.unlock();
        require(c.host.mayUseInterface(), Err::disabled);
        path = take(c.host.chooseFile(true, type));
        type = fileType(type);
        c.relock();
        if (scope) ids = c.scope(0);
    }
    EncodeOptions e;
    e.scale = area->options.pictureScale;
    Bytes b = exportBytes(*area, type, scope ? &ids : nullptr, e);
    std::uint64_t revision = c.doc().revision();
    c.unlock();
    check(c.host.writeFile(path, b));
    c.relock();
    if (!scope && type == "4dw") { area->path = path; area->pathType = type; if (c.doc().revision() == revision) c.doc().markSaved(); }
}
void areaToPicture(Ctx& c) {
    c.open();
    auto area = c.area;
    c.unlock();
    auto p = areaPicture(area, c.i(1), 0);
    check(p.error);
    require(!p.value.bytes.empty(), Err::pictureNotCreated);
    c.result({p.value});
}
void pictureToArea(Ctx& c) {
    c.open();
    Bytes b = c.picture(1).bytes;
    require(!b.empty(), Err::noPicture);
    require(looksLikePicture(b), Err::badFileType);
    loadInto(*c.area, b, "png", false, false);
    auto area = c.area;
    c.unlock();
    refreshReferences(c.host, area);
}
void areaToField(Ctx& c) {
    c.open();
    if (c.i(1) != -2) c.scope(c.i(1));
    std::int32_t m = c.i(4);
    require(m >= -1 && m <= 2, Err::outOfRange);
    if (m == -1) m = c.set().preferences.saveMethod;
    auto area = c.area;
    c.unlock();
    check(saveToField(c.host, area, c.i(1), c.i(2), c.i(3), m));
}
void fieldToArea(Ctx& c) { c.open(); auto area = c.area; c.unlock(); check(loadFromField(c.host, area, c.i(1), c.i(2))); }

// ---- References ---------------------------------------------------------------------------------------------

void insertInto(Ctx& c, Reference r) {
    std::int32_t scope = c.i(1), a = c.i(2), b = c.i(3);
    Object o = [&] {
        for (ObjectId id : leaves(c.doc(), c.scope(scope))) { Object k = object(c.doc(), id); if (k.type == ObjectType::text) return k; }
        fail(Err::wrongType);
    }();
    Text& t = std::get<Text>(o.shape);
    Displayed s = shown(c.doc(), t);
    require(a >= 0 && b >= a && b <= std::int32_t(s.text.content.size()), Err::badPositions);
    require(!locked(c.doc(), o.id, 23), Err::editingLocked);
    r.format = canonicalFormat(r.format);
    r.trusted = true;
    insertReference(t, s.toContent(a, false), s.toContent(b, true), std::move(r));
    layout(o, c.set().showValues);
    c.edit([&](Document& d) { put(d, o); });
    auto area = c.area;
    c.unlock();
    refreshReferences(c.host, area);
}
void insertExpression(Ctx& c) {
    c.open();
    Reference r;
    r.kind = Reference::Kind::expression;
    r.expression = c.s(4);
    r.format = c.s(5);
    require(!r.expression.empty(), Err::outOfRange);
    insertInto(c, std::move(r));
}
Reference fieldReference(Host& host, std::int32_t table, std::int32_t field, bool textOnly, FieldInfo& info) {
    info = take(host.fieldInfo(table, field));
    using K = FieldInfo::Kind;
    require(info.kind != K::blob && info.kind != K::object && info.kind != K::other && !(textOnly && info.kind == K::picture), Err::badFieldType);
    Reference r;
    r.table = table;
    r.field = field;
    r.tableName = info.table;
    r.fieldName = info.field;
    return r;
}
void insertField(Ctx& c) {
    c.open();
    c.scope(c.i(1));
    auto area = c.area;
    c.unlock();
    FieldInfo info;
    Reference r = fieldReference(c.host, c.i(4), c.i(5), true, info);
    r.format = c.s(6);
    c.relock();
    insertInto(c, std::move(r));
}
void placeField(Ctx& c) {
    c.result({0});
    c.open();
    auto area = c.area;
    c.unlock();
    FieldInfo info;
    Reference r = fieldReference(c.host, c.i(1), c.i(2), false, info);
    std::int32_t where = c.i(4);
    require(where >= 0 && where <= 2, Err::outOfRange);
    r.format = canonicalFormat(c.s(3));
    r.trusted = true;
    std::optional<Resource> image;
    if (info.kind == FieldInfo::Kind::picture) {
        auto p = c.host.pictureField(c.i(1), c.i(2));
        if (p && !p.value.bytes.empty()) if (auto k = services().decode(p.value.bytes)) image = k.value;
    }
    c.relock();
    if (!where) require(area->lastClick.has_value(), Err::noLastClick);
    Point at = clickPoint(*area, where);
    ObjectId id = 0;
    c.edit([&](Document& d) {
        if (info.kind == FieldInfo::Kind::picture) {
            Object o;
            o.type = ObjectType::picture;
            applyDefaults(d.state().settings.defaults, o);
            double w = image ? image->width : 144, h = image ? image->height : 108;
            o.frame = {at.x, at.y, w, h};
            Picture k;
            if (image) k.resource = d.keepResource(*image);
            k.reference = r;
            o.shape = std::move(k);
            id = d.add(std::move(o));
        } else {
            Text t;
            insertReference(t, 0, 0, r);
            id = d.add(textObject(d, std::move(t), at, 0));
        }
        d.select({id});
    });
    c.result({id});
    c.unlock();
    refreshReferences(c.host, area);
}
void setFormat(Ctx& c) {
    c.open();
    std::string format = canonicalFormat(c.s(2));
    std::int32_t scope = c.i(1);
    Ids ids;
    std::int32_t a = 0, b = INT32_MAX;
    if (scope == -3) {
        auto e = currentEdit(*c.area);
        require(e.has_value(), Err::notEditing);
        ids = {e->object};
        a = e->first;
        b = e->last;
    } else ids = leaves(c.doc(), c.scope(scope));
    c.edit([&](Document& d) {
        for (ObjectId id : ids) {
            Object o = object(d, id);
            auto* t = std::get_if<Text>(&o.shape);
            if (!t) continue;
            bool any = false;
            for (auto& r : t->references) if (r.at >= a && r.at < b && r.format != format) { r.format = format; any = true; }
            if (!any) continue;
            layout(o, d.state().settings.showValues);
            put(d, std::move(o));
        }
    });
    auto area = c.area;
    c.unlock();
    refreshReferences(c.host, area);
}

// ---- Printing -----------------------------------------------------------------------------------------------

void printLayer(Ctx& c, Layer layer, std::int32_t scope) {
    c.open();
    c.scope(scope);
    auto area = c.area;
    Snapshot s = c.doc().state();
    c.unlock();
    PrintRequest p = printRequest(s, layer);
    p.cancellable = c.i(1) != 0;
    p.dialog = c.i(2) != 0;
    check(submitPrint(c.host, std::move(p)));
}
void print(Ctx& c) { printLayer(c, Layer::all, -1); }
void printBackground(Ctx& c) { printLayer(c, Layer::background, -5); }
void printForeground(Ctx& c) { printLayer(c, Layer::foreground, -4); }
void printMergeCommand(Ctx& c) {
    c.open();
    auto area = c.area;
    std::int32_t table = c.i(1);
    if (table == 0) { area->panel = 1012; return; }
    c.unlock();
    require(c.host.tableCount() > 0 || c.host.tableExists(table), Err::noTables);
    require(c.host.tableExists(table), Err::badTableField);
    check(printMerge(c.host, area, table, c.i(2) != 0, c.i(3) != 0));
}

// ---- Extensions ----------------------------------------------------------------------------------------------

void exportToBlob(Ctx& c) {
    c.open();
    std::int32_t scope = c.i(1);
    Ids ids;
    if (scope != -2 && scope != -1) ids = c.scope(scope);
    if (scope == -1) c.scope(-1);
    std::string type = fileType(c.s(2));
    require(!c.s(2).empty(), Err::badFileType);
    EncodeOptions e;
    e.scale = c.area->options.pictureScale;
    std::string text = c.json(3);
    json::Value v;
    if (!text.empty()) require(json::parse(text, v) && (v.isObject() || v.isNull()), Err::outOfRange);
    for (const auto& [k, x] : v.members()) {
        if (x.isNull()) continue;
        if (k == "scale") { require(x.isNumber() && x.number() >= 0.1 && x.number() <= 16, Err::outOfRange); e.scale = x.number(); }
        else if (k == "quality") { require(x.isInteger() && x.number() >= 1 && x.number() <= 100, Err::outOfRange); e.quality = x.integer(); }
        else if (k == "embed") { require(x.isBool(), Err::outOfRange); e.embed = x.boolean(); }
        else if (k == "textAsPaths") { require(x.isBool(), Err::outOfRange); e.textAsPaths = x.boolean(); }
        else if (k == "background") {
            const std::string& s = x.string();
            if (s == "transparent") continue;
            require(x.isString() && s.size() == 7 && s[0] == '#' && s.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos, Err::outOfRange);
            e.background = std::int32_t(std::stoul(s.substr(1), nullptr, 16));
        } else fail(Err::outOfRange, "Unknown export option: " + k);
    }
    c.result({exportBytes(*c.area, type, ids.empty() ? nullptr : &ids, e)});
}
void getDocument(Ctx& c) { c.open(); c.result({JsonText{toJson(c.doc().state()).dump()}}); }
void setDocument(Ctx& c) {
    c.open();
    std::int32_t m = c.i(2);
    require(m == 0 || m == 1, Err::outOfRange);
    std::string text = c.json(1);
    json::Value v;
    require(!text.empty() && json::parse(text, v), Err::badFileType);
    std::vector<Issue> issues;
    auto r = fromJson(v, &issues);
    if (!r) fail(r.error, errorMessage(r.error) + (issues.empty() ? "" : " " + issues[0].pointer + " " + issues[0].message));
    if (m) c.edit([&](Document& d) { append(d, r.value, 0, 0, false); });
    else loadInto(*c.area, Bytes(text.begin(), text.end()), "4dw", false, false);
    auto area = c.area;
    c.unlock();
    refreshReferences(c.host, area);
}
// Rows for the rules of live drawings: {source: [row; ...]} or {source: {key: name; rows: [row; ...]}}.
void setData(Ctx& c) {
    c.open();
    json::Value v;
    std::string text = c.json(1);
    require(!text.empty() && json::parse(text, v) && v.isObject(), Err::outOfRange);
    auto live = c.doc().state().live ? std::make_shared<LiveData>(*c.doc().state().live) : std::make_shared<LiveData>();
    for (const auto& [name, x] : v.members()) {
        if (x.isNull()) { live->sources.erase(name); continue; }
        auto s = std::make_shared<LiveSource>();
        const json::Value* rows = &x;
        if (x.isObject()) {
            for (const auto& [k, y] : x.members()) {
                if (k == "key") { if (!y.isString() || y.string().empty()) fail(Err::outOfRange, name + ".key must be a text"); s->key = y.string(); }
                else if (k != "rows") fail(Err::outOfRange, "Unknown property: " + name + "." + k);
            }
            rows = x.find("rows");
        }
        if (!rows || !rows->isArray()) fail(Err::outOfRange, name + " must have an array of rows");
        require(rows->size() <= kMaxRows, Err::tooManyObjects);
        s->rows.reserve(rows->size());
        for (std::size_t i = 0; i < rows->size(); ++i) {
            const json::Value& row = rows->items()[i];
            const json::Value* key = row.isObject() ? row.find(s->key) : nullptr;
            std::string k = key ? rowKey(*key) : std::string();
            if (k.empty()) fail(Err::outOfRange, name + ": row " + std::to_string(i) + " has no " + s->key);
            s->rows.insert_or_assign(std::move(k), row);
        }
        live->sources[name] = std::move(s);
    }
    c.doc().setLive(std::move(live), c.doc().state().showData);
    ++c.area->redraws;
}

bool isConnector(const Object& o) { auto* s = std::get_if<Segment>(&o.shape); return s && s->connector; }
void setObject(Ctx& c) {
    c.open();
    Ids ids = c.scope(c.i(1));
    json::Value v;
    std::string text = c.json(2);
    require(!text.empty() && json::parse(text, v) && v.isObject(), Err::outOfRange);
    struct Use { bool applies = false, done = false; };
    std::map<std::string, Use> uses;
    for (const auto& [name, x] : v.members()) {
        static const std::set<std::string> known{"style", "data", "connector", "shadow", "fill", "line", "picture"};
        if (!known.count(name)) fail(Err::outOfRange, "Unknown property: " + name);
        uses[name];
    }
    if (const json::Value* k = v.find("connector"); k && !k->isNull()) {
        for (ObjectId id : ids) require(std::holds_alternative<Segment>(c.doc().find(id)->shape), Err::wrongType);
        for (const char* end : {"from", "to"}) {
            const json::Value* a = k->isObject() ? k->find(end) : nullptr;
            const json::Value* n = a && a->isObject() ? a->find("object") : nullptr;
            if (!n || !n->isInteger()) continue;                  // the reader reports a wrong shape
            ObjectPtr o = c.doc().find(n->integer());
            require(o != nullptr, Err::badObject);
            if (isConnector(*o)) fail(Err::outOfRange, "A connector cannot be attached to a connector");
            for (ObjectId id : ids) {
                if (id == o->id) fail(Err::outOfRange, "A line cannot be attached to itself");
                Ids inside = leaves(c.doc(), {o->id});
                if (std::holds_alternative<Group>(o->shape) && std::find(inside.begin(), inside.end(), id) != inside.end()) fail(Err::outOfRange, "A line cannot be attached to its own group");
            }
        }
    }
    std::optional<StyleChoice> style;                             // a name, or {name; palette; color}
    if (const json::Value* s = v.find("style")) {
        style.emplace();
        if (s->isString()) style->style = s->string();
        else for (const auto& [k, x] : s->members()) {
            if (k == "name" && x.isString()) style->style = x.string();
            else if (k == "palette" && x.isString()) style->palette = x.string();
            else if (k == "color" && x.isInteger()) style->color = x.integer();
            else fail(Err::outOfRange, "Invalid property: style." + k);
        }
        if (!knownStyle(*style)) fail(Err::outOfRange, "Unknown style, palette or color");
        uses.erase("style");
    }
    c.edit([&](Document& d) {
        if (style) applyStyle(d, leaves(d, ids), *style);         // first: the other properties refine it
        auto apply = [&](const Ids& targets, std::initializer_list<const char*> names) {
            for (ObjectId id : targets) {
                Object o = object(d, id);
                json::Value part = json::Value::object();
                for (const char* n : names) {
                    const json::Value* x = v.find(n);
                    if (!x) continue;
                    std::string name = n;
                    int lock = -1;
                    if (name == "fill") { if (!fillOf(o)) continue; lock = 13; }
                    else if (name == "line") { if (!lineOf(o)) continue; lock = 15; }
                    else if (name == "picture") { if (!std::holds_alternative<Picture>(o.shape)) continue; lock = 25; }
                    else if (name == "shadow") lock = 25;
                    else if (name == "connector") { if (!std::holds_alternative<Segment>(o.shape)) continue; lock = 7; }
                    uses[name].applies = true;
                    if (locked(d, id, lock)) continue;
                    uses[name].done = true;
                    part.append(name, *x);
                }
                if (part.members().empty()) continue;
                std::string why;
                if (Err e = setProperties(o, part, why); e != Err::ok) fail(e, why.empty() ? errorMessage(e) : why);
                put(d, std::move(o));
            }
        };
        apply(ids, {"data", "connector"});
        apply(leaves(d, ids), {"shadow", "fill", "line", "picture"});
        for (const auto& [name, u] : uses) {
            if (!u.applies) fail(Err::noAttribute);
            require(u.done, Err::allLocked);
        }
    });
}
void getObject(Ctx& c) { c.open(); c.result({JsonText{toJson(*c.doc().find(c.scope(c.i(1))[0])).dump()}}); }

}  // namespace

void processClosed(std::int32_t process) {
    forgetPrint(process);
    forgetBinds(process);
    setErrorMethod(process, "");
}

std::span<const Entry> detail::fileHandlers() {
    static const Entry e[] = {
        {"DR New offscreen area", newOffscreen}, {"DR DELETE OFFSCREEN AREA", deleteOffscreen}, {"DR NEW DRAWING", newDrawingCommand},
        {"DR AREA TO AREA", areaToArea}, {"DR OPEN DOCUMENT", openDocument}, {"DR SAVE DOCUMENT", saveDocument}, {"DR Area to picture", areaToPicture},
        {"DR PICTURE TO AREA", pictureToArea}, {"DR AREA TO FIELD", areaToField}, {"DR FIELD TO AREA", fieldToArea},
        {"DR INSERT EXPRESSION", insertExpression}, {"DR INSERT FIELD", insertField}, {"DR Place field", placeField}, {"DR SET FORMAT", setFormat},
        {"DR PRINT", print}, {"DR PRINT BACKGROUND", printBackground}, {"DR PRINT FOREGROUND", printForeground}, {"DR PRINT MERGE", printMergeCommand},
        {"DR Export to blob", exportToBlob}, {"DR Get document", getDocument}, {"DR SET DOCUMENT", setDocument}, {"DR Get object", getObject},
        {"DR SET DATA", setData}, {"DR SET OBJECT", setObject}};
    return e;
}

}  // namespace dr
