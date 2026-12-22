// The DR language on the core, without the 4D SDK. The plugin and drawctl both call this.
#pragma once
#include "Document.h"
#include "Scene.h"
#include <atomic>
#include <map>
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

// Area options (DR SET AREA OPTIONS). Never saved with the document.
struct AreaOptions {
    std::string appearance = "auto", canvas = "paper", language = "auto", pictureFormat = "png", expressions = "trusted";
    double pictureScale = 2;
    std::int32_t bitmapDpi = 300, undoLevels = 100;
};

inline constexpr std::int32_t kToolCount = 10;            // 10: connector, since 1.1

struct PendingPdf { Bytes file; std::string password; std::vector<Point> pages; };   // pages is empty while a password is missing

struct Area {
    std::mutex mutex;
    AreaId id = 0;
    enum class Kind { offscreen, form, window } kind = Kind::offscreen;
    Document document;
    std::string name, menuMethod;
    AreaOptions options;
    std::int32_t eventMask = 8, lastEvent = 0, autosaveTable = 0, autosaveField = 0;
    double zoom = 100, viewWidth = 0, viewHeight = 0;
    Point scroll{-54, -54};                               // document point at the canvas's top left
    Point canvas;                                         // the canvas's top left inside the area, points
    std::optional<Point> lastClick;
    bool enterable = true, updating = true, expert = false, buttonAllowed = true;
    std::vector<std::int32_t> expertDisabled;
    std::optional<std::vector<Vertex>> pendingPolygon;
    std::vector<std::int32_t> pendingEvents;              // delivered after the lock is released
    struct Edit { ObjectId object = 0; std::int32_t first = 0, last = 0; };
    std::optional<Edit> edit;                             // UTF-16 offsets in the content; first == last is a caret
    std::optional<TextStyle> typing;                      // style of the next typed character at a caret
    std::int32_t tool = 1;                                // tool code 1 to kToolCount
    enum class Mode { select, reshape, rotate } mode = Mode::select;
    std::int32_t panel = 0;                               // menu code of a panel the editor must open
    std::shared_ptr<PendingPdf> pdf;                      // the file that panel 1015 is about
    std::string path, pathType;                           // the file behind Save
    std::int32_t bind = 0, bindProcess = 0;               // active bind
    std::map<std::int32_t, Value> bound;                  // last value exchanged per attribute
    std::uint64_t redraws = 0;                            // DR REDRAW: draw once, even when updating is off
    bool selectionTouched = false;
    std::int32_t deactivatedTable = 0;
    void event(std::int32_t code);                        // queues it when the filter allows it
};

class Registry {
public:
    static Registry& shared();
    AreaId create(Area::Kind);
    std::shared_ptr<Area> get(AreaId);                    // -1 returns the default area
    Err destroy(AreaId);
    std::vector<AreaId> ids();
    void clear();                                         // tests and the reset operation of drawctl
    std::shared_ptr<Area> defaults();
private:
    std::mutex mutex_;
    std::map<AreaId, std::shared_ptr<Area>> areas_;
    std::shared_ptr<Area> default_;
    AreaId next_ = 1;
};

struct FieldInfo { std::string table, field; enum class Kind { text, number, date, time, boolean, picture, blob, object, other } kind = Kind::other; };
struct PrintRequest {
    std::vector<Scene> pages;                             // each page's scene.area is the part of the document it shows
    double paperWidth = 612, paperHeight = 792, left = 36, top = 36;
    bool cancellable = false, dialog = false;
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

    // The rest has defaults for hosts without a database or a screen.
    virtual Result<FieldInfo> fieldInfo(std::int32_t table, std::int32_t field);
    virtual bool tableExists(std::int32_t table);
    virtual std::int32_t tableCount() { return 0; }
    virtual std::int32_t fieldCount(std::int32_t) { return 0; }
    virtual Err eachRecord(std::int32_t table, const std::function<Err()>&);  // restores the current record
    virtual std::optional<Point> mouse(const Area&) { return {}; }            // area-local points
    virtual Result<PictureValue> clipboard();
    virtual Err setClipboard(const PictureValue&) { return Err::disabled; }
    virtual std::string clipboardText() { return {}; }
    virtual void setClipboardText(const std::string&) {}
    virtual Err print(const PrintRequest&) { return Err::disabled; }
    virtual std::optional<Page> paper() { return {}; }                        // 4D's current page setup
    virtual Result<std::int32_t> pageSetup() { return {0, Err::disabled}; }   // 4D's own dialog
    virtual std::string templatePath(const std::string&) { return {}; }
    virtual std::string language() { return "en"; }
    virtual void setOk(bool) {}
    virtual void redraw(const Area&) {}
    virtual void openFullWindow(const std::shared_ptr<Area>&) {}
};

struct ParameterInfo { const char* name; char token; bool output; };      // token: L 8 T P Y J
struct CommandInfo {
    const char* name; int selector, minArgs, maxArgs; bool threadSafe;
    std::span<const ParameterInfo> parameters;
    char returns;                                         // 0, or L 8 T P J O
};
const CommandInfo* findCommand(std::string_view name);    // case-insensitive
std::span<const CommandInfo> commandTable();              // generated from commands.json

struct CallResult { Err error = Err::ok; Value result; std::vector<std::pair<int, Value>> outputs; };

// The single entry point. args are 0-based; outputs carry the 0-based parameter index.
// Records the error for host.process(); never throws.
CallResult call(Host&, int selector, std::span<const Value> args);

Err lastError(std::int32_t process);
std::string lastErrorText(std::int32_t process);

// Menu commands: the user interface and DR DO COMMAND both come here. No lock may be held.
// Codes that need a dialog set area.panel, which the editor opens.
Err runMenu(Host&, const std::shared_ptr<Area>&, std::int32_t code);
struct MenuState { bool known = false, checked = false, enabled = false; };
MenuState menuState(const Area&, std::int32_t code);      // the area must be locked
bool isPanelCode(std::int32_t code);

// Host services on areas. No lock may be held.
Rect visibleRect(const Area&);                            // document points; the whole document offscreen
void scrollTo(Area&, Point topLeft);                      // clamped
void zoomTo(Area&, double percent, Point keep, bool centre);
void deliverEvents(Host&, const std::shared_ptr<Area>&, const std::function<void(std::int32_t event)>& deliver);
void refreshReferences(Host&, const std::shared_ptr<Area>&);
void bindOut(Host&, const std::shared_ptr<Area>&);        // selection -> fields
void bindIn(Host&, const std::shared_ptr<Area>&);         // fields -> selection
Err printMerge(Host&, const std::shared_ptr<Area>&, std::int32_t table, bool message, bool dialog);
Err loadBytes(Host&, const std::shared_ptr<Area>&, const Bytes&, const std::string& path, bool trusted);   // any supported type
Result<PictureValue> areaPicture(const std::shared_ptr<Area>&, std::int32_t scope, std::int32_t saveMethod);
Err saveToField(Host&, const std::shared_ptr<Area>&, std::int32_t scope, std::int32_t table, std::int32_t field, std::int32_t saveMethod);
Err loadFromField(Host&, const std::shared_ptr<Area>&, std::int32_t table, std::int32_t field);
std::string eventMethod();                                // DR ON EVENT
std::string menuMethod(const Area&);                      // DR ON MENU, the area's or the one for all
std::string errorMessage(Err);
void processClosed(std::int32_t process);
std::string applicationFont();

struct GlobalPreferences { std::int32_t write = 1, read = 1, selection = 1, grid = 1; std::string horizontal = "H", vertical = "V"; };
GlobalPreferences globalPreferences();

}  // namespace dr
