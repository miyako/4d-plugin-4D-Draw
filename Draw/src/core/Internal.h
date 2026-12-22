// Shared by the command files. Failures travel as Fail; call() turns them into codes.
#pragma once
#include "Commands.h"
#include "Geometry.h"
#include "Services.h"
#include "Text.h"

namespace dr::detail {

struct Fail { Err code; std::string text; };
[[noreturn]] inline void fail(Err e, std::string text = {}) { throw Fail{e, std::move(text)}; }
inline void require(bool ok, Err e) { if (!ok) fail(e); }
inline void check(Err e) { if (e != Err::ok) fail(e); }
template <class T> T take(Result<T> r) { if (!r) fail(r.error); return std::move(r.value); }

using Ids = std::vector<ObjectId>;

struct Ctx {
    Host& host;
    const CommandInfo& info;
    std::span<const Value> args;
    CallResult& r;
    std::shared_ptr<Area> area;
    std::unique_lock<std::mutex> lock;
    bool given(std::size_t i) const { return i < args.size() && !std::holds_alternative<std::monostate>(args[i].v); }
    std::int32_t i(std::size_t) const;
    double d(std::size_t) const;
    std::string s(std::size_t) const;
    PictureValue picture(std::size_t) const;
    std::string json(std::size_t) const;

    void out(int index, Value v);                         // the last value set wins
    void undefinedOutputs();                              // -32000 in every numeric output
    void result(Value v) { r.result = std::move(v); }

    void open(std::int32_t id);                           // locks the area, or fails with 1
    void open() { open(i(0)); }
    void unlock() { if (lock.owns_lock()) lock.unlock(); }
    void relock() { if (!lock.owns_lock()) lock.lock(); }
    Document& doc() { return area->document; }
    const Settings& set() { return area->document.state().settings; }

    // Units: base units <-> points.
    double unit() { return set().ruler.pointsPerBase(); }
    double x(double v);                                   // fail 62 on nonsense
    double y(double v);
    double fromX(double pt) { return (pt - set().origin.x) / unit(); }
    double fromY(double pt) { return (pt - set().origin.y) / unit(); }

    Ids scope(std::int32_t s) { return take(doc().resolve(s)); }
    void edit(const std::function<void(Document&)>&);     // one undo step named after the command
};

using Handler = void (*)(Ctx&);
struct Entry { const char* name; Handler run; };
std::span<const Entry> areaHandlers();
std::span<const Entry> objectHandlers();
std::span<const Entry> attributeHandlers();
std::span<const Entry> fileHandlers();
std::span<const Entry> pdfHandlers();

// ---- objects ---------------------------------------------------------------------------------
Object object(Document&, ObjectId);                       // a copy to edit; fails with 2
void put(Document&, Object);
Ids leaves(const Document&, const Ids&);                  // groups replaced by their members
bool locked(const Document&, ObjectId, int attribute);
void layout(Object&, bool values);                        // height of a variable text frame
Rect inkBounds(const Object&);                            // boundary with line width and endmarks
Rect unionBounds(const Document&, const Ids&);
Ids append(Document&, const Snapshot&, double dx, double dy, bool trusted);   // new IDs
Snapshot subset(const Document&, const Ids&);
ObjectId addPicture(Document&, Resource, Point topLeft);
void setTrusted(Snapshot&);
Snapshot freshSnapshot();                                 // default document
void applyDefaults(const Defaults&, Object&);

// Arrangement, shared by commands and menus.
ObjectId group(Document&, const Ids&);
bool ungroup(Document&, const Ids&, int level);           // false: every group is locked
void align(Document&, const Ids&, int horizontal, int vertical);
void restack(Document&, const Ids&, int how);             // 1 front, 2 back, 3 forward, 4 backward
void removeObjects(Document&, const Ids&);                // fails with 38 when all are locked
void changeText(Document&, const Ids&, const Area::Edit*, std::optional<TextStyle>* typing, int lock, const std::function<void(TextStyle&)>&);

// ---- attributes (codes of model.json) ----------------------------------------------------------
struct Units { double unit = 72; Point origin; double scale = 1; };   // scale: multiplies base units
Units units(const Settings&, bool scaleUnits);
bool textAttribute(int code);                             // 3 and 23
std::optional<Value> attribute(const Document&, const Object&, int code, const Units&);
int lockOf(int code);                                     // -1: never locked
Err setAttribute(Document&, Object&, int code, const Value&, const Units&);
Err setDefault(Settings&, int code, const Value&, const Units&);
bool same(const Value&, const Value&);
Value mixedValue(int code);
double number(const Value&);
std::string textOf(const Value&);

// ---- fonts and colours -------------------------------------------------------------------------
std::int32_t fontNumber(const std::string& family);       // -1 when it is not installed
std::int32_t fontNumberOf(const std::string& family);     // for a family in a document, installed or not
std::string fontName(std::int32_t number);
std::int32_t indexToColor(std::int32_t index);
std::int32_t colorToIndex(std::int32_t color);
bool validColor(std::int32_t);

// ---- pages and print jobs ----------------------------------------------------------------------
PrintRequest printRequest(const Snapshot&, Layer);
void queuePrint(std::int32_t process, bool start);
Err submitPrint(Host&, PrintRequest);
Err flushPrint(Host&);

// ---- files -------------------------------------------------------------------------------------
std::string fileType(std::string type);                   // 4dw png svg pdf jpeg; fails with 52
void loadInto(Area&, const Bytes&, const std::string& type, bool append, bool trusted);   // the area is locked
Bytes exportBytes(Area&, const std::string& type, const Ids* only, const EncodeOptions&);
Ids pasteInto(Area&, const PictureValue&, double offset);
ObjectId pasteText(Area&, const std::string&);
void newDrawing(Area&);

// ---- text editing ------------------------------------------------------------------------------
Displayed shown(const Document&, const Text&);
std::u16string visibleText(const Document&, const Object&);  // with the rules of live data; empty for other types
bool visible(const Document&, const Object& topLevel);       // neither hidden nor hidden by a rule
void clusterRange(const Displayed&, const Text&, std::int32_t& first, std::int32_t& last);   // content positions
std::optional<Area::Edit> currentEdit(Area&);             // checked against the document

Err invoke(Host&, const char* command, const std::vector<Value>& args, Value* result = nullptr);   // no error state, no ON ERROR
double gridStep(const Settings&);                         // points
const std::vector<std::int32_t>& menuSizes();             // the sizes behind 9001...
inline constexpr std::int32_t kRedo = 2002;               // the editor's own code; not in the contract
std::string menuText(std::int32_t code, const std::string& language, const Area&);   // as the menu shows it
std::map<std::int32_t, std::pair<std::int32_t, std::int32_t>> activeBind(const Area&);   // attribute -> table, field
void forgetBinds(std::int32_t process);
void forgetPrint(std::int32_t process);
const char* menuName(std::int32_t code);                  // English; null for an unknown code
std::uint32_t lockMask();
int attributeCount();
bool modifiable(int code);
bool searchable(int code);
char attributeType(int code);                             // L I R T
void setErrorMethod(std::int32_t process, std::string);
void setEventMethod(std::string);
GlobalPreferences& preferences();
std::mutex& globalMutex();
void setLastError(std::int32_t process, Err, std::string text);

}  // namespace dr::detail
