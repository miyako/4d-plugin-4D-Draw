// drawctl exec: one JSON request per line, one response per line.
#pragma once
#include "../core/Commands.h"
#include "../core/Json.h"
#include <cstdio>

namespace dr::cli {
struct ExecOptions { std::string input = "-", output = "-", root = ".", blobs; bool check = false, stop = false; };
int exec(const ExecOptions&);

// Fields and expressions from a JSON object: "[Table]Field" or "[1]2" for fields, else expressions.
class Values {
public:
    json::Value map = json::Value::object();
    Result<std::string> evaluate(const Reference&) const;
    const json::Value* field(std::int32_t table, std::int32_t field) const;
};
std::string kindOf(const json::Value&);
}
