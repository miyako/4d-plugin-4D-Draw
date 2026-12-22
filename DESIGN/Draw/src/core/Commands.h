// The DR language on the core, without the 4D SDK. The plugin and drawctl both call this.
#pragma once
#include "Document.h"
#include <atomic>
#include <mutex>
#include <span>

namespace dr {

struct Value;
using Array = std::vector<double>;
using TextArray = std::vector<std::string>;
struct PictureValue { Bytes bytes; std::string mime; };
struct JsonText { std::string utf8; };                    // Object parameters and results
struct Value {
    std::variant<std::monostate, std::int32_t, double, std::string, Array, TextArray, PictureValue, Bytes, JsonText> v;
};

struct Area {
    std::mutex mutex;
    AreaId id = 0;
    enum class Kind { offscreen, form, window } kind = Kind::offscreen;
    Document document;
    std::string name, menuMethod, optionsJson;
    std::int32_t eventMask = 8, lastEvent = 0, autosaveTable = 0, autosaveField = 0;
    double zoom = 100, viewWidth = 0, viewHeight = 0;
    Point scroll;
    std::optional<Point> lastClick;
    bool enterable = true, updating = true, expert = false, buttonAllowed = true;
    std::vector<std::int32_t> expertDisabled;
    std::optional<std::vector<Vertex>> pendingPolygon;
    std::vector<std::int32_t> pendingEvents;              // delivered after the lock is released
    struct Edit { ObjectId object = 0; std::int32_t first = 0, last = 0; };
    std::optional<Edit> edit;                             // UTF-16, first = position - 1
};

class Registry {
public:
    static Registry& shared();
    AreaId create(Area::Kind);
    std::shared_ptr<Area> get(AreaId);                    // -1 returns the default area
    Err destroy(AreaId);
    std::vector<AreaId> ids();
};

// Everything the core needs from its host. drawctl supplies a headless one.
class Host {
public:
    virtual ~Host() = default;
    virtual std::int32_t process() = 0;
    virtual bool mayUseInterface() = 0;                   // false in a preemptive process
    virtual Result<std::string> evaluate(const Reference&) = 0;
    virtual Result<PictureValue> pictureField(std::int32_t table, std::int32_t field) = 0;
    virtual Err writeField(std::int32_t table, std::int32_t field, const Value&) = 0;
    virtual Result<Value> readField(std::int32_t table, std::int32_t field) = 0;
    virtual Result<Bytes> readFile(const std::string& path) = 0;
    virtual Err writeFile(const std::string& path, const Bytes&) = 0;   // atomic replace
    virtual Result<std::string> chooseFile(bool save, std::string& type) = 0;
    virtual void callMethod(const std::string& name, std::span<const Value>) = 0;
};

struct CommandInfo { const char* name; int selector, minArgs, maxArgs; bool threadSafe; };
const CommandInfo* findCommand(std::string_view name);    // case-insensitive
std::span<const CommandInfo> commandTable();              // generated from commands.json

struct CallResult { Err error = Err::ok; Value result; std::vector<std::pair<int, Value>> outputs; };

// The single entry point. args are 0-based; outputs carry the 0-based parameter index.
// Records the error for host.process(); never throws.
CallResult call(Host&, int selector, std::span<const Value> args);

Err lastError(std::int32_t process);
std::string errorMessage(Err);
void processClosed(std::int32_t process);

}  // namespace dr
