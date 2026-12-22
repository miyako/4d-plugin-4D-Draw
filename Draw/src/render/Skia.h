// Shared by the Skia files of render/ and ui/. Not for core or plugin code.
#pragma once
#include "Renderer.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"
#include <memory>

namespace dr::render {

struct PaintOptions {
    double scale = 1;                             // device pixels per point
    bool screen = false;                          // lines never thinner than a device pixel
    bool adaptive = false;                        // OKLab lightness inverted, pictures excepted
    bool vectorPatterns = false;                  // PDF: patterns as paths
};
void paint(SkCanvas&, const Scene&, const PaintOptions&);     // canvas already in document points
std::uint32_t adaptColor(std::uint32_t rgb);

sk_sp<SkFontMgr> fontManager();
std::vector<std::string> families();
bool installed(const std::string&);
void paintText(SkCanvas&, const Text&, const Rect& box, bool adaptive);

struct TextPiece {                                // one style on one line, for the SVG writer
    std::int32_t start = 0, length = 0;
    double x = 0, baseline = 0, width = 0;
    TextStyle style;
    SkPath outline;                               // when asked for; empty for bitmap glyphs
};
std::vector<TextPiece> textPieces(const Text&, double width, bool outlines);

sk_sp<SkImage> image(const std::shared_ptr<const Bytes>&);    // cached; null for SVG and bad data
bool drawSvg(SkCanvas&, const std::shared_ptr<const Bytes>&, const Rect& box);
std::shared_ptr<const Bytes> adjusted(const SceneItem&);      // PNG of an image with its adjustments
Rect adjustedBox(const SceneItem&);                           // where it goes: larger than the image when blurred
SkPath skPath(const std::vector<PathVerb>&);
SkMatrix skMatrix(const Matrix&);

Bytes svg(const Scene&, const ExportOptions&, const Bytes* document);
Bytes pngWithChunks(const Bytes& png, double pixelsPerPoint, const Bytes* document);
std::vector<Object> svgObjects(const Bytes&);
double pngPixelsPerPoint(const Bytes&);           // 0 when it does not say

}  // namespace dr::render
