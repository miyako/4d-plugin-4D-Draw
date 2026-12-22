// The native document as JSON values: files, embedded copies, DR Get document.
#pragma once
#include "Document.h"
#include "Json.h"

namespace dr {

inline constexpr std::size_t kMaxFile = 256u << 20;
inline constexpr int kFormatVersion = 2;
inline constexpr int kMaxGroupDepth = 64;
inline constexpr const char* kFormatName = "com.4d.draw";

struct Issue { std::string pointer, message; };           // JSON pointer and what is wrong there

json::Value toJson(const Snapshot&);
json::Value toJson(const Object&);
// Reads a document. On failure the result carries 52 or 54 and, when asked, the reasons.
Result<Snapshot> fromJson(const json::Value&, std::vector<Issue>* issues = nullptr);
std::string generatorName();
// data, connector, shadow, and parts of fill, line and picture; null removes one. On error the object is unchanged.
Err setProperties(Object&, const json::Value& properties, std::string& why);

}  // namespace dr
