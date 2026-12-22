#pragma once
#include "Commands.h"

namespace dr {

struct PdfPlacement {
    int page = 1;
    std::optional<double> dpi;                    // empty: 200, less when the page would exceed 64 million pixels
    std::optional<Point> at;                      // document points; empty: the ruler's origin
    bool lock = true, resize = false;
    std::string password;
};
Result<ObjectId> placePdf(const std::shared_ptr<Area>&, const Bytes& file, const PdfPlacement&);   // the area must not be locked
Err openPdf(Host&, const std::shared_ptr<Area>&);                    // asks for a file, then opens panel 1015

}  // namespace dr
