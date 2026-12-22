#include "Internal.h"
#include "Json.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace dr {

struct ParamInfo { const char* name; char token; bool output; };
struct CommandRow { const char* name; int selector, first, count; char returns; bool threadSafe; };
struct CodeText { std::int32_t code; const char* text; };
struct MenuRow { std::int32_t first, last; const char* menu; const char* name; };
struct AttributeRow { const char* key; char type; bool modifiable, searchable; };
#include "Tables.inc"

using namespace detail;

// ---- tables ------------------------------------------------------------------------------------

std::span<const CommandInfo> commandTable() {
    static const auto data = [] {
        std::vector<ParameterInfo> p;
        for (const auto& k : kParams) p.push_back({k.name, k.token, k.output});
        std::vector<CommandInfo> c;
        static std::vector<ParameterInfo> keep = std::move(p);
        for (const auto& r : kCommands) {
            // Trailing parameters may be left out; only the plugin's compiler can tell, so the least is 0.
            c.push_back({r.name, r.selector, 0, r.count, r.threadSafe, std::span<const ParameterInfo>(keep.data() + r.first, std::size_t(r.count)), r.returns});
        }
        return c;
    }();
    return data;
}
const CommandInfo* findCommand(std::string_view name) {
    static const auto index = [] {
        std::unordered_map<std::string, const CommandInfo*> m;
        for (const auto& c : commandTable()) m[lower(c.name)] = &c;
        return m;
    }();
    auto it = index.find(lower(name));
    return it == index.end() ? nullptr : it->second;
}
std::string errorMessage(Err e) {
    if (e == Err::ok) return "";
    for (const auto& r : kErrors) if (r.code == std::int32_t(e)) return r.text;
    return "Miscellaneous error.";
}
namespace detail {
std::int32_t indexToColor(std::int32_t i) { return i >= 1 && i <= 256 ? kPalette[i - 1] : 0; }
std::int32_t colorToIndex(std::int32_t c) {
    int best = 0;
    long least = -1;
    for (int i = 0; i < 256; ++i) {
        long r = (c >> 16 & 255) - (kPalette[i] >> 16 & 255), g = (c >> 8 & 255) - (kPalette[i] >> 8 & 255), b = (c & 255) - (kPalette[i] & 255), d = r * r + g * g + b * b;
        if (least < 0 || d < least) { least = d; best = i; }
    }
    return best + 1;
}
bool validColor(std::int32_t c) { return c >= 0 && c <= 0xFFFFFF; }
}  // namespace detail

// ---- areas ------------------------------------------------------------------------------------

Registry& Registry::shared() { static Registry r; return r; }
static std::shared_ptr<Area> newDefault() {
    auto a = std::make_shared<Area>();
    a->id = -1;
    a->document.load(freshSnapshot());
    return a;
}
std::shared_ptr<Area> Registry::defaults() {
    std::lock_guard g(mutex_);
    if (!default_) default_ = newDefault();
    return default_;
}
AreaId Registry::create(Area::Kind kind) {
    auto d = defaults();
    auto a = std::make_shared<Area>();
    {
        std::lock_guard g(d->mutex);
        Snapshot s = d->document.state();
        if (globalPreferences().grid == 2) s.settings.ruler.snap = true;
        a->document.load(std::move(s));
        a->eventMask = d->eventMask;
        a->options = d->options;
        a->document.setUndoLevels(d->options.undoLevels);
        a->enterable = d->enterable;
        a->buttonAllowed = d->buttonAllowed;
        a->expert = d->expert;
        a->expertDisabled = d->expertDisabled;
        a->zoom = d->zoom;
        a->updating = d->updating;
    }
    a->kind = kind;
    std::lock_guard g(mutex_);
    a->id = next_++;
    areas_[a->id] = a;
    return a->id;
}
std::shared_ptr<Area> Registry::get(AreaId id) {
    if (id == -1) return defaults();
    std::lock_guard g(mutex_);
    auto it = areas_.find(id);
    return it == areas_.end() ? nullptr : it->second;
}
Err Registry::destroy(AreaId id) {
    std::shared_ptr<Area> a;                               // released after the registry's lock
    std::lock_guard g(mutex_);
    auto it = areas_.find(id);
    if (it == areas_.end()) return Err::badArea;
    a = std::move(it->second);
    areas_.erase(it);
    return Err::ok;
}
std::vector<AreaId> Registry::ids() {
    std::lock_guard g(mutex_);
    std::vector<AreaId> v;
    for (const auto& a : areas_) v.push_back(a.first);
    return v;
}
void Registry::clear() {
    std::lock_guard g(mutex_);
    areas_.clear();
    default_.reset();
    next_ = 1;
}
void Area::event(std::int32_t code) { if (eventMask & code) pendingEvents.push_back(code); lastEvent = code; }

// ---- host defaults ----------------------------------------------------------------------------

Result<FieldInfo> Host::fieldInfo(std::int32_t, std::int32_t) { return {{}, Err::badTableField}; }
bool Host::tableExists(std::int32_t) { return false; }
Err Host::eachRecord(std::int32_t, const std::function<Err()>&) { return Err::noTables; }
Result<PictureValue> Host::clipboard() { return {{}, Err::clipboardNoPicture}; }

// ---- process state ----------------------------------------------------------------------------

namespace {
struct ProcessState { Err error = Err::ok; std::string text, method; bool inMethod = false; };
std::unordered_map<std::int32_t, ProcessState>& processes() { static std::unordered_map<std::int32_t, ProcessState> m; return m; }
std::string g_eventMethod;
}  // namespace
namespace detail {
std::mutex& globalMutex() { static std::mutex m; return m; }
GlobalPreferences& preferences() { static GlobalPreferences p; return p; }
void setLastError(std::int32_t p, Err e, std::string text) {
    std::lock_guard g(globalMutex());
    auto& s = processes()[p];
    s.error = e;
    s.text = std::move(text);
}
void setErrorMethod(std::int32_t p, std::string m) { std::lock_guard g(globalMutex()); processes()[p].method = std::move(m); }
void setEventMethod(std::string m) { std::lock_guard g(globalMutex()); g_eventMethod = std::move(m); }
}  // namespace detail
Err lastError(std::int32_t p) { std::lock_guard g(globalMutex()); return processes()[p].error; }
std::string lastErrorText(std::int32_t p) { std::lock_guard g(globalMutex()); return processes()[p].text; }
std::string eventMethod() { std::lock_guard g(globalMutex()); return g_eventMethod; }
GlobalPreferences globalPreferences() { std::lock_guard g(globalMutex()); return preferences(); }
std::string menuMethod(const Area& a) {
    if (!a.menuMethod.empty() || a.id == -1) return a.menuMethod;
    auto d = Registry::shared().defaults();
    return d->menuMethod;                                  // written only by DR ON MENU(-1), under its lock
}

// ---- call context -----------------------------------------------------------------------------

namespace detail {

double number(const Value& v) {
    if (auto* i = std::get_if<std::int32_t>(&v.v)) return *i;
    if (auto* d = std::get_if<double>(&v.v)) return *d;
    if (auto* s = std::get_if<std::string>(&v.v)) { double d = 0; return json::parseNumber(*s, d) ? d : 0; }
    return 0;
}
std::string textOf(const Value& v) {
    if (auto* s = std::get_if<std::string>(&v.v)) return *s;
    return "";
}
std::int32_t Ctx::i(std::size_t k) const {
    if (k >= args.size()) return 0;
    double v = std::trunc(number(args[k]));
    return !(v > -2147483649.0 && v < 2147483648.0) ? -2147483647 - 1 : std::int32_t(v);
}
double Ctx::d(std::size_t k) const {
    double v = k < args.size() ? number(args[k]) : 0;
    if (!std::isfinite(v)) fail(Err::outOfRange);            // infinity and "not a number" fit nowhere
    return v;
}
std::string Ctx::s(std::size_t k) const { return k < args.size() ? textOf(args[k]) : std::string(); }
PictureValue Ctx::picture(std::size_t k) const {
    if (k < args.size()) {
        if (auto* p = std::get_if<PictureValue>(&args[k].v)) return *p;
        if (auto* b = std::get_if<Bytes>(&args[k].v)) return {*b, ""};
    }
    return {};
}
std::string Ctx::json(std::size_t k) const {
    if (k < args.size()) if (auto* j = std::get_if<JsonText>(&args[k].v)) return j->utf8;
    return "";
}
void Ctx::out(int index, Value v) {
    for (auto& o : r.outputs) if (o.first == index) { o.second = std::move(v); return; }
    r.outputs.emplace_back(index, std::move(v));
}
void Ctx::undefinedOutputs() {
    for (std::size_t k = 0; k < info.parameters.size(); ++k) {
        if (!info.parameters[k].output) continue;
        if (info.parameters[k].token == 'L') out(int(k), {kUndefined});
        else if (info.parameters[k].token == '8') out(int(k), {double(kUndefined)});
    }
}
void Ctx::open(std::int32_t id) {
    unlock();
    area = Registry::shared().get(id);
    if (!area) fail(Err::badArea);
    lock = std::unique_lock(area->mutex);
}
static double coordinate(double pt) { require(std::isfinite(pt) && std::fabs(pt) <= 1e6, Err::badCoordinates); return pt; }
double Ctx::x(double v) { return coordinate(set().origin.x + v * unit()); }
double Ctx::y(double v) { return coordinate(set().origin.y + v * unit()); }
void Ctx::edit(const std::function<void(Document&)>& fn) {
    check(doc().transact(info.name, [&](Document& d) { fn(d); return Err::ok; }));
}

}  // namespace detail

static const std::vector<Handler>& handlers() {
    static const auto table = [] {
        std::vector<Handler> v(commandTable().size() + 2, nullptr);
        for (auto list : {areaHandlers(), objectHandlers(), attributeHandlers(), fileHandlers(), pdfHandlers()})
            for (const Entry& e : list) if (auto* c = findCommand(e.name)) v[std::size_t(c->selector)] = e.run;
        return v;
    }();
    return table;
}

Err detail::invoke(Host& host, const char* command, const std::vector<Value>& args, Value* result) {
    CallResult r;
    const CommandInfo* info = findCommand(command);
    if (!info) return Err::badCommand;
    Handler h = handlers()[std::size_t(info->selector)];
    if (!h) return Err::disabled;
    try {
        Ctx c{host, *info, args, r, {}, {}};
        h(c);
    } catch (const Fail& f) { return f.code; } catch (const std::bad_alloc&) { return Err::memory; }
    if (result) *result = std::move(r.result);
    return r.error;
}

CallResult call(Host& host, int selector, std::span<const Value> args) {
    CallResult r;
    std::int32_t process = host.process(), areaId = 0;
    const auto& table = handlers();
    if (selector < 2 || selector >= int(table.size())) { r.error = Err::disabled; return r; }
    const CommandInfo& info = commandTable()[std::size_t(selector - 2)];
    bool isError = info.selector == 4;                      // DR Error reports, and does not change it
    std::string text;
    std::shared_ptr<Area> area;
    try {
        Ctx c{host, info, args, r, {}, {}};
        if (!isError) setLastError(process, Err::ok, "");
        try {
            if (!info.threadSafe && !host.mayUseInterface()) fail(Err::disabled);
            Handler h = table[std::size_t(selector)];
            if (!h) fail(Err::disabled);
            h(c);
            if (r.error != Err::ok) text = errorMessage(r.error);
        } catch (const Fail& f) {
            r.error = f.code;
            text = f.text.empty() ? errorMessage(f.code) : f.text;
        } catch (const std::bad_alloc&) {
            r.error = Err::memory;
            text = errorMessage(r.error);
        }
        if (c.area) { area = c.area; areaId = area->id; }
        if (r.error != Err::ok && std::holds_alternative<std::monostate>(r.result.v)) {
            // Creators return 0 on failure (the handler sets it); other functions the undefined value.
            if (info.returns == 'L') r.result.v = kUndefined;
            else if (info.returns == '8') r.result.v = double(kUndefined);
            else if (info.returns == 'T') r.result.v = std::string();
        }
        c.unlock();
        if (area && area->bind) bindOut(host, area);
        if (area && r.error == Err::ok) host.redraw(*area);
    } catch (const std::exception& e) {
        r.error = Err::misc;
        text = e.what();
    } catch (...) {
        r.error = Err::misc;
        text = errorMessage(r.error);
    }
    if (isError) return r;
    setLastError(process, r.error, text);
    if (r.error == Err::ok) return r;
    std::string method;
    {
        std::lock_guard g(globalMutex());
        auto& s = processes()[process];
        if (!s.inMethod && !s.method.empty()) { s.inMethod = true; method = s.method; }
    }
    if (!method.empty()) {                                  // once per failure, never from inside itself
        Value v[] = {{areaId}, {std::int32_t(r.error)}, {text}};
        try { host.callMethod(method, v); } catch (...) {}
        std::lock_guard g(globalMutex());
        auto& s = processes()[process];
        s.inMethod = false;
        s.error = r.error;
        s.text = text;
    }
    return r;
}

// ---- menus and attributes tables, used by other files -------------------------------------------

namespace detail {
const char* menuName(std::int32_t code) {
    for (const auto& m : kMenus) if (code >= m.first && code <= m.last) return m.name;
    return nullptr;
}
std::uint32_t lockMask() { return kLockMask; }
int attributeCount() { return int(std::size(kAttributes)); }
bool modifiable(int code) { return code >= 0 && code < attributeCount() && kAttributes[code].modifiable; }
bool searchable(int code) { return code >= 0 && code < attributeCount() && kAttributes[code].searchable; }
char attributeType(int code) { return kAttributes[code].type; }
}  // namespace detail

}  // namespace dr
