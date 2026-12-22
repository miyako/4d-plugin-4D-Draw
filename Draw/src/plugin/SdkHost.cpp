#include "SdkHost.h"
#include "EntryPoints.h"
#include "PrivateTypes.h"
#include "../cli/Files.h"
#include "../core/Format.h"
#include "../core/Services.h"
#include "../core/Strings.h"
#include "../core/Text.h"
#include "../render/Renderer.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace dr::plugin {

namespace {
namespace cmd {                                   // 4D command numbers
enum : PA_long32 {
    convertPicture = 1002, databaseLocalization = 1009, get4DFolder = 485, getPrintOption = 734, setPrintOption = 733,
    printSettings = 106, printableMargin = 711, printableArea = 703, currentPrinter = 788, selectDocument = 905,
    processInfo = 1843, jsonParse = 1218, formulaFromString = 1601, mousePosition = 468,
};
}
std::thread::id gMain;
constexpr PA_long32 kServerType = 0x34445254, kServerCreator = 0x34444452;     // '4DRT', '4DDR'
const std::string kServer = "4dserver:";          // a template on 4D Server, for readFile and writeFile

std::string environment(const char* name) { const char* v = std::getenv(name); return v ? v : ""; }
std::string extension(const std::string& path) {
    auto dot = path.rfind('.'), sep = path.find_last_of("/\\:");
    return dot == std::string::npos || (sep != std::string::npos && dot < sep) ? std::string() : lower(path.substr(dot + 1));
}
std::string twoDigits(int v) { return (v < 10 ? "0" : "") + std::to_string(v); }
}  // namespace

bool tracing() { static const bool on = std::getenv("DR_TRACE") != nullptr; return on; }

// ---- conversions -----------------------------------------------------------------------------------------------

std::string utf8(const PA_Unichar* s, PA_long32 n) { return s && n > 0 ? toUtf8(std::u16string_view(reinterpret_cast<const char16_t*>(s), std::size_t(n))) : std::string(); }
std::string utf8(PA_Unistring& u) { return utf8(PA_GetUnistring(&u), PA_GetUnistringLength(&u)); }

Var Var::number(std::int32_t n) { Var v = of(eVK_Longint); PA_SetLongintVariable(&v.v_, n); return v; }
Var Var::real(double n) { Var v = of(eVK_Real); PA_SetRealVariable(&v.v_, n); return v; }
Var Var::text(const std::string& s) {
    std::u16string w = toUtf16(s);
    PA_Unistring u = PA_CreateUnistring(unichars(w));
    Var v = of(eVK_Unistring);
    PA_SetStringVariable(&v.v_, &u);              // the variable owns it now
    return v;
}
Var Var::object(PA_ObjectRef o) { PA_Variable v{}; PA_SetObjectVariable(&v, o); return Var(v); }
double Var::toNumber() const {
    switch (kind()) {
        case eVK_Longint: case eVK_Integer: return PA_GetLongintVariable(v_);
        case eVK_Real: return PA_GetRealVariable(v_);
        case eVK_Boolean: return PA_GetBooleanVariable(v_) ? 1 : 0;
        case eVK_Time: return PA_GetTimeVariable(v_) / 1000.0;
        default: return 0;
    }
}
std::string Var::toText() const {
    if (kind() != eVK_Unistring && kind() != eVK_Text) return {};
    PA_Unistring u = PA_GetStringVariable(v_);
    return utf8(u);
}
Var run4D(PA_long32 command, std::vector<Var>& args) {
    std::vector<PA_Variable> v;
    for (auto& a : args) v.push_back(a.raw());
    PA_Variable r = PA_ExecuteCommandByID(command, v.empty() ? nullptr : v.data(), short(v.size()));
    for (std::size_t i = 0; i < args.size(); ++i) args[i].raw() = v[i];         // output parameters
    return Var(r);
}
Var run4D(PA_long32 command) { std::vector<Var> none; return run4D(command, none); }

static Bytes representation(PA_Picture p, PA_long32 index) {
    Bytes b;
    PA_Handle h = PA_NewHandle(0);
    PA_Unistring type = PA_GetPictureData(p, index, h);
    if (PA_GetLastError() == eER_NoErr) {
        if (PA_long32 n = PA_GetHandleSize(h); n > 0) {
            auto* d = reinterpret_cast<std::uint8_t*>(PA_LockHandle(h));
            b.assign(d, d + n);
            PA_UnlockHandle(h);
        }
    }
    PA_DisposeUnistring(&type);
    PA_DisposeHandle(h);
    return b;
}
static PA_long32 find(PA_Picture p, std::initializer_list<const char*> types) {
    PA_long32 best = 0;
    std::size_t rank = types.size();
    for (PA_long32 i = 1; i < 64; ++i) {
        PA_Unistring u = PA_GetPictureData(p, i, nullptr);
        if (PA_GetLastError() != eER_NoErr) break;
        std::string t = utf8(u);
        PA_DisposeUnistring(&u);
        std::size_t k = 0;
        for (const char* name : types) { if (k < rank && t.rfind(name, 0) == 0) { rank = k; best = i; } ++k; }
    }
    return best;
}
Bytes pictureBytes(PA_Picture p) {
    if (!p) return {};
    if (PA_long32 i = find(p, {".svg", ".png", ".jpg", ".jpeg"})) return representation(p, i);
    std::vector<Var> a;
    a.push_back(Var::of(eVK_Picture));
    PA_SetPictureVariable(&a[0].raw(), PA_DuplicatePicture(p, 0));
    a.push_back(Var::text(".png"));
    run4D(cmd::convertPicture, a);
    PA_Picture q = PA_GetPictureVariable(a[0].raw());
    PA_long32 i = q ? find(q, {".png"}) : 0;
    return i ? representation(q, i) : Bytes{};
}
PA_Picture makePicture(const Bytes& b) { return b.empty() ? nullptr : PA_CreatePicture(const_cast<std::uint8_t*>(b.data()), PA_long32(b.size())); }

PA_ObjectRef parseObject(const std::string& json) {
    std::vector<Var> a;
    a.push_back(Var::text(json));
    Var r = run4D(cmd::jsonParse, a);
    if (r.kind() != eVK_Object) return nullptr;
    PA_Variable v = r.release();                  // the caller owns the object
    return PA_GetObjectVariable(v);
}
std::string objectText(PA_ObjectRef o) {
    if (!o) return {};
    PA_Variable v{};
    PA_SetObjectVariable(&v, o);                  // borrowed: not cleared
    PA_Unistring u = PA_JsonStringify(v, 0);
    std::string s = utf8(u);
    PA_DisposeUnistring(&u);
    return s;
}

// ---- processes and methods ---------------------------------------------------------------------------------------

void start() { gMain = std::this_thread::get_id(); }

bool cooperative() {
    if (std::this_thread::get_id() == gMain) return true;
    std::vector<Var> a;
    a.push_back(Var::number(PA_GetCurrentProcessNumber()));
    Var info = run4D(cmd::processInfo, a);
    if (info.kind() != eVK_Object) return false;  // unknown: as in a preemptive process
    std::u16string key = u"preemptive";
    PA_Unistring k = PA_CreateUnistring(unichars(key));
    PA_Variable p = PA_GetObjectProperty(PA_GetObjectVariable(info.raw()), &k);
    bool ok = PA_GetLastError() == eER_NoErr && PA_GetVariableKind(p) == eVK_Boolean && !PA_GetBooleanVariable(p);
    PA_DisposeUnistring(&k);
    return ok;
}

bool runOnMainThread(const std::function<void()>& fn) {
    if (std::this_thread::get_id() == gMain) { fn(); return true; }
    struct Call { const std::function<void()>& fn; bool ran; } call{fn, false};
    PA_RunInMainProcess([](void* p) {
        auto* c = static_cast<Call*>(p);
        try { c->fn(); c->ran = true; } catch (...) {}                           // nothing may cross 4D
    }, &call);
    return call.ran;
}

bool callMethod(const std::string& name, std::span<const Value> values) {
    if (name.empty()) return false;
    std::u16string n = toUtf16(name);
    PA_long32 id = PA_GetMethodID(unichars(n));
    if (id <= 0) return false;
    std::vector<Var> a;
    for (const Value& v : values) {
        if (auto* i = std::get_if<std::int32_t>(&v.v)) a.push_back(Var::number(*i));
        else if (auto* s = std::get_if<std::string>(&v.v)) a.push_back(Var::text(*s));
        else if (auto* d = std::get_if<double>(&v.v)) a.push_back(Var::real(*d));
    }
    std::vector<PA_Variable> raw;
    for (auto& v : a) raw.push_back(v.raw());
    Var result(PA_ExecuteMethodByID(id, raw.empty() ? nullptr : raw.data(), short(raw.size())));
    for (std::size_t i = 0; i < a.size(); ++i) a[i].raw() = raw[i];
    return true;
}

SdkHost& host() { static SdkHost h; return h; }

// ---- fields ---------------------------------------------------------------------------------------------------------

static PA_FieldKind fieldKind(std::int32_t t, std::int32_t f) {
    PA_FieldKind kind = eFK_InvalidFieldKind;
    short length = 0;
    char indexed = 0;
    PA_long32 attributes = 0;
    if (t < 1 || t > PA_CountTables() || f < 1 || f > PA_CountFields(short(t))) return kind;
    PA_GetFieldProperties(short(t), short(f), &kind, &length, &indexed, &attributes);
    if (tracing() && PA_GetLastError() != eER_NoErr) std::fprintf(stderr, "DR field %d,%d kind %d: %d\n", t, f, int(kind), int(PA_GetLastError()));
    return PA_GetLastError() == eER_NoErr ? kind : eFK_InvalidFieldKind;
}
static std::string name32(void (*get)(short, short, PA_Unichar*), short t, short f) {
    PA_Unichar b[256] = {};
    get(t, f, b);
    PA_long32 n = 0;
    while (n < 255 && b[n]) ++n;
    return utf8(b, n);
}
Result<FieldInfo> SdkHost::fieldInfo(std::int32_t t, std::int32_t f) {
    PA_FieldKind k = fieldKind(t, f);
    if (k == eFK_InvalidFieldKind) return {{}, Err::badTableField};
    FieldInfo i;
    i.table = name32([](short a, short, PA_Unichar* n) { PA_GetTableName(a, n); }, short(t), 0);
    i.field = name32([](short a, short b, PA_Unichar* n) { PA_GetFieldName(a, b, n); }, short(t), short(f));
    using K = FieldInfo::Kind;
    switch (k) {
        case eFK_AlphaField: case eFK_TextField: i.kind = K::text; break;
        case eFK_RealField: case eFK_IntegerField: case eFK_LongintField: case eFK_Long8: case eFK_FloatField: i.kind = K::number; break;
        case eFK_DateField: i.kind = K::date; break;
        case eFK_TimeField: i.kind = K::time; break;
        case eFK_BooleanField: i.kind = K::boolean; break;
        case eFK_PictureField: i.kind = K::picture; break;
        case eFK_BlobField: i.kind = K::blob; break;
        case eFK_ObjectField: i.kind = K::object; break;
        default: i.kind = K::other;
    }
    return {i};
}
static double numericField(short t, short f, PA_FieldKind k) {
    switch (k) {
        case eFK_IntegerField: return PA_GetIntegerField(t, f);
        case eFK_LongintField: return PA_GetLongintField(t, f);
        case eFK_BooleanField: return PA_GetBooleanField(t, f) ? 1 : 0;
        case eFK_TimeField: return PA_GetTimeField(t, f);
        default: return PA_GetRealField(t, f);
    }
}
static std::string stringField(short t, short f) {
    PA_Unistring u = PA_GetStringField(t, f);
    std::string s = utf8(u);
    PA_DisposeUnistring(&u);
    return s;
}
Result<Value> SdkHost::readField(std::int32_t table, std::int32_t field) {
    PA_FieldKind k = fieldKind(table, field);
    short t = short(table), f = short(field);
    switch (k) {
        case eFK_InvalidFieldKind: return {{}, Err::badTableField};
        case eFK_AlphaField: case eFK_TextField: return {{stringField(t, f)}};
        case eFK_BlobField: {
            Bytes b(std::size_t(std::max<PA_long32>(0, PA_GetBlobField(t, f, nullptr))));
            if (!b.empty()) PA_GetBlobField(t, f, b.data());
            return {{b}};
        }
        case eFK_ObjectField: return {{JsonText{objectText(PA_GetObjectField(t, f))}}};
        case eFK_PictureField: case eFK_SubfileField: return {{}, Err::badFieldType};
        case eFK_DateField: {
            short d = 0, m = 0, y = 0;
            PA_GetDateField(t, f, &d, &m, &y);
            return {{y || m || d ? std::to_string(y) + "-" + twoDigits(m) + "-" + twoDigits(d) : std::string()}};
        }
        default: return {{numericField(t, f, k)}};
    }
}
Err SdkHost::writeField(std::int32_t table, std::int32_t field, const Value& v) {
    PA_FieldKind k = fieldKind(table, field);
    if (k == eFK_InvalidFieldKind) return Err::badTableField;
    short t = short(table), f = short(field);
    double n = 0;
    bool number = true;
    if (auto* i = std::get_if<std::int32_t>(&v.v)) n = *i;
    else if (auto* d = std::get_if<double>(&v.v)) n = *d;
    else number = false;
    const auto* s = std::get_if<std::string>(&v.v);
    switch (k) {
        case eFK_PictureField: {
            auto* p = std::get_if<PictureValue>(&v.v);
            if (!p) return Err::badFieldType;
            PA_Picture pict = makePicture(p->bytes);
            if (!pict) return Err::pictureNotCreated;
            PA_SetPictureField(t, f, pict);       // the field takes the picture
            break;
        }
        case eFK_BlobField: {
            auto* b = std::get_if<Bytes>(&v.v);
            if (!b) return Err::badFieldType;
            PA_SetBlobField(t, f, const_cast<std::uint8_t*>(b->data()), PA_long32(b->size()));
            break;
        }
        case eFK_ObjectField: {
            auto* j = std::get_if<JsonText>(&v.v);
            PA_ObjectRef o = j ? parseObject(j->utf8) : nullptr;
            if (!o) return Err::badFieldType;
            PA_SetObjectField(t, f, o);
            break;
        }
        case eFK_AlphaField: case eFK_TextField: {
            std::u16string w = toUtf16(s ? *s : number ? formatValue(n, "") : std::string());
            if (!s && !number) return Err::badFieldType;
            PA_Unistring u = PA_CreateUnistring(unichars(w));
            PA_SetStringField(t, f, &u);
            break;
        }
        case eFK_BooleanField: if (!number) return Err::badFieldType; PA_SetBooleanField(t, f, n != 0); break;
        case eFK_IntegerField: if (!number) return Err::badFieldType; PA_SetIntegerField(t, f, short(n)); break;
        case eFK_LongintField: if (!number) return Err::badFieldType; PA_SetLongintField(t, f, PA_long32(n)); break;
        case eFK_RealField: case eFK_FloatField: case eFK_Long8: if (!number) return Err::badFieldType; PA_SetRealField(t, f, n); break;
        default: return Err::badFieldType;
    }
    if (PA_ErrorCode e = PA_GetLastError(); e != eER_NoErr) {                     // no current record, or a locked one
        if (tracing()) std::fprintf(stderr, "DR field %d,%d not written: %d\n", table, field, int(e));
        return Err::badTableField;
    }
    return Err::ok;
}
Result<PictureValue> SdkHost::pictureField(std::int32_t t, std::int32_t f) {
    PA_FieldKind k = fieldKind(t, f);
    if (k == eFK_InvalidFieldKind) return {{}, Err::badTableField};
    if (k != eFK_PictureField) return {{}, Err::badFieldType};
    Bytes b = pictureBytes(PA_GetPictureField(short(t), short(f)));
    return b.empty() ? Result<PictureValue>{{}, Err::noPicture} : Result<PictureValue>{{std::move(b), ""}};
}

static std::string formatted(const Var& v, const std::string& format) {
    switch (v.kind()) {
        case eVK_Unistring: case eVK_Text: return v.toText();
        case eVK_Real: case eVK_Longint: case eVK_Integer: return formatValue(v.toNumber(), format);
        case eVK_Boolean: return v.toNumber() ? "True" : "False";
        case eVK_Time: return formatTime(std::int64_t(v.toNumber()), format);
        case eVK_Date: {
            short d = 0, m = 0, y = 0;
            PA_GetDateVariable(const_cast<Var&>(v).raw(), &d, &m, &y);
            return d || m || y ? formatDate(y, m, d, format) : std::string();
        }
        default: return {};
    }
}
// PA_ExecuteObjectMethod passes 4D two variables whose filler byte it never sets, and 4D may then crash.
static Var callObject(Var& object, std::initializer_list<Var*> nameAndArguments) {
    std::vector<PA_Variable*> p{&object.raw()};
    for (Var* v : nameAndArguments) p.push_back(&v->raw());
    PA_Variable result{};
    result.fType = eVK_Undefined;
    EngineBlock b{};
    b.fPtr1 = p.data();
    b.fPtr2 = &result;
    b.fParam2 = sLONG_PTR(p.size());
    Call4D(EX_CALL_OBJ_FUNCTION, &b);
    return Var(result);
}
Result<std::string> SdkHost::evaluate(const Reference& r) {
    if (!mayUseInterface()) return {{}, Err::disabled};
    if (r.kind == Reference::Kind::field) {
        short t = short(r.table), f = short(r.field);
        switch (PA_FieldKind k = fieldKind(t, f)) {
            case eFK_InvalidFieldKind: return {{}, Err::badTableField};
            case eFK_AlphaField: case eFK_TextField: return {stringField(t, f)};
            case eFK_BooleanField: return {PA_GetBooleanField(t, f) ? "True" : "False"};
            case eFK_TimeField: return {formatTime(PA_GetTimeField(t, f), r.format)};
            case eFK_DateField: {
                short d = 0, m = 0, y = 0;
                PA_GetDateField(t, f, &d, &m, &y);
                return {d || m || y ? formatDate(y, m, d, r.format) : std::string()};
            }
            case eFK_PictureField: case eFK_BlobField: case eFK_ObjectField: case eFK_SubfileField: return {{}, Err::badFieldType};
            default: return {formatValue(numericField(t, f, k), r.format)};
        }
    }
    // Try keeps 4D's error window away, for an expression that does not parse as well as for one that fails.
    static const std::string wrapper = "Try(Formula from string($1).call())";
    std::vector<Var> a;
    a.push_back(Var::text(wrapper));
    Var formula = run4D(cmd::formulaFromString, a);
    if (formula.kind() != eVK_Object) return {{}, Err::misc};
    Var name = Var::text("call"), receiver = Var::of(eVK_Null), text = Var::text(r.expression);
    Var v = callObject(formula, {&name, &receiver, &text});
    if (v.kind() == eVK_Undefined || v.kind() == eVK_Null) return {{}, Err::misc};
    return {formatted(v, r.format)};
}

Err SdkHost::eachRecord(std::int32_t table, const std::function<Err()>& fn) {
    if (!tableExists(table)) return Err::noTables;
    short t = short(table);
    PA_long32 n = PA_RecordsInSelection(t), current = PA_SelectedRecordNumber(t);     // 0-based; the goto is 1-based
    Err e = Err::ok;
    for (PA_long32 i = 1; i <= n && e == Err::ok; ++i) { PA_GotoSelectedRecord(t, i); e = fn(); }
    if (current >= 0 && current < n) PA_GotoSelectedRecord(t, current + 1);
    return e;
}

// ---- files -------------------------------------------------------------------------------------------------------------

static std::string folder4D(std::int32_t which) {
    std::vector<Var> a;
    a.push_back(Var::number(which));
    return run4D(cmd::get4DFolder, a).toText();
}
static std::string fullPath(const std::string& p) {                               // a bare name is beside the database
    return p.find_first_of("/\\:") == std::string::npos ? nativePath(folder4D(PA_Is4DClient() ? 3 : 4) + p) : nativePath(p);
}
Result<Bytes> SdkHost::readFile(const std::string& path) {
    if (path.rfind(kServer, 0)) return cli::readFile(fullPath(path));
    std::u16string n = toUtf16(path.substr(kServer.size()));
    if (!PA_DocumentExistOnServer(unichars(n), kServerType, kServerCreator)) return {{}, Err::notFound};
    PA_long32 size = PA_ReceiveDocumentFromServer(unichars(n), nullptr);
    Bytes b(std::size_t(std::max<PA_long32>(0, size)));
    if (b.empty() || PA_ReceiveDocumentFromServer(unichars(n), b.data()) != size || PA_GetLastError() != eER_NoErr) return {{}, Err::io};
    return {b};
}
Err SdkHost::writeFile(const std::string& path, const Bytes& b) {
    if (path.rfind(kServer, 0)) return cli::writeFile(fullPath(path), b);
    std::u16string n = toUtf16(path.substr(kServer.size()));
    PA_SendDocumentToServer(unichars(n), const_cast<std::uint8_t*>(b.data()), PA_long32(b.size()), kServerType, kServerCreator);
    return PA_GetLastError() == eER_NoErr ? Err::ok : Err::io;
}
std::string SdkHost::templatePath(const std::string& area) {
    if (area.empty()) return {};
    std::string file = area + "_.4DW";
    if (PA_Is4DClient()) return globalPreferences().write ? kServer + file : folder4D(3) + file;
    return folder4D(4) + file;
}
std::optional<Bytes> SdkHost::readTemplate(const std::string& area) {
    if (area.empty()) return {};
    bool client = PA_Is4DClient() != 0;
    std::string where = client ? (globalPreferences().read ? kServer : folder4D(3)) : folder4D(4);
    for (const char* suffix : {"_.4DW", "_"})
        if (auto b = readFile(where + area + suffix); b && !b.value.empty()) return b.value;
    return {};
}

Result<std::string> SdkHost::chooseFile(bool save, std::string& type) {
    static const std::vector<std::pair<std::string, std::string>> kinds{
        {"4dw", "4dw"}, {"4drw", "4dw"}, {"json", "4dw"}, {"png", "png"}, {"svg", "svg"}, {"pdf", "pdf"}, {"jpg", "jpeg"}, {"jpeg", "jpeg"}};
    std::string answer;
    if (std::getenv("DR_FILE")) {                                                // unattended tests: paths separated by |
        static std::size_t next = 0;
        std::string s = environment("DR_FILE");
        for (std::size_t i = 0, at = 0;; ++i) {
            std::size_t bar = s.find('|', at);
            if (i == next) answer = s.substr(at, bar == std::string::npos ? bar : bar - at);
            if (bar == std::string::npos) break;
            at = bar + 1;
        }
        ++next;
    } else {
        std::string kind = lower(type), ext = kind == "jpeg" ? "jpg" : kind.empty() ? "4DW" : kind == "4dw" ? "4DW" : kind;
        std::vector<Var> a;
        a.push_back(Var::text(save ? "Untitled." + ext : std::string()));
        a.push_back(Var::text(save ? "." + ext : std::string(kind == "pdf" ? ".pdf" : ".4DW;.json;.png;.jpg;.svg")));
        a.push_back(Var::text(tr(language(), save ? "menu.1004" : kind == "pdf" ? "menu.1015" : "menu.1002")));
        a.push_back(Var::number(save ? 8 : 0));                                  // 8: file name entry
        a.push_back(Var::of(eVK_ArrayUnicode));
        run4D(cmd::selectDocument, a);
        if (PA_GetArrayNbElements(a[4].raw()) >= 1) { PA_Unistring u = PA_GetStringInArray(a[4].raw(), 1); answer = utf8(u); }
        if (save && !answer.empty() && extension(answer).empty()) answer += "." + ext;
    }
    if (answer.empty()) return {{}, Err::cancelled};
    for (const auto& [e, t] : kinds) if (extension(answer) == e) type = t;
    return {answer};
}

// ---- the rest of 4D ------------------------------------------------------------------------------------------------------

std::optional<Point> SdkHost::mouse(const Area& area) {
    auto r = areaRect(area.id);
    if (!r) return {};
    std::vector<Var> a;
    for (int i = 0; i < 3; ++i) a.push_back(Var::real(0));
    run4D(cmd::mousePosition, a);
    return Point{a[0].toNumber() - r->x, a[1].toNumber() - r->y};
}
Err SdkHost::setClipboard(const PictureValue& p) {
    bool svg = p.bytes.size() > 5 && (p.bytes[0] == '<' || p.bytes[0] == 0xEF);
    if (!svg) return writeClipboardPicture(p.bytes, {});
    auto r = render::decodeResource(p.bytes);
    if (!r) return Err::pictureNotSet;
    Scene s;
    s.area = {0, 0, r.value.width, r.value.height};
    SceneItem i;
    i.kind = SceneItem::Kind::image;
    i.box = s.area;
    i.image = r.value.bytes;
    i.mime = r.value.mime;
    s.items.push_back(std::move(i));
    Bytes document;
    auto embedded = render::embeddedDocument(p.bytes);
    auto png = render::encode(s, render::Format::png, {}, embedded ? &embedded.value : nullptr);
    return png ? writeClipboardPicture(png.value, p.bytes) : Err::pictureNotSet;
}
std::string SdkHost::language() {
    static std::mutex m;
    static std::string name;
    { std::lock_guard g(m); if (!name.empty()) return name; }
    std::vector<Var> a;
    a.push_back(Var::number(1));                                                 // current localization
    std::string s = lower(run4D(cmd::databaseLocalization, a).toText()).substr(0, 2), found = "en";
    for (const auto& l : languages()) if (s == l) found = l;
    std::lock_guard g(m);
    return name = found;
}
void SdkHost::setOk(bool ok) {
    std::u16string n = u"OK";
    PA_SetVariable(unichars(n), Var::number(ok ? 1 : 0).release(), 0);
}

// ---- printing --------------------------------------------------------------------------------------------------------------

static std::vector<double> numbers(PA_long32 command, std::initializer_list<double> in) {
    std::vector<Var> a;
    for (double d : in) a.push_back(Var::number(std::int32_t(d)));
    run4D(command, a);
    std::vector<double> out;
    for (auto& v : a) out.push_back(v.toNumber());
    return out;
}
std::optional<Page> SdkHost::paper() {
    auto o = numbers(cmd::getPrintOption, {2, 0}), m = numbers(cmd::printableMargin, {0, 0, 0, 0}), s = numbers(cmd::printableArea, {0, 0});
    Page p{s[1] + m[0] + m[2], s[0] + m[1] + m[3], m[0], m[1], m[2], m[3], o[1] == 2};
    if (!(s[0] > 1) || !(s[1] > 1)) return {};
    return p;
}
Result<std::int32_t> SdkHost::pageSetup() {
    if (std::getenv("DR_PAGE_SETUP")) return {1};                                // unattended tests: accepted as it is
    numbers(cmd::printSettings, {1});
    std::u16string n = u"OK";
    Var ok(PA_GetVariable(unichars(n)));
    return ok.toNumber() == 1 ? Result<std::int32_t>{1} : Result<std::int32_t>{0, Err::cancelled};
}
Err SdkHost::print(const PrintRequest& r) {
    if (r.pages.empty()) return Err::ok;
    PrintJob job;
    job.paper = r.paperWidth > 1 && r.paperHeight > 1;
    job.pageWidth = job.paper ? r.paperWidth : 0;
    job.pageHeight = job.paper ? r.paperHeight : 0;
    if (job.paper) { job.left = r.left; job.top = r.top; }
    else for (const Scene& s : r.pages) { job.pageWidth = std::max(job.pageWidth, s.area.width); job.pageHeight = std::max(job.pageHeight, s.area.height); }
    job.cancellable = r.cancellable;
    job.dialog = r.dialog;
    job.pages = int(r.pages.size());
    auto pdf = render::pdf(r.pages, job.pageWidth, job.pageHeight, {job.left, job.top});
    if (!pdf) return pdf.error;
    job.pdf = std::move(pdf.value);
    // 4D's own settings: the destination (2 file, 3 PDF file) and the current printer.
    std::vector<Var> a;
    a.push_back(Var::number(9));
    a.push_back(Var::number(0));
    a.push_back(Var::text(""));
    run4D(cmd::getPrintOption, a);
    int destination = int(a[1].toNumber());
    std::string path = a[2].toText();
    if (destination == 3 && !path.empty()) return writeFile(path, job.pdf);
    job.printer = run4D(cmd::currentPrinter).toText();
    if (destination == 2 && !path.empty()) job.outputPath = nativePath(path);
    job.raster = [&r](int page, double scale, Bytes& b, int& w, int& h) {
        const Scene& s = r.pages[std::size_t(page)];
        w = std::max(1, int(std::ceil(s.area.width * scale)));
        h = std::max(1, int(std::ceil(s.area.height * scale)));
        b.assign(std::size_t(w) * std::size_t(h) * 4, 255);
        return render::raster(s, scale, render::CanvasAppearance::paper, b.data(), w, h, std::size_t(w) * 4);
    };
    Err e = Err::disabled;
    runOnMainThread([&] { e = plugin::print(job); });
    return e;
}

}  // namespace dr::plugin
