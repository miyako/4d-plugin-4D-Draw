#include "Exec.h"
#include "Files.h"
#include "../core/Format.h"
#include "../core/Persistence.h"
#include "../core/Services.h"
#include "../core/Text.h"
#include "../render/Renderer.h"
#include "Version.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#if DRAW_HAS_UI
#include "../ui/Editor.h"
#endif

namespace dr::cli {

using json::Value;

const Value* Values::field(std::int32_t t, std::int32_t f) const { return map.find("[" + std::to_string(t) + "]" + std::to_string(f)); }
Result<std::string> Values::evaluate(const Reference& r) const {
    const Value* v = r.kind == Reference::Kind::expression ? map.find(r.expression) : map.find("[" + r.tableName + "]" + r.fieldName);
    if (!v && r.kind == Reference::Kind::field) v = field(r.table, r.field);
    if (!v) return {{}, Err::misc};
    if (v->isNumber()) return {formatValue(v->number(), r.format)};
    return {v->string()};
}

namespace {

class SessionHost final : public Host {
public:
    explicit SessionHost(std::string root) : root_(std::move(root)) {}
    Values values;
    Bytes board;
    std::string boardText;

    std::int32_t process() override { return 1; }
    bool mayUseInterface() override { return true; }
    Result<std::string> evaluate(const Reference& r) override { return values.evaluate(r); }
    Result<PictureValue> pictureField(std::int32_t, std::int32_t) override { return {{}, Err::badTableField}; }
    Err writeField(std::int32_t t, std::int32_t f, const dr::Value& v) override {
        std::string k = "[" + std::to_string(t) + "]" + std::to_string(f);
        if (!values.map.has(k)) return Err::badTableField;
        if (auto* s = std::get_if<std::string>(&v.v)) values.map.set(k, *s);
        else if (auto* i = std::get_if<std::int32_t>(&v.v)) values.map.set(k, *i);
        else if (auto* d = std::get_if<double>(&v.v)) values.map.set(k, *d);
        else if (auto* j = std::get_if<JsonText>(&v.v)) values.map.set(k, j->utf8);
        else return Err::badFieldType;
        return Err::ok;
    }
    Result<dr::Value> readField(std::int32_t t, std::int32_t f) override {
        auto* v = values.field(t, f);
        if (!v) return {{}, Err::badTableField};
        return v->isNumber() ? Result<dr::Value>{{v->number()}} : Result<dr::Value>{{v->string()}};
    }
    Result<FieldInfo> fieldInfo(std::int32_t t, std::int32_t f) override {
        auto* v = values.field(t, f);
        if (!v) return {{}, Err::badTableField};
        return {{"Table_" + std::to_string(t), "Field_" + std::to_string(f), v->isNumber() ? FieldInfo::Kind::number : FieldInfo::Kind::text}};
    }
    bool tableExists(std::int32_t t) override {
        std::string k = "[" + std::to_string(t) + "]";
        for (const auto& m : values.map.members()) if (m.first.rfind(k, 0) == 0) return true;
        return false;
    }
    Result<Bytes> readFile(const std::string& p) override { std::string f; if (Err e = allowed(p, f); e != Err::ok) return {{}, e}; return cli::readFile(f); }
    Err writeFile(const std::string& p, const Bytes& b) override { std::string f; if (Err e = allowed(p, f); e != Err::ok) return e; return cli::writeFile(f, b); }
    Result<std::string> chooseFile(bool, std::string&) override {               // DR_FILE answers the dialog in tests
        const char* p = std::getenv("DR_FILE");
        return p ? Result<std::string>{p} : Result<std::string>{{}, Err::cancelled};
    }
    void callMethod(const std::string&, std::span<const dr::Value>) override {}
    Result<PictureValue> clipboard() override { return board.empty() ? Result<PictureValue>{{}, Err::clipboardNoPicture} : Result<PictureValue>{{board, "image/png"}}; }
    Err setClipboard(const PictureValue& p) override { board = p.bytes; boardText.clear(); return Err::ok; }
    std::string clipboardText() override { return boardText; }
    void setClipboardText(const std::string& s) override { boardText = s; board.clear(); }
    Err print(const PrintRequest&) override { return Err::disabled; }

    Err allowed(const std::string& p, std::string& full) {
        if (p.empty()) return Err::notFound;
        auto root = pathOf(root_), file = pathOf(p);
        if (!inside(root, file)) return Err::permission;
        auto u = (file.is_absolute() ? file : root / file).u8string();
        full.assign(reinterpret_cast<const char*>(u.data()), u.size());
        return Err::ok;
    }
private:
    std::string root_;
};

struct Fault { const char* code; std::string message; };

struct Session {
    const ExecOptions& o;
    SessionHost host;
    int blobs = 0;
#if DRAW_HAS_UI
    std::map<AreaId, std::unique_ptr<ui::Editor>> editors;
    void work(ui::Editor& e, const std::shared_ptr<Area>& area) {
        for (std::int32_t m : e.takeMenuCommands()) e.report(runMenu(host, area, m));
        for (auto& f : e.takeCalls()) e.report(f(host));
    }
    ui::Editor& editor(AreaId id, const std::shared_ptr<Area>& a) {
        auto& e = editors[id];
        if (!e) { e = std::make_unique<ui::Editor>(a); e->setViewport(800, 600, 2); }
        return *e;
    }
#endif
    explicit Session(const ExecOptions& k) : o(k), host(k.root) {}

    static std::vector<double> numbers(const Value& v) { std::vector<double> a; for (const auto& i : v.items()) a.push_back(i.number()); return a; }
    dr::Value argument(const Value& v, const ParameterInfo& p) {
        auto wrong = [&](const char* what) { return Fault{"argument_type", std::string(p.name) + " must be " + what + "."}; };
        if (v.isNull()) return {};
        switch (p.token) {
            case 'L': if (v.isBool()) return {std::int32_t(v.boolean())}; if (!v.isNumber()) throw wrong("a number"); return v.isInteger() && std::fabs(v.number()) < 2147483648.0 ? dr::Value{v.integer()} : dr::Value{v.number()};
            case '8': if (!v.isNumber()) throw wrong("a number"); return {v.number()};
            case 'T': if (v.isNumber()) return {json::formatNumber(v.number())}; if (!v.isString()) throw wrong("a string"); return {v.string()};
            case 'Y': {
                if (!v.isArray()) throw wrong("an array");
                if (v.size() && v.items()[0].isString()) { TextArray t; for (const auto& i : v.items()) t.push_back(i.string()); return {t}; }
                return {numbers(v)};
            }
            case 'P': case 'O': {
                if (!v.isObject() || !v["file"].isString()) throw wrong("{\"file\": path}");
                std::string f;
                if (host.allowed(v["file"].string(), f) != Err::ok) throw Fault{"blob_missing", "Outside the root folder: " + v["file"].string()};
                auto b = cli::readFile(f);
                if (!b) throw Fault{"blob_missing", "Cannot read " + v["file"].string()};
                return p.token == 'P' ? dr::Value{PictureValue{b.value, ""}} : dr::Value{b.value};
            }
            default: if (!v.isObject()) throw wrong("an object"); return {JsonText{v.dump()}};
        }
    }
    Value blob(const Bytes& b, const std::string& mime) {
        Value v = Value::object();
        v.append("mime", mime);
        v.append("bytes", b.size());
        v.append("sha256", sha256(b));
        if (!o.blobs.empty()) {
            std::string ext = mime == "image/png" ? ".png" : mime == "image/svg+xml" ? ".svg" : mime == "application/pdf" ? ".pdf" : mime == "image/jpeg" ? ".jpg" : mime == "application/json" ? ".4dw" : ".bin";
            std::string name = "blob-" + std::to_string(++blobs) + ext;
            cli::writeFile(o.blobs + "/" + name, b);
            v.append("file", name);
        }
        return v;
    }
    Value plain(const dr::Value& v) {
        if (auto* i = std::get_if<std::int32_t>(&v.v)) return *i;
        if (auto* d = std::get_if<double>(&v.v)) return *d;
        if (auto* s = std::get_if<std::string>(&v.v)) return *s;
        if (auto* a = std::get_if<Array>(&v.v)) { Value j = Value::array(); for (double d : *a) j.push(d); return j; }
        if (auto* a = std::get_if<TextArray>(&v.v)) { Value j = Value::array(); for (const auto& s : *a) j.push(s); return j; }
        if (auto* p = std::get_if<PictureValue>(&v.v)) return blob(p->bytes, p->mime);
        if (auto* b = std::get_if<Bytes>(&v.v)) {
            auto starts = [&](std::string_view s) { return b->size() >= s.size() && std::equal(s.begin(), s.end(), b->begin(), [](char x, std::uint8_t y) { return std::uint8_t(x) == y; }); };
            return blob(*b, starts("\x89PNG") ? "image/png" : starts("%PDF") ? "application/pdf" : starts("\xFF\xD8") ? "image/jpeg" : starts("{") ? "application/json" : starts("<?xml") ? "image/svg+xml" : "application/octet-stream");
        }
        if (auto* j = std::get_if<JsonText>(&v.v)) { Value x; json::parse(j->utf8, x); return x; }
        return nullptr;
    }
    static bool matches(const Value& want, const Value& got, double tolerance) {
        if (want.isNumber() && got.isNumber()) return std::fabs(want.number() - got.number()) <= tolerance;
        if (want.type() != got.type()) return false;
        if (want.isArray()) { if (want.size() != got.size()) return false; for (std::size_t i = 0; i < want.size(); ++i) if (!matches(want.items()[i], got.items()[i], tolerance)) return false; return true; }
        if (want.isObject()) { for (const auto& [k, v] : want.members()) { auto* g = got.find(k); if (!g || !matches(v, *g, tolerance)) return false; } return true; }
        return want == got;
    }

    void command(const Value& q, Value& r) {
        const CommandInfo* c = findCommand(q["cmd"].string());
        if (!c) throw Fault{"unknown_command", "Unknown command: " + q["cmd"].string()};
        std::vector<dr::Value> args;
        const auto& a = q["args"].items();
        if (int(a.size()) > c->maxArgs) throw Fault{"argument_count", std::string(c->name) + " takes " + std::to_string(c->maxArgs) + " arguments."};
        for (std::size_t i = 0; i < a.size(); ++i) args.push_back(c->parameters[i].output ? dr::Value{} : argument(a[i], c->parameters[i]));
        CallResult k = call(host, c->selector, args);
        r.append("ok", k.error == Err::ok);
        r.append("error", std::int32_t(k.error));
        if (k.error != Err::ok) r.append("message", lastErrorText(1));
        if (c->returns && !std::holds_alternative<std::monostate>(k.result.v)) r.append("result", plain(k.result));
        std::sort(k.outputs.begin(), k.outputs.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
        if (!k.outputs.empty()) {
            Value out = Value::object();
            for (const auto& [i, v] : k.outputs) out.append(c->parameters[std::size_t(i)].name, plain(v));
            r.append("out", out);
        }
    }
    bool operation(const Value& q, Value& r) {                    // false: end the session
        const std::string& op = q["op"].string();
        auto ok = [&] { r.append("ok", true); r.append("error", 0); };
        auto failed = [&](Err e) { r.append("ok", e == Err::ok); r.append("error", std::int32_t(e)); if (e != Err::ok) r.append("message", errorMessage(e)); };
        if (op == "ping") ok();
        else if (op == "close") { ok(); return false; }
        else if (op == "version") { ok(); r.append("result", kVersion); }
        else if (op == "reset") {
#if DRAW_HAS_UI
            editors.clear();
#endif
            Registry::shared().clear();
            processClosed(1);
            host.values.map = Value::object();
            ok();
        } else if (op == "variables") { for (const auto& [k, v] : q["values"].members()) host.values.map.set(k, v); ok(); }
        else {
            auto area = Registry::shared().get(q["area"].integer());
            if (!area) { failed(Err::badArea); return true; }
#if DRAW_HAS_UI
            ui::Editor& e = editor(q["area"].integer(), area);
            if (op == "input") {
                for (const auto& i : q["events"].items()) {
                    using T = ui::Input::Type;
                    static const std::map<std::string, T> types{{"mouseDown", T::mouseDown}, {"mouseUp", T::mouseUp}, {"mouseMove", T::mouseMove}, {"wheel", T::wheel}, {"text", T::text}, {"key", T::key}, {"marked", T::marked}, {"focusIn", T::focusIn}, {"focusOut", T::focusOut}};
                    using K = ui::Key;
                    static const std::map<std::string, K> keys{{"backspace", K::backspace}, {"delete", K::del}, {"left", K::left}, {"right", K::right}, {"up", K::up}, {"down", K::down}, {"home", K::home}, {"end", K::end}, {"pageUp", K::pageUp}, {"pageDown", K::pageDown}, {"enter", K::enter}, {"escape", K::escape}, {"tab", K::tab}, {"h", K::h}, {"v", K::v}};
                    ui::Input n{};
                    n.type = types.at(i["type"].string());
                    n.at = {i["x"].number(), i["y"].number()};
                    n.dx = i["dx"].number();
                    n.dy = i["dy"].number();
                    n.clicks = i["clicks"].integer(1);
                    n.modifiers = std::uint32_t(i["modifiers"].integer());
                    if (auto k = keys.find(i["key"].string()); k != keys.end()) n.key = k->second;
                    n.text = toUtf16(i["text"].string());
                    n.caretInMarked = std::int32_t(n.text.size());
                    e.handle(n);
                    std::vector<std::uint8_t> frame(1600 * 1200 * 4);     // panels and menus need a frame per event
                    e.render(frame.data(), 1600, 1200, 1600 * 4);
                    work(e, area);
                }
                std::vector<std::int32_t> events;
                deliverEvents(host, area, [&](std::int32_t v) { events.push_back(v); });
                ok();
                Value v = Value::array();
                for (auto k : events) v.push(k);
                r.append("events", v);
            } else {
                int w = q["width"].integer(800), h = q["height"].integer(600);
                double s = q["scale"].number(2);
                int pw = int(std::ceil(w * s)), ph = int(std::ceil(h * s));
                e.setViewport(w, h, s);
                e.setDark(q["appearance"].string() == "dark");
                Bytes px(std::size_t(pw) * std::size_t(ph) * 4);
                for (int k = 0; k < 3; ++k) { e.render(px.data(), pw, ph, std::size_t(pw) * 4); work(e, area); }
                auto png = render::encodePixels(px.data(), pw, ph, std::size_t(pw) * 4, s);
                failed(png ? host.writeFile(q["path"].string(), png.value) : png.error);
            }
#else
            failed(Err::disabled);
#endif
        }
        return true;
    }
    // What the schema asks of a request; the message says where it fails.
    static void validate(const Value& q) {
        auto bad = [](const std::string& m) { throw Fault{"schema", m}; };
        if (!q.isObject()) bad("A request is an object.");
        const Value* id = q.find("id");
        if (!id || !(id->isInteger() || id->isString())) bad("id must be an integer or a string.");
        bool c = q.has("cmd"), p = q.has("op");
        if (c == p) bad("A request has either cmd or op.");
        auto only = [&](std::initializer_list<const char*> keys) { for (const auto& m : q.members()) if (std::none_of(keys.begin(), keys.end(), [&](const char* k) { return m.first == k; })) bad("Unknown property: " + m.first); };
        if (c) {
            only({"id", "cmd", "args", "expect"});
            if (!q["cmd"].isString()) bad("cmd must be a string.");
            if (q.has("args") && !q["args"].isArray()) bad("args must be an array.");
            if (q.has("expect")) {
                if (!q["expect"].isObject()) bad("expect must be an object.");
                for (const auto& m : q["expect"].members()) if (m.first != "error" && m.first != "result" && m.first != "out" && m.first != "tolerance") bad("Unknown property: expect." + m.first);
            }
            return;
        }
        const std::string& op = q["op"].string();
        if (op == "version" || op == "ping" || op == "reset" || op == "close") only({"id", "op"});
        else if (op == "variables") { only({"id", "op", "values"}); if (!q["values"].isObject()) bad("values must be an object."); }
        else if (op == "input") {
            only({"id", "op", "area", "events"});
            if (!q["area"].isInteger()) bad("area must be an integer.");
            if (!q["events"].isArray() || !q["events"].size()) bad("events must be a list.");
            for (const auto& e : q["events"].items()) { const std::string& t = e["type"].string(); if (t != "mouseDown" && t != "mouseUp" && t != "mouseMove" && t != "wheel" && t != "text" && t != "key" && t != "marked" && t != "focusIn" && t != "focusOut") bad("Unknown event type: " + t); }
        } else if (op == "snapshot") {
            only({"id", "op", "area", "width", "height", "scale", "appearance", "path"});
            if (!q["area"].isInteger() || !q["path"].isString()) bad("snapshot needs area and path.");
            if (q["width"].integer(1) < 1 || q["width"].integer(1) > 8192 || q["height"].integer(1) < 1 || q["height"].integer(1) > 8192 || q["scale"].number(1) < 1 || q["scale"].number(1) > 8) bad("The snapshot size is out of range.");
        } else bad("Unknown op: " + op);
    }
};

}  // namespace

int exec(const ExecOptions& o) {
    std::ifstream file;
    std::ofstream target;
    if (o.input != "-") { file.open(pathOf(o.input), std::ios::binary); if (!file) { std::cerr << "drawctl: error: Cannot read " << o.input << "\n"; return 4; } }
    if (o.output != "-") { target.open(pathOf(o.output), std::ios::binary); if (!target) { std::cerr << "drawctl: error: Cannot write " << o.output << "\n"; return 4; } }
    std::istream& in = o.input == "-" ? std::cin : file;
    std::ostream& out = o.output == "-" ? std::cout : target;
    Session s(o);
    std::string line;
    int number = 0, faults = 0, passed = 0, failed = 0;
    while (std::getline(in, line)) {
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) continue;
        Value q, r = Value::object();
        bool more = true;
        const Value* id = nullptr;
        try {
            std::string why;
            if (line.size() > 16u << 20) throw Fault{"parse", "The line is longer than 16 MiB."};
            if (!json::parse(line, q, &why)) throw Fault{"parse", why};
            id = q.isObject() ? q.find("id") : nullptr;
            if (id && !id->isInteger() && !id->isString()) id = nullptr;
            Session::validate(q);
            r.append("id", *id);
            if (q.has("cmd")) s.command(q, r); else more = s.operation(q, r);
            if (o.check && q.has("expect")) {
                const Value& e = q["expect"];
                double t = e["tolerance"].number(1e-6);
                bool pass = true;
                for (const char* k : {"error", "result", "out"}) if (auto* w = e.find(k)) { auto* g = r.find(k); pass &= g && Session::matches(*w, *g, t); }
                r.append("pass", pass);
                ++(pass ? passed : failed);
                if (!pass) std::cerr << "drawctl: error: line " << number << ": expected " << e.dump() << ", got " << r.dump() << "\n";
            }
        } catch (const Fault& f) {
            ++faults;
            r = Value::object();
            r.append("id", id ? *id : Value());
            r.append("ok", false);
            Value v = Value::object();
            v.append("code", f.code);
            v.append("message", f.message);
            v.append("line", number);
            r.append("fault", v);
        }
        out << r.dump() << "\n" << std::flush;
        if (!out) { std::cerr << "drawctl: error: Cannot write the output\n"; return 4; }
        if (!more || (faults && o.stop)) break;
    }
    if (o.check) std::cerr << "drawctl: info: " << passed << " passed, " << failed << " failed, " << faults << " faults\n";
    return faults ? 3 : failed ? 1 : 0;
}

}  // namespace dr::cli
