// drawctl: the drawing core without 4D.
#include "Contract.h"
#include "Exec.h"
#include "Files.h"
#include "../core/Internal.h"
#include "../core/Persistence.h"
#include "../render/Renderer.h"
#include "Version.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <set>

using namespace dr;
using Json = json::Value;

namespace {

struct Usage { std::string message; };
struct Failure { int code; std::string message; };
int g_level = 1;                                             // 0 error, 1 warn, 2 info, 3 debug
void log(int level, const std::string& m) { static const char* n[] = {"error", "warn", "info", "debug"}; if (level <= g_level) std::cerr << "drawctl: " << n[level] << ": " << m << "\n"; }

const char* kHelp =
    "drawctl - 4D Draw documents without 4D\n\n"
    "  drawctl version [--json]\n"
    "  drawctl info INPUT\n"
    "  drawctl validate INPUT...\n"
    "  drawctl render INPUT --output OUT [--format png|svg|pdf|jpeg|4dw] [--scale N | --dpi N]\n"
    "          [--background transparent|#RRGGBB] [--scope document|foreground|background | --ids 1,2]\n"
    "          [--canvas paper|adaptive] [--values FILE] [--quality 1-100] [--no-embed] [--text-as-paths]\n"
    "  drawctl pdf INPUT [--page N --output OUT] [--dpi N] [--password TEXT]\n"
    "  drawctl exec [--input FILE] [--output FILE] [--check] [--stop-on-error] [--root DIR] [--blob-dir DIR]\n"
    "  drawctl diff A B [--scale N] [--channel-threshold N] [--max-ratio N] [--output DIFF.png]\n"
    "  drawctl contract check|emit --root DIR\n\n"
    "Global: --quiet, --log-level error|warn|info|debug, --help, --version. - is standard input or output.\n"
    "Exit codes: 0 success, 1 failed, 2 usage, 3 invalid input, 4 file, 5 different, 70 internal.\n";

struct Arguments {
    std::vector<std::string> positional;
    std::map<std::string, std::string> options;
    bool has(const char* k) const { return options.count(k) != 0; }
    std::string get(const char* k, const std::string& d = "") const { auto i = options.find(k); return i == options.end() ? d : i->second; }
    double number(const char* k, double d, double lo, double hi) const {
        if (!has(k)) return d;
        double v;
        if (!json::parseNumber(get(k), v) || v < lo || v > hi) throw Usage{std::string("--") + k + " must be a number from " + json::formatNumber(lo) + " to " + json::formatNumber(hi) + "."};
        return v;
    }
    std::string word(const char* k, const std::string& d, const std::set<std::string>& allowed) const {
        std::string v = get(k, d);
        if (!allowed.count(v)) throw Usage{std::string("--") + k + ": unknown value " + v};
        return v;
    }
};
Arguments parse(const std::vector<std::string>& a, std::size_t from, const std::set<std::string>& values, const std::set<std::string>& flags) {
    Arguments r;
    bool open = true;
    for (std::size_t i = from; i < a.size(); ++i) {
        std::string s = a[i];
        if (!open || s == "-" || s.rfind("-", 0) != 0) { r.positional.push_back(s); continue; }
        if (s == "--") { open = false; continue; }
        if (s == "-o") s = "--output";
        if (s.rfind("--", 0) != 0) throw Usage{"Unknown option " + s};
        std::string k = s.substr(2), v;
        std::size_t e = k.find('=');
        bool attached = e != std::string::npos;
        if (attached) { v = k.substr(e + 1); k = k.substr(0, e); }
        if (flags.count(k) || k == "quiet") { if (attached) throw Usage{"--" + k + " takes no value."}; }
        else if (values.count(k) || k == "log-level") { if (!attached) { if (++i >= a.size()) throw Usage{"--" + k + " needs a value."}; v = a[i]; } }
        else throw Usage{"Unknown option --" + k};
        if (r.options.count(k)) throw Usage{"--" + k + " is given twice."};
        r.options[k] = v;
    }
    if (r.has("quiet")) g_level = 0;
    if (r.has("log-level")) { static const std::map<std::string, int> l{{"error", 0}, {"warn", 1}, {"info", 2}, {"debug", 3}}; auto i = l.find(r.get("log-level")); if (i == l.end()) throw Usage{"--log-level: unknown value " + r.get("log-level")}; g_level = i->second; }
    return r;
}
void count(const Arguments& a, std::size_t lo, std::size_t hi) { if (a.positional.size() < lo) throw Usage{"An argument is missing."}; if (a.positional.size() > hi) throw Usage{"Too many arguments: " + a.positional[hi]}; }

Bytes read(const std::string& p) {
    auto r = cli::readFile(p);
    if (!r) throw Failure{4, (r.error == Err::notFound ? "File not found: " : "Cannot read ") + p};
    return std::move(r.value);
}
void write(const std::string& p, const Bytes& b) { if (cli::writeFile(p, b) != Err::ok) throw Failure{4, "Cannot write " + p}; }

struct Input { std::string format; Snapshot doc; };
Input load(const std::string& path) {
    Bytes b = read(path);
    Input r;
    auto e = render::embeddedDocument(b);
    if (e.error != Err::noPicture && !e) throw Failure{3, path + ": the embedded document is damaged"};
    if (e) r.format = b[0] == 0x89 ? "png" : "svg"; else { r.format = "4dw"; e.value = std::move(b); e.error = Err::ok; }
    auto d = Document::parse(e.value);
    if (!d) throw Failure{3, path + ": " + errorMessage(d.error)};
    r.doc = std::move(d.value);
    return r;
}
void visit(const std::vector<ObjectPtr>& v, const std::function<void(const Object&)>& f) { for (const auto& o : v) { f(*o); if (auto* g = std::get_if<Group>(&o->shape)) visit(g->children, f); } }

int version(const Arguments& a) {
    count(a, 0, 0);
    if (!a.has("json")) { std::cout << "drawctl " << kVersion << "\n"; return 0; }
    Json v = Json::object();
    v.append("version", kVersion);
    v.append("documentVersion", 1);
    v.append("protocol", 1);
    v.append("skia", "m144-e2e6623374-4");
#if defined(__APPLE__)
    v.append("platform", sizeof(void*) == 8 &&
#if defined(__arm64__)
        true ? "macos-arm64" : "macos");
#else
        true ? "macos-x64" : "macos");
#endif
#elif defined(_WIN32)
    v.append("platform", "windows-x64");
#else
    v.append("platform", "linux-x64");
#endif
    std::cout << v.dump() << "\n";
    return 0;
}
int info(const Arguments& a) {
    count(a, 1, 1);
    Input in = load(a.positional[0]);
    Json v = Json::object(), size = Json::object(), objects = Json::object(), fonts = Json::array(), resources = Json::array();
    v.append("format", in.format);
    v.append("version", 1);
    size.append("width", in.doc.settings.width);
    size.append("height", in.doc.settings.height);
    v.append("page", size);
    std::map<std::string, int> counts;
    std::set<std::string> names;
    static const std::map<ObjectType, const char*> types{{ObjectType::text, "text"}, {ObjectType::picture, "picture"}, {ObjectType::bitmap, "bitmap"}, {ObjectType::rectangle, "rectangle"}, {ObjectType::polygon, "polygon"}, {ObjectType::oval, "oval"}, {ObjectType::arc, "arc"}, {ObjectType::line, "line"}, {ObjectType::group, "group"}};
    int total = 0;
    visit(in.doc.objects, [&](const Object& o) { ++total; ++counts[types.at(o.type)]; if (auto* t = std::get_if<Text>(&o.shape)) { names.insert(t->style.font); for (const auto& r : t->runs) names.insert(r.style.font); } });
    objects.append("total", total);
    for (const auto& [k, n] : counts) objects.append(k, n);
    v.append("objects", objects);
    for (const auto& n : names) { Json f = Json::object(); f.append("name", n); f.append("installed", services().installed(n)); fonts.push(f); }
    v.append("fonts", fonts);
    for (const auto& [k, r] : in.doc.resources) { Json f = Json::object(); f.append("sha256", k); f.append("mime", r.mime); f.append("width", r.width); f.append("height", r.height); f.append("bytes", r.bytes ? r.bytes->size() : 0); resources.push(f); }
    v.append("resources", resources);
    std::cout << v.dump() << "\n";
    return 0;
}
int validate(const Arguments& a) {
    count(a, 1, SIZE_MAX);
    int code = 0;
    for (const auto& p : a.positional) {
        Json v = Json::object(), errors = Json::array();
        std::vector<Issue> issues;
        auto b = cli::readFile(p);
        if (!b) { issues.push_back({"", b.error == Err::notFound ? "File not found" : "Cannot be read"}); code = 4; }
        else {
            auto e = render::embeddedDocument(b.value);
            const Bytes& t = e ? e.value : b.value;
            Json j;
            std::string why;
            if (!json::parse(std::string_view(reinterpret_cast<const char*>(t.data()), t.size()), j, &why)) issues.push_back({"", why});
            else if (auto r = fromJson(j, &issues); !r && issues.empty()) issues.push_back({"", errorMessage(r.error)});
            if (!issues.empty() && !code) code = 3;
        }
        for (const auto& i : issues) { Json e = Json::object(); e.append("pointer", i.pointer); e.append("message", i.message); errors.push(e); }
        v.append("path", p);
        v.append("valid", issues.empty());
        v.append("errors", errors);
        std::cout << v.dump() << "\n";
    }
    return code;
}
std::int32_t hex(const std::string& s) {
    if (s.size() != 7 || s[0] != '#' || s.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) throw Usage{"A colour is #RRGGBB: " + s};
    return std::int32_t(std::stoul(s.substr(1), nullptr, 16));
}
int renderCommand(const Arguments& a) {
    count(a, 1, 1);
    std::string out = a.get("output");
    if (out.empty()) throw Usage{"--output is required."};
    std::string f = a.get("format");
    if (f.empty()) {
        if (out == "-") throw Usage{"--format is required with --output -."};
        auto dot = out.rfind('.');
        f = dot == std::string::npos ? "" : lower(out.substr(dot + 1));
        if (f == "jpg") f = "jpeg";
    }
    if (f != "png" && f != "svg" && f != "pdf" && f != "jpeg" && f != "4dw") throw Usage{"Unknown format: " + f};
    if (a.has("scale") && a.has("dpi")) throw Usage{"--scale and --dpi exclude each other."};
    if (a.has("ids") && a.has("scope")) throw Usage{"--ids and --scope exclude each other."};
    render::ExportOptions o;
    o.scale = a.has("dpi") ? a.number("dpi", 144, 7, 1152) / 72 : a.number("scale", 2, 0.1, 16);
    o.jpegQuality = int(a.number("quality", 90, 1, 100));
    o.embedDocument = !a.has("no-embed");
    o.textAsPaths = a.has("text-as-paths");
    if (std::string b = a.get("background", "transparent"); b != "transparent") o.background = hex(b);
    std::string scope = a.word("scope", "document", {"document", "foreground", "background"});
    bool adaptive = a.word("canvas", "paper", {"paper", "adaptive"}) == "adaptive";
    std::vector<ObjectId> ids;
    if (a.has("ids")) {
        std::string s = a.get("ids") + ",";
        for (std::size_t p = 0, e; (e = s.find(',', p)) != std::string::npos; p = e + 1) { double n; if (!json::parseNumber(s.substr(p, e - p), n) || n < 1 || n != std::floor(n)) throw Usage{"--ids is a list of object numbers."}; ids.push_back(std::int32_t(n)); }
    }
    Input in = load(a.positional[0]);
    Document d;
    d.load(in.doc);
    if (a.has("values")) {
        Bytes b = read(a.get("values"));
        cli::Values values;
        if (!json::parse(std::string_view(reinterpret_cast<const char*>(b.data()), b.size()), values.map) || !values.map.isObject()) throw Failure{3, "--values must be a JSON object"};
        Settings s = d.state().settings;
        s.showValues = true;
        d.transact("", [&](Document& t) { t.setSettings(s); return Err::ok; });
        d.refresh([&](Object& k) { auto* t = std::get_if<Text>(&k.shape); if (!t) return false; for (auto& r : t->references) { auto v = values.evaluate(r); r.value = v ? v.value : ""; } detail::layout(k, true); return true; });
    }
    for (ObjectId id : ids) if (!d.find(id)) throw Failure{1, "There is no object " + std::to_string(id)};
    Bytes document = d.serialize(), result;
    if (f == "4dw") result = document;
    else {
        Layer layer = scope == "foreground" ? Layer::foreground : scope == "background" ? Layer::background : Layer::all;
        Scene scene = buildScene(d.state(), render::textEngine(), layer, ids);
        if (!ids.empty()) { bool first = true; for (ObjectId id : ids) { Rect b = detail::inkBounds(*d.find(id)); scene.area = first ? b : unite(scene.area, b); first = false; } }
        Result<Bytes> r;
        if (f == "pdf" && ids.empty()) { PrintRequest p = detail::printRequest(d.state(), layer); r = render::pdf(p.pages, p.pages[0].area.width, p.pages[0].area.height); }
        else if (adaptive && f == "png") {
            if (!o.background) o.background = std::int32_t(0x1C1C1E);
            r = render::encodeAdaptive(scene, o, o.embedDocument ? &document : nullptr);
        } else r = render::encode(scene, f == "png" ? render::Format::png : f == "svg" ? render::Format::svg : f == "pdf" ? render::Format::pdf : render::Format::jpeg, o, o.embedDocument ? &document : nullptr);
        if (!r) throw Failure{1, errorMessage(r.error)};
        result = std::move(r.value);
    }
    write(out, result);
    return 0;
}
int pdfCommand(const Arguments& a) {
    count(a, 1, 1);
    Bytes b = read(a.positional[0]);
    auto need = [&](Err e) { if (e != Err::ok) throw Failure{e == Err::badFileType || e == Err::permission ? 3 : 1, errorMessage(e)}; };
    if (a.has("page") != a.has("output")) throw Usage{"--page and --output belong together."};
    if (a.has("page")) {
        auto r = render::pdfPage(b, a.get("password"), int(a.number("page", 1, 1, 1e6)), a.number("dpi", 200, 72, 600), a.has("dpi") ? 0 : 64e6);
        need(r.error);
        write(a.get("output"), *r.value.picture.bytes);
        log(2, std::to_string(r.value.pixelWidth) + " x " + std::to_string(r.value.pixelHeight) + " " + r.value.picture.mime);
        return 0;
    }
    auto r = render::pdfPages(b, a.get("password"));
    need(r.error);
    for (Point s : r.value) std::cout << json::formatNumber(s.x) << " x " << json::formatNumber(s.y) << "\n";
    return 0;
}
int diff(const Arguments& a) {
    count(a, 2, 2);
    double scale = a.number("scale", 2, 0.1, 16), threshold = a.number("channel-threshold", 2, 0, 255), most = a.number("max-ratio", 0, 0, 1);
    render::Pixels p[2];
    for (int i = 0; i < 2; ++i) {
        const std::string& path = a.positional[std::size_t(i)];
        Bytes b = read(path);
        // Pictures are compared as pixels, documents are rendered first.
        if (b.size() > 1 && b[0] == 0x89) p[i] = render::pixels(b);
        else { Input in = load(path); render::ExportOptions o; o.scale = scale; o.embedDocument = false; auto r = render::encode(buildScene(in.doc, render::textEngine()), render::Format::png, o, nullptr); if (!r) throw Failure{1, errorMessage(r.error)}; p[i] = render::pixels(r.value); }
        if (p[i].bgra.empty()) throw Failure{3, path + ": not a picture or document"};
    }
    int w = std::max(p[0].width, p[1].width), h = std::max(p[0].height, p[1].height), delta = 0;
    long long changed = 0;
    render::Pixels out{w, h, Bytes(std::size_t(w) * std::size_t(h) * 4)};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        int d = 0;
        for (int k = 0; k < 4; ++k) {
            int v[2] = {-1, -1};
            for (int i = 0; i < 2; ++i) if (x < p[i].width && y < p[i].height) v[i] = p[i].bgra[(std::size_t(y) * std::size_t(p[i].width) + std::size_t(x)) * 4 + std::size_t(k)];
            d = std::max(d, v[0] < 0 || v[1] < 0 ? 255 : std::abs(v[0] - v[1]));
        }
        delta = std::max(delta, d);
        bool c = d > threshold;
        changed += c;
        std::uint8_t* q = &out.bgra[(std::size_t(y) * std::size_t(w) + std::size_t(x)) * 4];
        q[0] = q[1] = c ? 0 : 255; q[2] = 255; q[3] = c ? 255 : 40;
        if (!c) q[0] = q[1] = q[2] = 40;
    }
    double ratio = w && h ? double(changed) / (double(w) * h) : 0;
    if (a.has("output")) { auto r = render::encodePixels(out.bgra.data(), w, h, std::size_t(w) * 4, 1); if (!r) throw Failure{1, "Cannot encode the difference"}; write(a.get("output"), r.value); }
    Json v = Json::object();
    v.append("width", w);
    v.append("height", h);
    v.append("changed", std::int64_t(changed));
    v.append("ratio", ratio);
    v.append("maxDelta", delta);
    std::cout << v.dump() << "\n";
    return ratio > most ? 5 : 0;
}

int run(const std::vector<std::string>& a) {
    std::size_t at = 1;
    while (at < a.size() && (a[at] == "--quiet" || a[at] == "--log-level" || a[at].rfind("--log-level=", 0) == 0)) at += a[at] == "--log-level" ? 2 : 1;
    if (at >= a.size()) throw Usage{"A command is required. See drawctl --help."};
    std::string c = a[at];
    if (c == "--help" || std::find(a.begin() + std::ptrdiff_t(at), a.end(), "--help") != a.end()) { std::cout << kHelp; return 0; }
    if (c == "--version") { std::cout << "drawctl " << kVersion << "\n"; return 0; }
    std::vector<std::string> v(a.begin(), a.end());
    v.erase(v.begin() + std::ptrdiff_t(at));                 // the command; global options may stand on either side
    if (c == "contract") {
        Arguments k = parse(v, 1, {"root"}, {});
        count(k, 1, 1);
        if (k.positional[0] != "check" && k.positional[0] != "emit") throw Usage{"contract check or contract emit"};
        if (!k.has("root")) throw Usage{"--root is required."};
        return contract::run(k.get("root"), k.positional[0] == "emit");
    }
    render::install();
    if (c == "version") return version(parse(v, 1, {}, {"json"}));
    if (c == "info") return info(parse(v, 1, {}, {}));
    if (c == "validate") return validate(parse(v, 1, {}, {}));
    if (c == "render") return renderCommand(parse(v, 1, {"output", "format", "scale", "dpi", "background", "scope", "ids", "canvas", "values", "quality"}, {"no-embed", "text-as-paths"}));
    if (c == "pdf") return pdfCommand(parse(v, 1, {"page", "output", "dpi", "password"}, {}));
    if (c == "diff") return diff(parse(v, 1, {"scale", "channel-threshold", "max-ratio", "output"}, {}));
    if (c == "exec") {
        Arguments k = parse(v, 1, {"input", "output", "root", "blob-dir"}, {"check", "stop-on-error"});
        count(k, 0, 0);
        return cli::exec({k.get("input", "-"), k.get("output", "-"), k.get("root", "."), k.get("blob-dir"), k.has("check"), k.has("stop-on-error")});
    }
    throw Usage{"Unknown command: " + c};
}
int guarded(const std::vector<std::string>& a) {
    cli::binaryStreams();
    try { return run(a); }
    catch (const Usage& u) { log(0, u.message); return 2; }
    catch (const Failure& f) { log(0, f.message); return f.code; }
    catch (const std::exception& e) { log(0, e.what()); return 70; }
}

}  // namespace

#if defined(_WIN32)
#include <windows.h>
int wmain(int n, wchar_t** v) {
    std::vector<std::string> a;
    for (int i = 0; i < n; ++i) {
        int k = WideCharToMultiByte(CP_UTF8, 0, v[i], -1, nullptr, 0, nullptr, nullptr);
        std::string s(std::size_t(k), '\0');
        WideCharToMultiByte(CP_UTF8, 0, v[i], -1, s.data(), k, nullptr, nullptr);
        s.pop_back();
        a.push_back(s);
    }
    return guarded(a);
}
#else
int main(int n, char** v) { return guarded({v, v + n}); }
#endif
