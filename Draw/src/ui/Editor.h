// Interactive presentation of one area. Issues core commands; owns no document state.
#pragma once
#include "../core/Commands.h"

namespace dr::ui {

enum Modifier : std::uint32_t { command = 1, shift = 2, option = 4, control = 8 };  // DR ON MENU values
enum class Key { none, backspace, del, left, right, up, down, home, end, pageUp, pageDown, enter, escape, tab, h, v };

struct Input {
    enum class Type { mouseDown, mouseUp, mouseMove, wheel, text, key, marked, focusIn, focusOut } type;
    Point at{};                                   // area-local points
    double dx = 0, dy = 0;
    int clicks = 1;
    std::uint32_t modifiers = 0;
    Key key = Key::none;
    std::u16string text{};                        // committed text, or the marked composition
    std::int32_t caretInMarked = 0;
};

struct EditorImpl;
class Editor {
public:
    explicit Editor(std::shared_ptr<Area>);
    ~Editor();
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    void setViewport(double width, double height, double scale);
    void setDark(bool);
    bool handle(const Input&);                    // false: the host must pass the event on
    bool render(void* bgra, int width, int height, std::size_t rowBytes);
    bool wantsFrame() const;

    bool editingText() const;
    std::optional<Rect> caret() const;            // for the IME candidate window
    std::string cursor() const;                   // arrow, cross, ibeam, move, resize-*, rotate

    bool openPanel(std::int32_t menuCode);        // false: no such panel or not available
    std::vector<std::int32_t> takeMenuCommands(); // chosen by the user, for DR ON MENU

    // Work that a panel hands to the host after OK. Run each with no lock held, then report.
    std::vector<std::function<Err(Host&)>> takeCalls();
    void report(Err);                             // shows the message of a failed action for a moment
    bool typing() const;                          // text goes to a panel's field or to a text object
    bool usesKeyboard() const;                    // a panel or menu is open
    void setLanguage(const std::string&);         // when the area option is "auto"
private:
    std::unique_ptr<EditorImpl> impl_;
};

}  // namespace dr::ui
