// Skia raster and PDF output, and the plugin's own SVG writer.
#pragma once
#include "../core/Scene.h"
#include "../core/Services.h"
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
Result<Bytes> pdf(std::span<const Scene> pages, double pageWidth, double pageHeight, Point at = {});   // at: where each scene's area starts on the page
Result<Bytes> embeddedDocument(const Bytes& picture);        // Err::noPicture when absent
Result<Resource> decodeResource(Bytes picture);              // validates and measures

Result<std::vector<Point>> pdfPages(const Bytes& file, const std::string& password);      // see Services
Result<PdfPicture> pdfPage(const Bytes& file, const std::string& password, int page, double dpi, double mostPixels);

Result<Bytes> encodeAdaptive(const Scene&, const ExportOptions&, const Bytes* document);     // PNG as on a dark screen
Result<Bytes> encodePixels(const void* bgra, int width, int height, std::size_t rowBytes, double scale);
struct Pixels { int width = 0, height = 0; Bytes bgra; };
Pixels pixels(const Bytes& picture);                         // empty when it cannot be decoded
void install();                                               // sets dr::services(); ICU data on Windows. Idempotent
bool setIcuData(const void* data);                            // before the first text call; Windows only

}  // namespace dr::render
