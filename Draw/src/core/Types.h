// Value types shared by every layer. Standard library only.
#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dr {

using AreaId = std::int32_t;     // -1 is the default area
using ObjectId = std::int32_t;   // unique in a document, never reused
using Bytes = std::vector<std::uint8_t>;

inline constexpr std::int32_t kUndefined = -32000;
inline constexpr double kMaxDocument = 7776.0;       // points, 108 inches
inline constexpr std::size_t kMaxObjects = 100000;   // error 72 beyond this

// Numeric values are those of errors.json.
enum class Err : std::int32_t {
    ok = 0, badArea = 1, badObject = 2, badFont = 3, badSelectAction = 4, badIndex = 5,
    badCommand = 6, badSelectValue = 7, memory = 8, badAlignment = 9, badDisplay = 10,
    badUngroupLevel = 11, badColorIndex = 12, badRgb = 13, clipboardNoPicture = 14,
    badAngle = 15, noDefault = 16, badArrayType = 17, badArraySize = 18, badPattern = 19,
    badLineWidth = 20, badCorner = 21, badAttribute = 22, badTableField = 24,
    badEndmarkType = 25, badEndmarkEnd = 26, badJustification = 27, noAttribute = 28,
    multipleValues = 29, pictureNotCreated = 30, badFieldType = 31, badCopyScope = 32,
    noLastClick = 34, emptyText = 35, sameArea = 36, noSelection = 37, allLocked = 38,
    noPicture = 39, pictureNotSet = 40, badBind = 42, bindInUse = 43, bindDuplicate = 44,
    emptyDocument = 46, wrongType = 47, badVertex = 49, fewVertices = 50, outOfMemory = 51,
    badFileType = 52, oldVersion = 53, newerVersion = 54, cancelled = 55, notEditing = 56,
    badScope = 57, outOfRange = 58, fewObjects = 59, badPositions = 60, rotatedText = 61,
    badCoordinates = 62, badDocumentSize = 63, badObjectSize = 64, badColor = 67,
    outsideDocument = 68, disabled = 69, badScale = 70, editingLocked = 71,
    tooManyObjects = 72, groupsLocked = 73, noForeground = 74, noBackground = 75,
    bitmapTooLarge = 76, noVisible = 77, noInvisible = 78, noTables = 79, badZoom = 80,
    noStartPoint = 82, misc = 32767,
    io = -36, notFound = -43, alreadyOpen = -49, permission = -54,
};

template <class T> struct Result {          // T is default-constructed on error
    T value{};
    Err error = Err::ok;
    explicit operator bool() const { return error == Err::ok; }
};

struct Point { double x = 0, y = 0; bool operator==(const Point&) const = default; };
struct Rect {
    double x = 0, y = 0, width = 0, height = 0;
    double right() const { return x + width; }
    double bottom() const { return y + height; }
    Point center() const { return {x + width / 2, y + height / 2}; }
    bool operator==(const Rect&) const = default;
};

// Effects (format version 2) are shared and immutable: objects without them pay one null pointer.
template <class T> bool sameContent(const std::shared_ptr<const T>& a, const std::shared_ptr<const T>& b) { return a == b || (a && b && *a == *b); }
struct Stop {
    double at = 0;
    std::optional<std::int32_t> color;
    double shade = 0;                             // without a colour: -1 black to 1 white, mixed into the fill colour
    bool operator==(const Stop&) const = default;
};
struct Gradient {
    bool radial = false;
    double angle = 270;                           // counter-clockwise; 270 runs from top to bottom
    std::vector<Stop> stops;
    bool operator==(const Gradient&) const = default;
};
struct LineStyle {
    std::vector<double> dash;                     // points
    bool roundCap = false, roundJoin = false;
    bool operator==(const LineStyle&) const = default;
};
struct Shadow {
    double dx = 0, dy = 3, blur = 10, opacity = 0.25;
    std::int32_t color = 0x000000;
    bool operator==(const Shadow&) const = default;
};
struct Adjust {                                   // of a picture
    double brightness = 0, contrast = 0, saturation = 0, blur = 0;
    std::optional<std::int32_t> tint;
    bool operator==(const Adjust&) const = default;
};

struct Fill {
    std::int32_t pattern = 2, color = 0x000000;   // 1 none, 2 white, 3 solid, 4-36 patterns
    double opacity = 1;
    std::shared_ptr<const Gradient> gradient = {};     // drawn with pattern 3 only
    bool operator==(const Fill& f) const { return pattern == f.pattern && color == f.color && opacity == f.opacity && sameContent(gradient, f.gradient); }
};
struct Line {
    std::int32_t pattern = 3, color = 0x000000;
    double width = 0.25, opacity = 1;             // points
    std::shared_ptr<const LineStyle> style = {};
    bool operator==(const Line& l) const { return pattern == l.pattern && color == l.color && width == l.width && opacity == l.opacity && sameContent(style, l.style); }
};
enum class EndmarkKind : std::int32_t { arrow = 1, bar = 2 };
enum class EndmarkAt : std::int32_t { none = 0, start = 1, end = 2, both = 3 };
struct Endmarks {
    EndmarkKind kind = EndmarkKind::arrow;
    EndmarkAt at = EndmarkAt::none;
    bool operator==(const Endmarks&) const = default;
};
enum StyleBit : std::int32_t { plain = 0, bold = 1, italic = 2, underline = 4, outline = 8, shadow = 16 };
struct TextStyle {
    std::string font;                             // family name, UTF-8
    double size = 12;
    std::int32_t style = plain, color = 0x000000;
    bool operator==(const TextStyle&) const = default;
};
enum class Justify : std::int32_t { left = 0, center = 1, right = 2 };

}  // namespace dr
