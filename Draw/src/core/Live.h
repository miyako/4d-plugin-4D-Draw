// Live drawings: rows of data handed over by DR SET DATA, and the look that rules give an object.
#pragma once
#include "Object.h"
#include <map>
#include <unordered_map>

namespace dr {

inline constexpr std::size_t kMaxRules = 64, kMaxRows = 100000;

struct LiveSource {
    std::string key = "ID";                              // name of the key column
    std::unordered_map<std::string, json::Value> rows;   // rowKey() -> row
};
struct LiveData { std::map<std::string, std::shared_ptr<const LiveSource>> sources; };

std::string rowKey(const json::Value&);                  // numbers and texts never collide; empty for anything else

// The row of an object. A member without a source of its own uses the row of the group around it.
const json::Value* rowOf(const LiveData*, const Object&, const json::Value* inherited);

struct Look { Object object; std::optional<double> level; };
// The object with its rules applied; empty when no rule changes it.
std::optional<Look> look(const Object&, const json::Value* row);
bool matches(const Condition&, const json::Value& row);

// The object id as it is shown, found from its top-level object; empty when nothing changes it.
std::optional<Look> lookIn(const LiveData*, const Object& top, ObjectId id);
bool shownHidden(const LiveData*, const Object& top);     // by a rule

std::string fillPlaceholders(const std::string& pattern, const json::Value& row);
bool parseColor(const std::string&, std::int32_t& out);   // #RRGGBB

}  // namespace dr
