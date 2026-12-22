// Immutable-by-convention object records. Coordinates are absolute points, y down.
#pragma once
#include "Types.h"
#include <variant>

namespace dr {

enum class ObjectType : std::int32_t {
    text = 1, picture = 3, bitmap = 4, rectangle = 5, polygon = 6, oval = 7, arc = 8, line = 9, group = 10,
};

struct Run { std::int32_t start = 0, length = 0; TextStyle style; bool operator==(const Run&) const = default; };   // UTF-16 units
struct Reference {
    enum class Kind { field, expression } kind = Kind::field;
    std::int32_t at = 0;                          // index of its U+FFFC in content
    std::int32_t table = 0, field = 0;
    std::string tableName, fieldName, expression, format;
    std::optional<std::string> value;             // last evaluation; never saved
    bool trusted = false;                         // expression inserted here or read from this database; never saved
    bool operator==(const Reference&) const = default;
};
struct Text {
    std::u16string content;
    TextStyle style;
    Justify justify = Justify::left;
    bool fixedFrame = false, expandUp = false;
    std::vector<Run> runs;                        // sorted, not overlapping
    std::vector<Reference> references;            // sorted by at
};
struct Rectangle { Fill fill; Line line; double cornerRadius = 0; };
struct Oval { Fill fill; Line line; };
struct Arc { Fill fill; Line line; double start = 0, length = 90; };   // degrees, counter-clockwise
struct Segment { Line line; Point from, to; Endmarks endmarks; };
struct Vertex { double x = 0, y = 0; bool control = false; };
struct Polygon { Fill fill; Line line; std::vector<Vertex> vertices; bool closed = false, smooth = false; };
struct Picture {
    enum class Display { scaled, truncatedCentered, truncated } display = Display::scaled;
    std::string resource;                         // key into Document resources
    std::optional<Reference> reference;           // picture field
};
struct Object;
struct Group { std::vector<std::shared_ptr<const Object>> children; };  // back to front

struct Object {
    ObjectId id = 0;
    std::string name;
    std::int32_t refnum = 0;
    Rect frame;                                   // before rotation
    double rotation = 0;                          // [0, 360), counter-clockwise, about frame center
    bool flipH = false, flipV = false, hidden = false, background = false, handles = true;
    std::uint32_t locks = 0;                      // bit n = attribute number n
    ObjectType type = ObjectType::rectangle;      // picture and bitmap both use Picture
    std::variant<Text, Rectangle, Oval, Arc, Segment, Polygon, Picture, Group> shape;
};
using ObjectPtr = std::shared_ptr<const Object>;

Rect boundary(const Object&);                     // rotated geometry, without line width
double surface(const Object&);                    // square points
double perimeter(const Object&);                  // points
bool hitTest(const Object&, Point, double tolerance);

}  // namespace dr
