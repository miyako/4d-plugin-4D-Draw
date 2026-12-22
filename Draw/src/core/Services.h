// What the core needs from the renderer. render/ installs the implementation.
#pragma once
#include "Scene.h"
#include <span>

namespace dr {

struct EncodeOptions {
    double scale = 2;
    std::int32_t quality = 90;
    std::optional<std::int32_t> background;       // empty: transparent (JPEG: white)
    bool embed = true, textAsPaths = false, blackAndWhite = false;
};
struct PdfPicture { Resource picture; double width = 0, height = 0; int pixelWidth = 0, pixelHeight = 0; };   // the page's size in points
class Services {
public:
    virtual ~Services() = default;
    virtual TextEngine& text() = 0;
    virtual Result<Bytes> encode(const Scene&, const std::string& format, const EncodeOptions&, const Bytes* document) = 0;   // png jpeg pdf svg
    virtual Result<Bytes> pdf(std::span<const Scene> pages, double width, double height) = 0;
    virtual Result<Resource> decode(Bytes picture) = 0;
    virtual Result<Bytes> embedded(const Bytes& picture) = 0;            // Err::noPicture when absent
    virtual std::vector<Object> svgObjects(const Bytes& svg) = 0;        // empty: cannot be converted
    // PDF files. disabled: no PDFium; permission: a password is missing or wrong; badFileType: damaged.
    virtual Result<std::vector<Point>> pdfPages(const Bytes& file, const std::string& password) = 0;     // sizes in points; {0,0}: a damaged page
    virtual Result<PdfPicture> pdfPage(const Bytes& file, const std::string& password, int page, double dpi, double mostPixels) = 0;   // mostPixels lowers dpi; 0: 76 over 100 million
    virtual std::vector<std::string> families() = 0;
    virtual bool installed(const std::string& family) = 0;
};
void setServices(Services*);
Services& services();                             // the renderer must be installed first

}  // namespace dr
