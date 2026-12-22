#include "Contract.h"
#include "../core/Json.h"
#include "../core/Text.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace dr::contract {

namespace fs = std::filesystem;
using json::Value;
namespace {

bool read(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return true;
}
std::string quoted(const std::string& s) { return Value(s).dump(); }
std::string xml(const std::string& s) {
    std::string o;
    for (char c : s) { if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else o += c; }
    return o;
}
// "objectDeleted" -> "object deleted"
std::string words(const std::string& key) {
    std::string o;
    for (char c : key) { if (c >= 'A' && c <= 'Z') { o += ' '; o += char(c + 32); } else o += c; }
    return o;
}
int hexColor(const std::string& s) { return int(std::stoul(s.substr(1), nullptr, 16)); }

// Entries 17-256 until they are captured from 4D: the classic Macintosh system palette.
int classicColor(int i) {
    static const int ramp[] = {0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11};
    if (i < 215) return (5 - i / 36) * 0x33 << 16 | (5 - i / 6 % 6) * 0x33 << 8 | (5 - i % 6) * 0x33;
    if (i == 255) return 0;
    int k = ramp[(i - 215) % 10], band = (i - 215) / 10;
    return band == 0 ? k << 16 : band == 1 ? k << 8 : band == 2 ? k : k * 0x010101;
}

std::string tables(const Value& commands, const Value& errors, const Value& palette, const Value& menus, const Value& model) {
    std::string params, rows, o = "// Generated from contracts/*.json by `drawctl contract emit`. Do not edit.\n\n";
    int n = 0;
    for (const Value& c : commands["commands"].items()) {
        int first = n;
        for (const Value& p : c["params"].items()) {
            params += "    {" + quoted(p["name"].string()) + ", '" + p["token"].string().substr(1) + "', " + (p["dir"].string() == "out" ? "true" : "false") + "},\n";
            ++n;
        }
        std::string syntax = c["syntax"].string(), ret = "0";
        std::size_t close = syntax.rfind(')'), colon = syntax.find(':', close == std::string::npos ? 0 : close);
        if (colon != std::string::npos) ret = "'" + syntax.substr(colon + 1, 1) + "'";
        rows += "    {" + quoted(c["name"].string()) + ", " + std::to_string(c["selector"].integer()) + ", " + std::to_string(first) + ", " + std::to_string(n - first) + ", " + ret + ", " + (c["threadSafe"].boolean() ? "true" : "false") + "},\n";
    }
    o += "static constexpr ParamInfo kParams[] = {\n" + params + "};\n\nstatic constexpr CommandRow kCommands[] = {\n" + rows + "};\n\n";
    o += "static constexpr CodeText kErrors[] = {\n";
    for (const Value& e : errors["errors"].items()) o += "    {" + std::to_string(e["code"].integer()) + ", " + quoted(e["message"].string()) + "},\n";
    o += "};\n\nstatic constexpr std::int32_t kPalette[256] = {";
    std::map<int, int> known;
    for (const Value& e : palette["entries"].items()) known[e["index"].integer()] = hexColor(e["rgb"].string());
    for (int i = 0; i < 256; ++i) {
        char b[16];
        std::snprintf(b, sizeof b, "0x%06X,", known.count(i + 1) ? known[i + 1] : classicColor(i));
        o += i % 12 ? " " : "\n    ";
        o += b;
    }
    o += "\n};\n\nstatic constexpr MenuRow kMenus[] = {\n";
    for (const Value& m : menus["commands"].items()) {
        int code = m["code"].integer();
        o += "    {" + std::to_string(code) + ", " + std::to_string(m["last"].integer(code)) + ", " + quoted(m["menu"].string()) + ", " + quoted(m["name"].string()) + "},\n";
    }
    o += "};\n\nstatic constexpr AttributeRow kAttributes[] = {\n";
    for (const Value& a : model["attributes"].items())
        o += "    {" + quoted(a["key"].string()) + ", '" + a["idealType"].string().substr(0, 1) + "', " + (a["modifiable"].boolean() ? "true" : "false") + ", " + (a["searchable"].boolean() ? "true" : "false") + "},\n";
    std::uint32_t mask = 0;
    for (const Value& l : model["locks"].items()) mask |= std::uint32_t(l["mask"].integer());
    return o + "};\n\nstatic constexpr std::uint32_t kLockMask = " + std::to_string(mask) + ";\n";
}

std::string manifest(const Value& commands) {
    auto entry = [](const std::string& theme, const std::string& syntax, bool safe) {
        Value v = Value::object();
        v.append("theme", theme);
        v.append("syntax", syntax);
        v.append("threadSafe", safe);
        return v;
    };
    Value m = Value::object(), list = Value::array();
    m.append("name", "4D Draw");
    m.append("id", 28410);
    list.push(entry("", commands["area"].string(), false));
    for (const Value& c : commands["commands"].items()) list.push(entry("4D Draw: " + c["theme"].string(), c["syntax"].string(), c["threadSafe"].boolean()));
    m.append("commands", std::move(list));
    return m.dump(2) + "\n";
}

std::string constants(const Value& model, const Value& events, const Value& menus) {
    std::string o = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\" ?>\n<!-- Generated from contracts/*.json by drawctl contract emit. Do not edit. -->\n"
                    "<xliff version=\"1.0\" xmlns:d4=\"http://www.4d.com/d4-ns\">\n<header>\n    <note>4D Draw</note>\n</header>\n";
    struct Group { std::string id, title; std::vector<std::pair<int, std::string>> items; };
    std::vector<Group> groups;
    auto cap = [](std::string s) { if (!s.empty()) s[0] = char(s[0] >= 'a' ? s[0] - 32 : s[0]); return s; };
    Group g{"dr_attributes", "4D Draw Attributes", {}};
    for (const Value& a : model["attributes"].items()) g.items.push_back({a["code"].integer(), "DR Attribute " + words(a["key"].string())});
    groups.push_back(g);
    g = {"dr_locks", "4D Draw Lock Masks", {}};
    for (const Value& a : model["locks"].items()) g.items.push_back({a["mask"].integer(), "DR Lock " + words(a["key"].string())});
    groups.push_back(g);
    g = {"dr_objects", "4D Draw Object Types", {}};
    for (const auto& m : model["objectTypes"].members()) g.items.push_back({std::stoi(m.first), "DR " + cap(m.second.string()) + " object"});
    groups.push_back(g);
    g = {"dr_units", "4D Draw Units", {}};
    for (const Value& a : model["units"].items()) g.items.push_back({a["code"].integer(), "DR Unit " + a["key"].string()});
    groups.push_back(g);
    g = {"dr_events", "4D Draw Events", {}};
    for (const Value& a : events["events"].items()) g.items.push_back({a["code"].integer(), "DR Event " + words(a["key"].string())});
    groups.push_back(g);
    g = {"dr_scopes", "4D Draw Scopes", {{0, "DR Scope selected"}, {-1, "DR Scope all"}, {-2, "DR Scope defaults"}, {-3, "DR Scope highlighted text"}, {-4, "DR Scope foreground"}, {-5, "DR Scope background"}}};
    groups.push_back(g);
    g = {"dr_tools", "4D Draw Tools", {}};
    for (const Value& a : menus["commands"].items()) if (a["menu"].string() == "Tools") g.items.push_back({a["code"].integer(), "DR Tool " + lower(a["name"].string())});
    groups.push_back(g);
    o += "<group resname=\"themes\">\n";
    for (const Group& k : groups) o += "    <trans-unit id=\"" + k.id + "\" resname=\"" + k.id + "\" translate=\"no\">\n        <source>" + xml(k.title) + "</source>\n    </trans-unit>\n";
    o += "</group>\n";
    for (const Group& k : groups) {
        o += "<group restype=\"x-4DK#\" d4:groupName=\"" + k.id + "\">\n";
        int n = 0;
        for (const auto& [value, name] : k.items)
            o += "    <trans-unit d4:value=\"" + std::to_string(value) + "\" id=\"" + k.id + "_" + std::to_string(++n) + "\"><source>" + xml(name.substr(0, 31)) + "</source></trans-unit>\n";
        o += "</group>\n";
    }
    return o + "</xliff>\n";
}

}  // namespace

std::map<std::string, std::string> generate(const std::string& root, std::string& error) {
    std::map<std::string, Value> in;
    for (const char* n : {"commands", "errors", "palette", "menu-commands", "model", "events", "dependencies"}) {
        std::string text, why;
        fs::path p = fs::path(root) / "contracts" / (std::string(n) + ".json");
        if (!read(p, text)) { error = "cannot read " + p.string(); return {}; }
        if (!json::parse(text, in[n], &why)) { error = p.string() + ": " + why; return {}; }
    }
    std::map<std::string, std::string> out;
    out["Draw/src/core/Tables.inc"] = tables(in["commands"], in["errors"], in["palette"], in["menu-commands"], in["model"]);
    out["Draw/manifest.json"] = manifest(in["commands"]);
    out["Draw/constants.xlf"] = constants(in["model"], in["events"], in["menu-commands"]);
    return out;
}

int run(const std::string& root, bool emit) {
    std::string error;
    auto files = generate(root, error);
    if (files.empty()) { std::fprintf(stderr, "drawctl: error: %s\n", error.c_str()); return 3; }
    int code = 0;
    for (const auto& [path, content] : files) {
        fs::path p = fs::path(root) / path;
        std::string now;
        bool same = read(p, now) && now == content;
        if (same) continue;
        if (!emit) { std::fprintf(stderr, "drawctl: error: %s does not match the contracts\n", path.c_str()); code = 1; continue; }
        std::error_code ec;
        fs::create_directories(p.parent_path(), ec);
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        f << content;
        if (!f) { std::fprintf(stderr, "drawctl: error: cannot write %s\n", p.string().c_str()); return 4; }
        std::fprintf(stderr, "drawctl: info: wrote %s\n", path.c_str());
    }
    std::string deps, cmake;                              // Skia.cmake is hand-written; its hashes must agree
    read(fs::path(root) / "contracts/dependencies.json", deps);
    read(fs::path(root) / "Draw/cmake/Skia.cmake", cmake);
    Value d;
    json::parse(deps, d);
    for (const Value& k : d["dependencies"].items())
        for (const Value& a : k["archives"].items())
            if (cmake.find(a["sha256"].string()) == std::string::npos) { std::fprintf(stderr, "drawctl: error: Skia.cmake lacks the hash of %s\n", a["file"].string().c_str()); code = 1; }
    return code;
}

}  // namespace dr::contract
