// Interface texts in five languages, embedded at build time from resources/strings/*.json.
#pragma once
#include <string>
#include <vector>

namespace dr {
// The text for a key; English, then the key itself, when a translation is missing.
const char* tr(const std::string& language, const char* key);
const std::vector<std::string>& languages();              // en ja fr de es
std::vector<std::string> untranslated(const std::string& language);   // for the tests
}
