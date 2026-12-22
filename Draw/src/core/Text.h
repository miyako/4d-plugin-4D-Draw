// Unicode helpers, hashing and the text of objects that hold references.
#pragma once
#include "Object.h"
#include <functional>
#include <string_view>

namespace dr {

inline constexpr char16_t kReferenceChar = 0xFFFC;

void appendUtf8(std::string&, std::uint32_t codePoint);
bool validUtf8(std::string_view);
std::u16string toUtf16(std::string_view utf8);           // invalid bytes become U+FFFD
std::string toUtf8(std::u16string_view);                 // unpaired surrogates become U+FFFD
std::string lower(std::string_view);                     // ASCII and Latin-1, Greek, Cyrillic
bool sameName(std::string_view, std::string_view);       // case-insensitive

std::string base64(const Bytes&);
bool fromBase64(std::string_view, Bytes& out);
std::string sha256(const Bytes&);                        // lower-case hexadecimal

// The text as drawn: every reference replaced by its value or by <<name>>.
struct Displayed {
    Text text;                                           // no references left
    std::vector<std::int32_t> start;                     // content index -> displayed index, size n + 1
    std::int32_t fromContent(std::int32_t i) const;
    std::int32_t toContent(std::int32_t displayed, bool end) const;   // inside a reference: its edge
};
Displayed display(const Text&, bool values);
std::string referenceName(const Reference&);             // <<[Table]Field;format>>

TextStyle styleAt(const Text&, std::int32_t index);      // of the character at index
// Replaces [first, last) and keeps runs and references of the rest. Empty style: inherited.
void replaceText(Text&, std::int32_t first, std::int32_t last, std::u16string_view with,
                 const std::optional<TextStyle>& style = {});
void insertReference(Text&, std::int32_t first, std::int32_t last, Reference);
void changeStyle(Text&, std::int32_t first, std::int32_t last, const std::function<void(TextStyle&)>&);
void normalizeRuns(Text&);
std::u16string plainText(std::u16string_view);           // CR and CRLF to LF, no control characters

}  // namespace dr
