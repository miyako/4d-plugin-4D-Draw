// Renderer-independent drawing list. Layout writes it; every output format reads it.
#pragma once
#include "Document.h"

namespace dr {

struct Matrix { double a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0; };
struct PathVerb { enum Kind : std::uint8_t { move, line, cubic, close } kind; Point p, c1, c2; };
struct GlyphLine { std::int32_t start = 0, length = 0; double x = 0, baseline = 0, width = 0, height = 0; };

struct SceneItem {
    enum class Kind { path, text, image } kind = Kind::path;
    ObjectId object = 0;
    std::string name;                             // of the object, for SVG titles
    Matrix matrix;
    std::vector<PathVerb> path;
    std::optional<Fill> fill;
    std::optional<Line> line;
    std::shared_ptr<const Text> text;             // with references already resolved
    Rect box;                                     // text frame or image destination
    std::shared_ptr<const Bytes> image;
    std::string mime;
    bool clipToBox = false;                       // box also clips a path: the filled part of a level
    std::shared_ptr<const Shadow> shadow;         // this item is only the shadow of its path, text or box
    bool outside = false;                         // the shadow is left out under the object, which is see-through
    std::shared_ptr<const Adjust> adjust;         // image
};
struct Scene { Rect area; std::vector<SceneItem> items; };

struct TextHit { std::int32_t index = 0; bool leading = true; };
class TextEngine {                                // implemented by render/ParagraphText
public:
    virtual ~TextEngine() = default;
    virtual std::vector<GlyphLine> lines(const Text&, double width) = 0;
    virtual double height(const Text&, double width) = 0;
    virtual TextHit hit(const Text&, double width, Point) = 0;
    virtual Rect caret(const Text&, double width, std::int32_t index) = 0;
    virtual std::vector<Rect> selection(const Text&, double width, std::int32_t first, std::int32_t last) = 0;
    virtual std::int32_t clusterStart(const Text&, std::int32_t index) = 0;
    virtual std::int32_t clusterEnd(const Text&, std::int32_t index) = 0;
};

enum class Layer { all, foreground, background };
Scene buildScene(const Snapshot&, TextEngine&, Layer = Layer::all, const std::vector<ObjectId>& only = {}, const Snapshot* whole = nullptr);  // whole: where connectors look for their objects, when s is a part

}  // namespace dr
