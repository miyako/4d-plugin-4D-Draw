// Shared by the editor's files: input (Editor.cpp), drawing (Paint.cpp), menus and tools
// (Menus.cpp) and panels (Panels.cpp).
#pragma once
#include "Editor.h"
#include "../core/Internal.h"
#include "../core/Strings.h"
#include <array>
#include <chrono>
#include <functional>

struct ImGuiContext;
class SkCanvas;

namespace dr::ui {

using detail::Ids;

struct Catalog { struct Table { std::int32_t number; std::string name; std::vector<std::pair<std::int32_t, FieldInfo>> fields; }; std::vector<Table> tables; bool loaded = false; };

struct EditorImpl {
    explicit EditorImpl(std::shared_ptr<Area>);
    ~EditorImpl();

    std::shared_ptr<Area> area;                               // locked while a public function runs
    ImGuiContext* imgui = nullptr;
    double width = 0, height = 0, scale = 1;
    bool dark = false, focused = false;
    std::string hostLanguage = "en";
    int frames = 3;
    std::uint64_t shownRevision = 0, shownRedraws = 0;                // revision and redraw count last painted
    std::string shownView;                                    // zoom, scroll, selection and mode last painted

    std::vector<std::int32_t> commands;
    std::vector<std::function<Err(Host&)>> calls;
    std::string message;                                      // shown at the bottom for a few seconds
    std::chrono::steady_clock::time_point messageUntil;

    // ---- geometry of the area, in area-local points
    Rect menuBar, tools, status, canvas, rulerH, rulerV, barH, barV;
    void layoutChrome();
    bool button() const;                                      // too small: shown as a button
    bool shows(int option) const { return area->document.state().settings.display >> (option - 1) & 1; }
    double k() const { return area->zoom / 100; }
    Point toDoc(Point p) const { return {area->scroll.x + (p.x - canvas.x) / k(), area->scroll.y + (p.y - canvas.y) / k()}; }
    Point toView(Point p) const { return {canvas.x + (p.x - area->scroll.x) * k(), canvas.y + (p.y - area->scroll.y) * k()}; }
    Point snap(Point) const;

    // ---- interaction
    enum class Drag { none, chrome, move, resize, rotate, marquee, crossing, create, freehand, vertex, arcStart, arcEnd, text, barH, barV } drag = Drag::none;
    Point start, last;                                        // document points
    Point startView, lastView;
    bool moved = false, toolKept = false, lockH = false, lockV = false, spare = false;
    std::uint32_t modifiers = 0;
    int handle = -1;                                          // 0-7 clockwise from the top left; endpoints 0 and 1; or a vertex
    ObjectId target = 0;
    ObjectId pressed = 0;                      // an object that can't be dragged, under the pointer when the button went down
    double angle = 0, barStart = 0;
    std::map<ObjectId, Object> preview;                       // objects as they will be when the drag ends
    std::map<ObjectId, ObjectPtr> following;                  // connectors of the objects in preview
    void follow();
    Connector::Route connectorRoute = Connector::Route::elbow;   // of the next connector
    struct Port { ObjectPtr object; Attachment at; };
    Port portAt(Point doc, ObjectId except = 0) const;        // what an end of a connector would be attached to
    void bend(Object&, Point doc) const;
    std::vector<Vertex> points;                               // polygon and freehand in progress
    std::optional<Object> ghost;                              // the object being drawn
    std::string cursorName = "arrow";
    std::string typingLabel;                                  // joins creating a text and typing into it
    bool newText = false;
    std::u16string marked;
    std::int32_t markedCaret = 0;
    std::optional<double> caretX;                             // kept while moving up and down
    std::int32_t anchor = 0;                                  // the fixed end of a text selection

    bool handleInput(const Input&);
    void mouseDown(const Input&);
    void mouseMove(const Input&);
    void mouseUp(const Input&);
    bool keyDown(const Input&);
    bool shortcut(const Input&);
    void updateDrag(Point view);
    void cancelDrag();
    void hover(Point view);
    void event(std::int32_t code) { area->event(code); }
    void select(Ids);
    void queue(std::int32_t code);
    bool available(std::int32_t code) const { return menuState(*area, code).enabled; }
    void finishPolygon(bool closed);
    void createObject(Object);
    void nudge(double dx, double dy, bool resize);
    ObjectPtr hit(Point doc, bool background = false) const;
    struct HandleHit { ObjectId object = 0; int index = -1; };
    HandleHit handleAt(Point view) const;
    std::vector<Point> handles(const Object&) const;          // document points, already rotated
    Rect resized(const Object&, int handle, Point doc, bool proportional) const;
    void apply(Err e) { if (e != Err::ok) say(e); }
    void say(Err);
    Err commit(const char* label, int lock);                  // the preview becomes the document

    // ---- text
    const Text* editedText() const;
    ObjectPtr editedObject() const;
    void beginText(ObjectId, std::optional<Point> at);
    void endText();
    void insert(std::u16string_view, bool typed);
    void eraseText(bool forward, bool word);
    std::int32_t textIndex(Point doc) const;                  // content position
    void setCaret(std::int32_t to, bool extend);
    bool textKey(const Input&);
    Object withMarked(const Object&, std::int32_t& caret) const;
    std::optional<Rect> caretRect() const;                    // area-local, unrotated text only

    // ---- drawing
    bool render(void* bgra, int w, int h, std::size_t row);
    void paintCanvas(SkCanvas&);
    void paintChrome(SkCanvas&);
    void paintButton(SkCanvas&);
    std::string viewKey() const;

    // ---- menus and panels (between ImGui::NewFrame and Render)
    std::string language() const { return area->options.language == "auto" ? hostLanguage : area->options.language; }
    std::string t(const char* key) const { return tr(language(), key); }
    void drawMenus();
    bool item(std::int32_t code, const char* shortcut = nullptr);
    void colorMenu(std::int32_t header, std::int32_t first);
    void patternMenu(std::int32_t header, std::int32_t first);
    int openMenu = 0;                                         // opens the first menu, for the keyboard
    bool menuOpen = false;
    std::int32_t panel = 0;
    bool panelNew = false;
    std::vector<ObjectId> panelObjects;                       // the selection the open panel is about
    Rect panelRect;
    void openPanel(std::int32_t code);
    void drawPanel();
    struct Fields {                                           // what the open panel edits, by attribute code or its own keys
        std::map<int, std::string> text;                      // empty where the values differ
        std::map<int, int> choice;                            // -1 where they differ
        std::map<int, std::array<float, 3>> color;
        std::map<int, bool> touched;
        std::vector<int> shown;                               // the attribute codes to show
        std::vector<std::array<int, 3>> binds;                // attribute, table, field
    } fields;
    Catalog catalog;
    void loadPanel();
    struct RuleRow { Rule rule; bool simple = true; int set = 0, op = 0, from = 0; std::string field, value, result; };   // op 0: always; from 0 value, 1 column
    std::vector<RuleRow> rules;
    bool rulesChanged = false;
    void loadRules();
    void ruleRows();
    void styleRows();
    void previewStyle();
    bool applyData();
    Err applyConnector();
    std::shared_ptr<PendingPdf> pdf;                          // of panel 1015
    unsigned long long pdfTexture = 0;
    double pdfWidth = 0, pdfHeight = 0;                       // of the preview, in points
    bool pdfRetry = false;
    int pdfCentre = 0;                                        // frames until the size of the larger panel is known
    int pdfShown = 0;                                         // the page in the preview
    void pdfRows();
    bool applyPdf();
    void closePdf();
    bool ruled(int code) const;                               // a rule of live data sets this attribute
    bool applyPanel();                                        // false: a value is not acceptable
    void loadAttributes(std::vector<int> codes);
    Err applyAttributes();
    void attributeRow(int code);
    bool measureRow(int key, const char* label);
    bool textRow(int key, const char* label);
    bool comboRow(int key, const char* label, const std::vector<std::string>& items, int first = 0);
    bool checkRow(int key, const char* label);
    bool fieldRow(int tableKey, int fieldKey);
    std::string title() const;
    void loadCatalog();
};


}  // namespace dr::ui
