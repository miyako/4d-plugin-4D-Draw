// Ready-made looks. Applying one sets ordinary properties and leaves no trace in the drawing.
#pragma once
#include "Document.h"
#include <array>

namespace dr {

struct Palette { const char* name; std::array<std::int32_t, 8> colors; };
const std::vector<Palette>& palettes();
const std::vector<const char*>& styleNames();            // "classic" first

struct StyleChoice {
    std::string style;
    std::string palette;                                 // empty: every object keeps its own colour
    int color = 1;                                       // 1 to 8 in the palette
};
bool knownStyle(const StyleChoice&);
// Leaves out locked attributes. Texts get a colour that is readable on what lies under them.
void applyStyle(Document&, const std::vector<ObjectId>& leaves, const StyleChoice&);

double contrast(std::int32_t a, std::int32_t b);         // WCAG 2, 1 to 21
std::int32_t readableOn(const Fill&);                    // white or near-black
double worstContrast(const Fill&, std::int32_t text);    // over every stop, on white paper

}  // namespace dr
