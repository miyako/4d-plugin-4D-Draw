// The core's Host on the 4D SDK, and the conversions both sides of it need.
#pragma once
#include "Adapter.h"
#include "4DPluginAPI.h"

namespace dr::plugin {

std::string utf8(const PA_Unichar*, PA_long32 length);
std::string utf8(PA_Unistring&);
inline PA_Unichar* unichars(std::u16string& s) { return reinterpret_cast<PA_Unichar*>(s.data()); }

// A 4D variable that is cleared when it goes out of scope.
class Var {
public:
    Var() = default;
    explicit Var(PA_Variable v) : v_(v), used_(true) {}
    static Var number(std::int32_t);
    static Var real(double);
    static Var text(const std::string&);
    static Var object(PA_ObjectRef);              // takes the reference
    static Var of(PA_VariableKind k) { return Var(PA_CreateVariable(k)); }
    Var(Var&& o) noexcept : v_(o.v_), used_(std::exchange(o.used_, false)) {}
    Var& operator=(Var&& o) noexcept { std::swap(v_, o.v_); std::swap(used_, o.used_); return *this; }
    ~Var() { if (used_) PA_ClearVariable(&v_); }
    PA_VariableKind kind() const { return used_ ? PA_GetVariableKind(v_) : eVK_Undefined; }
    double toNumber() const;
    std::string toText() const;
    PA_Variable& raw() { return v_; }
    PA_Variable release() { used_ = false; return v_; }
private:
    PA_Variable v_{};
    bool used_ = false;
};
Var run4D(PA_long32 command, std::vector<Var>& args);
Var run4D(PA_long32 command);

Bytes pictureBytes(PA_Picture);                   // PNG or JPEG or SVG; others are converted. Empty: none
PA_Picture makePicture(const Bytes&);
PA_ObjectRef parseObject(const std::string& json);  // null when it is not an object
std::string objectText(PA_ObjectRef);
bool cooperative();                               // the current process may use the interface
bool callMethod(const std::string& name, std::span<const Value>);    // false: no such method

class SdkHost final : public Host {
public:
    std::int32_t process() override { return PA_GetCurrentProcessNumber(); }
    bool mayUseInterface() override { return cooperative(); }
    Result<std::string> evaluate(const Reference&) override;
    Result<PictureValue> pictureField(std::int32_t, std::int32_t) override;
    Err writeField(std::int32_t, std::int32_t, const Value&) override;
    Result<Value> readField(std::int32_t, std::int32_t) override;
    Result<Bytes> readFile(const std::string&) override;
    Err writeFile(const std::string&, const Bytes&) override;
    Result<std::string> chooseFile(bool save, std::string& type) override;
    void callMethod(const std::string& name, std::span<const Value> v) override { plugin::callMethod(name, v); }
    Result<FieldInfo> fieldInfo(std::int32_t, std::int32_t) override;
    bool tableExists(std::int32_t t) override { return t >= 1 && t <= PA_CountTables(); }
    std::int32_t tableCount() override { return PA_CountTables(); }
    std::int32_t fieldCount(std::int32_t t) override { return tableExists(t) ? PA_CountFields(short(t)) : 0; }
    Err eachRecord(std::int32_t table, const std::function<Err()>&) override;
    std::optional<Point> mouse(const Area&) override;
    Result<PictureValue> clipboard() override { return readClipboardPicture(); }
    Err setClipboard(const PictureValue&) override;
    std::string clipboardText() override { return readClipboardText(); }
    void setClipboardText(const std::string& s) override { writeClipboardText(s); }
    Err print(const PrintRequest&) override;
    std::optional<Page> paper() override;
    Result<std::int32_t> pageSetup() override;
    std::string templatePath(const std::string& area) override;
    std::string language() override;
    void setOk(bool) override;
    void openFullWindow(const std::shared_ptr<Area>&) override;   // in PluginArea.cpp

    std::optional<Bytes> readTemplate(const std::string& area);
};
SdkHost& host();
std::optional<Rect> areaRect(AreaId);             // in its window; empty when the area is not on screen

}  // namespace dr::plugin
