// Skia raster and PDF output, and the plugin's own SVG writer.
#pragma once
#include "../core/Scene.h"
#include <span>

namespace dr::render {

enum class Format { png, jpeg, pdf, svg };
enum class CanvasAppearance { paper, adaptive };
struct ExportOptions {
    double scale = 2;                             // raster pixels per point, 0.1 to 16
    std::int32_t jpegQuality = 90;                // 1 to 100
    std::optional<std::int32_t> background;       // empty = transparent (JPEG: white)
    bool embedDocument = true;                    // PNG iTXt, SVG metadata; ignored otherwise
    bool textAsPaths = false;                     // SVG only
};

TextEngine& textEngine();                         // thread-safe, process-wide

// Writes premultiplied BGRA. Same Scene and scale give identical bytes on one platform.
Err raster(const Scene&, double scale, CanvasAppearance, void* pixels, int width, int height, std::size_t rowBytes);
Result<Bytes> encode(const Scene&, Format, const ExportOptions&, const Bytes* document);
Result<Bytes> pdf(std::span<const Scene> pages, double pageWidth, double pageHeight);
Result<Bytes> embeddedDocument(const Bytes& picture);        // Err::noPicture when absent
Result<Resource> decodeResource(Bytes picture);              // validates and measures

}  // namespace dr::render
