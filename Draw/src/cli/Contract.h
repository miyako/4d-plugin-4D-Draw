// Files generated from contracts/*.json. Used by `drawctl contract` and, before the first
// build of drawctl exists, by the draw_contract tool (which needs no generated file).
#pragma once
#include <map>
#include <string>

namespace dr::contract {

// Path relative to the repository root -> content. Empty on error, which is then described.
std::map<std::string, std::string> generate(const std::string& root, std::string& error);
// Returns 0, 1 (a file differs) or 3 (a contract cannot be read). Messages go to stderr.
int run(const std::string& root, bool emit);

}  // namespace dr::contract
