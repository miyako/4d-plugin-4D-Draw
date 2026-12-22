// 4D SDK boundary: lifecycle, marshalling, presentation. No drawing semantics.
#pragma once
#include "../core/Commands.h"
#include "../ui/Editor.h"

struct PA_PluginBlock;                            // use 4DPluginAPI.h in the implementation

namespace dr::plugin {

void dispatch(std::int32_t selector, PA_PluginBlock* params);   // selectors 2 and up
void areaEvent(PA_PluginBlock* params);                         // selector 1

struct DrawTarget {
    void* context = nullptr;                      // CGContextRef or HDC, valid in this event only
    Rect area;                                    // points in the port
    double portHeight = 0;
    bool printing = false;
};
double backingScale(const DrawTarget&);
void present(const DrawTarget&, const void* bgra, int width, int height, std::size_t rowBytes);
bool darkMode();

class TextInputClient {                           // called by the platform input method
public:
    virtual ~TextInputClient() = default;
    virtual void insertText(std::u16string_view) = 0;
    virtual void setMarkedText(std::u16string_view, std::int32_t caret) = 0;
    virtual void unmarkText() = 0;
    virtual void key(ui::Key, std::uint32_t modifiers) = 0;
    virtual std::optional<Rect> caret() = 0;
    virtual bool editing() = 0;
    virtual void focusLost() = 0;
};
class TextInput {                                 // NSTextInputClient view, or IMM32 subclass
public:
    static std::unique_ptr<TextInput> create();
    virtual ~TextInput() = default;
    virtual bool begin(TextInputClient&, const Rect& areaInWindow) = 0;
    virtual void end() = 0;                       // restores the host window procedure or responder
    virtual bool ownsFocus() const = 0;
};

struct PrintJob {
    Bytes pdf;                                    // macOS: vector pages
    std::function<Err(int page, double scale, Bytes& bgra, int& width, int& height)> raster;  // Windows
    int pages = 1;
    double pageWidth = 0, pageHeight = 0;
    std::string printer, outputPath, title = "4D Draw";
    bool cancellable = false, dialog = false;
};
Err print(const PrintJob&);
bool runOnMainThread(const std::function<void()>&);   // never call while holding an area lock

}  // namespace dr::plugin
