// The core through its one entry point, without 4D: random drawings, undo, broken files, speed.
#include "test.h"
#include "../src/core/Commands.h"
#include "../src/core/Internal.h"
#include "../src/render/Renderer.h"
#include <chrono>
#include <cstdlib>
#include <random>
#include <string>

using namespace dr;

namespace {

struct TestHost final : Host {
    int evaluations = 0;
    std::int32_t process() override { return 1; }
    bool mayUseInterface() override { return false; }
    Result<std::string> evaluate(const Reference& r) override { ++evaluations; return {"<" + r.expression + ">"}; }
    Result<PictureValue> pictureField(std::int32_t, std::int32_t) override { return {{}, Err::badTableField}; }
    Err writeField(std::int32_t, std::int32_t, const Value&) override { return Err::badTableField; }
    Result<Value> readField(std::int32_t, std::int32_t) override { return {{}, Err::badTableField}; }
    Result<Bytes> readFile(const std::string&) override { return {{}, Err::disabled}; }
    Err writeFile(const std::string&, const Bytes&) override { return Err::disabled; }
    Result<std::string> chooseFile(bool, std::string&) override { return {{}, Err::cancelled}; }
    void callMethod(const std::string&, std::span<const Value>) override {}
};
TestHost host;

CallResult dr_(const char* name, std::vector<Value> args) { return call(host, findCommand(name)->selector, args); }
std::int32_t integer(const CallResult& r) { auto p = std::get_if<std::int32_t>(&r.result.v); return p ? *p : -1; }
Value L(std::int32_t v) { return {v}; }
Value D(double v) { return {v}; }
Value T(std::string v) { return {std::move(v)}; }
std::int32_t newArea() { render::install(); return integer(dr_("DR New offscreen area", {})); }
Bytes saved(std::int32_t area) { auto a = Registry::shared().get(area); std::lock_guard g(a->mutex); return a->document.serialize(); }

// Any command, with arguments that are often right and sometimes absurd.
struct Random {
    std::mt19937_64 g;
    int i(int a, int b) { return std::uniform_int_distribution<int>(a, b)(g); }
    double d(double a, double b) { return std::uniform_real_distribution<double>(a, b)(g); }
    double real() {
        switch (i(0, 24)) {
            case 0: return 0;
            case 1: return -1;
            case 2: return 1e9;
            case 3: return -32000;
            case 4: return std::nan("");
            case 5: return HUGE_VAL;
            default: return std::round(d(-2, 12) * 1000) / 1000;
        }
    }
    int integer(const std::string& name) {
        if (name == "scope" || name == "objectID") return i(0, 9) < 6 ? i(1, 40) : i(-6, 0);
        if (i(0, 15) == 0) return i(-2147483647, 2147483647);
        if (name == "mode" || name == "action" || name == "frame" || name == "expansion") return i(0, 1);
        if (name.find("nchor") != std::string::npos || name == "horizontal" || name == "vertical") return i(0, 3);
        if (name == "start" || name == "length" || name == "amount") return i(0, 359);
        if (name.find("olor") != std::string::npos) return i(-1, 0xFFFFFF);
        return i(-1, 12);
    }
    std::string text() { static const char* t[] = {"", "Hello", "日本語 😀 text", "line\nline", "a\tb\r\nc", "שלום abc", "1", "-3.5", "Arial", "e\u0301\u200d"}; return t[i(0, 9)]; }
};
bool excluded(std::string_view n) {   // needs a database, or changes other areas
    for (const char* x : {"DR NEW DRAWING", "DR DELETE OFFSCREEN AREA", "DR New offscreen area", "DR OPEN DOCUMENT", "DR SAVE DOCUMENT", "DR SET GLOBAL PREFERENCES",
                          "DR SET AREA OPTIONS", "DR Objects to bitmap", "DR ADD TO BITMAP", "DR EXPERT MODE", "DR AREA TO AREA"}) if (n == x) return true;
    return false;
}
void randomCommands(Random& r, std::int32_t area, int count) {
    auto table = commandTable();
    static const char* drawing[] = {"DR Draw rectangle", "DR Draw oval", "DR Draw line", "DR Draw text", "DR Draw arc", "DR Array to polygon"};
    for (int k = 0; k < count; ++k) {
        const CommandInfo* c = r.i(0, 3) == 0 ? findCommand(drawing[r.i(0, 5)]) : &table[std::size_t(r.i(0, int(table.size()) - 1))];
        if (excluded(c->name)) continue;
        std::vector<Value> args;
        for (const auto& p : c->parameters) {
            std::string name = p.name;
            if (args.empty() && p.token == 'L') { args.push_back(L(r.i(0, 30) ? area : r.i(0, 1) ? 0 : 99999)); continue; }
            switch (p.token) {
                case 'L': args.push_back(L(r.integer(name))); break;
                case '8': args.push_back(D(r.real())); break;
                case 'T': args.push_back(T(r.text())); break;
                case 'Y': { Array a; for (int n = r.i(0, 8); n > 0; --n) a.push_back(r.real()); args.push_back({a}); break; }
                case 'P': args.push_back({PictureValue{}}); break;
                default: args.push_back({JsonText{"{}"}});
            }
        }
        if (int(args.size()) > c->minArgs && r.i(0, 3) == 0) args.resize(std::size_t(r.i(c->minArgs, int(args.size()))));
        call(host, c->selector, args);
    }
}
void keep(const Bytes& a, const Bytes& b) {              // DR_TEST_KEEP=<path>: the two versions, to compare
    const char* f = std::getenv("DR_TEST_KEEP");
    if (!f) return;
    for (int n = 0; n < 2; ++n) if (FILE* o = std::fopen((std::string(f) + (n ? "2" : "1")).c_str(), "wb")) { const Bytes& x = n ? b : a; std::fwrite(x.data(), 1, x.size(), o); std::fclose(o); }
}
int scale() { const char* s = std::getenv("DR_TEST_SCALE"); return s ? std::max(1, std::atoi(s)) : 1; }
double seconds(const std::function<void()>& f) {
    auto t = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

}  // namespace

// R9, and a property of undo: random commands, then parse(serialize) is equal, undoing everything
// gives the first document and redoing everything the last one.
TEST(random_documents) {
    std::size_t objects = 0;
    for (int seed = 0; seed < 1000 * scale(); ++seed) {
        Random r{std::mt19937_64(std::uint64_t(seed))};
        std::int32_t id = newArea();
        auto a = Registry::shared().get(id);
        a->document.setUndoLevels(100000);
        randomCommands(r, id, 60);
        Bytes now = saved(id);
        auto back = Document::parse(now);
        CHECK(back.error == Err::ok);
        if (back.error != Err::ok) {
            std::printf("  seed %d, error %d\n", seed, int(back.error));
            keep(now, {});
            break;
        }
        Document copy;
        copy.load(std::move(back.value));
        Bytes again = copy.serialize();
        bool same = again == now;
        if (!same) keep(now, again);
        CHECK(same);
        objects += a->document.state().objects.size();
        if (seed % 10 == 0) {
            Document& d = a->document;
            while (d.undo()) {}
            Bytes first = d.serialize();
            while (d.redo()) {}
            bool redone = d.serialize() == now;
            CHECK(redone);
            while (d.undo()) {}
            bool undone = d.serialize() == first && d.state().objects.empty();
            CHECK(undone);
            if (!redone || !undone) { same = false; keep(first, d.serialize()); }
        }
        if (!same) { std::printf("  seed %d\n", seed); break; }
        dr_("DR DELETE OFFSCREEN AREA", {L(id)});
    }
    std::printf("  %zu objects\n", objects);
    CHECK(objects > 4000);
}

// R10: changed bytes in drawings, pictures and SVG files never crash and never change the area.
TEST(broken_files) {
    Random r{std::mt19937_64(7)};
    std::int32_t id = newArea(), other = newArea();
    randomCommands(r, id, 80);
    dr_("DR Draw text", {L(id), D(1), D(1), D(3), D(2), T("日本語 text"), L(0), L(0)});
    std::vector<Bytes> files{saved(id)};
    for (const char* f : {"png", "svg"}) {
        auto e = dr_("DR Export to blob", {L(id), L(-1), T(f), {JsonText{"{\"scale\":0.2}"}}});
        CHECK(e.error == Err::ok);
        files.push_back(std::get<Bytes>(e.result.v));
    }
    // The same drawing with everything of file version 2
    auto shape = dr_("DR Draw rectangle", {L(id), D(1), D(1), D(2), D(2), L(0), D(0)}), line = dr_("DR Draw line", {L(id), D(1), D(1), D(2), D(2)});
    std::int32_t box = std::get<std::int32_t>(shape.result.v), join = std::get<std::int32_t>(line.result.v);
    CHECK(dr_("DR SET OBJECT", {L(id), L(box), {JsonText{R"({"style":"card","line":{"dash":[4,2],"cap":"round"},"data":{"source":"s","key":7,"rules":[{"set":"fill.color","when":[{"field":"a","op":"in","value":[1,2]}],"value":"#FF0000"},{"set":"line.width","field":"b","scale":{"from":[0,9],"to":[1,5]}}]}})"}}}).error == Err::ok);
    CHECK(dr_("DR SET OBJECT", {L(id), L(join), {JsonText{R"({"connector":{"from":{"object":)" + std::to_string(box) + R"(,"port":"top","gap":2},"route":"elbow"}})"}}}).error == Err::ok);
    files.push_back(saved(id));
    dr_("DR Draw oval", {L(other), D(1), D(1), D(2), D(2), L(0)});
    int accepted = 0, refused = 0;
    for (int k = 0; k < 6000 * scale(); ++k) {
        std::size_t f = std::size_t(r.i(0, 9));
        Bytes b = files[f < 4 ? 0 : f < 7 ? 3 : f == 7 ? 1 : 2];
        for (int n = r.i(1, 6); n > 0 && !b.empty(); --n) {
            std::size_t at = std::size_t(r.i(0, int(b.size()) - 1));
            switch (r.i(0, 4)) {
                case 0: b[at] = std::uint8_t(r.i(0, 255)); break;
                case 1: b.erase(b.begin() + std::ptrdiff_t(at), b.begin() + std::ptrdiff_t(std::min(b.size(), at + std::size_t(r.i(1, 40))))); break;
                case 2: b.insert(b.begin() + std::ptrdiff_t(at), std::uint8_t("{}[]\",:0-e"[r.i(0, 9)])); break;
                case 3: { std::size_t to = std::size_t(r.i(0, int(b.size()) - 1)), len = std::min<std::size_t>(30, b.size() - std::max(at, to)); for (std::size_t i = 0; i < len; ++i) b[to + i] = b[at + i]; break; }
                case 4: if (b[at] >= '0' && b[at] <= '9') b[at] = std::uint8_t('0' + r.i(0, 9)); break;
            }
        }
        if (f < 7) { Document::parse(b).error == Err::ok ? ++accepted : ++refused; continue; }
        Bytes before = saved(other);
        auto e = dr_("DR PICTURE TO AREA", {L(other), {PictureValue{b, f == 7 ? "image/png" : "image/svg+xml"}}});
        if (e.error != Err::ok) { ++refused; CHECK(saved(other) == before); }
        else ++accepted;
    }
    std::printf("  %d accepted, %d refused\n", accepted, refused);
    CHECK(refused > 1000);
}

// L18: a failure halfway changes nothing, not even the undo history.
TEST(atomic_arrays) {
    std::int32_t id = newArea();
    for (int k = 0; k < 4; ++k) dr_("DR Draw rectangle", {L(id), D(k), D(1), D(k + 1), D(2), L(0), D(0)});
    auto a = Registry::shared().get(id);
    Bytes before = saved(id);
    std::string undo = a->document.undoLabel();
    auto e = dr_("DR ARRAY TO ATTRIBUTE", {L(id), L(-1), L(5), {Array{1, 2, -3, 4}}});
    CHECK(e.error != Err::ok);
    CHECK(saved(id) == before);
    CHECK(a->document.undoLabel() == undo);
}

// L3 and L4 for every command: a missing area is error 1 and a missing object error 2.
TEST(missing_area_and_object) {
    int areas = 0, scopes = 0;
    std::int32_t id = newArea();
    dr_("DR Draw rectangle", {L(id), D(1), D(1), D(2), D(2), L(0), D(0)});
    for (const auto& c : commandTable()) {
        auto args = [&](std::int32_t area, std::int32_t scope) {
            std::vector<Value> v;
            for (const auto& p : c.parameters) {
                std::string n = p.name;
                v.push_back(n == "area" || n == "source" ? L(area) : n == "scope" ? L(scope) : p.token == 'L' ? L(1) : p.token == '8' ? D(1) : p.token == 'T' ? T("png")
                            : p.token == 'Y' ? Value{Array{1, 2, 3}} : p.token == 'P' ? Value{PictureValue{}} : Value{JsonText{"{}"}});
            }
            return v;
        };
        if (c.parameters.empty()) continue;
        std::string first = c.parameters[0].name;
        if (first != "area") continue;
        auto r = call(host, c.selector, args(9999, 1));
        if (r.error != Err::badArea && r.error != Err::disabled) std::printf("  %s: %d\n", c.name, int(r.error));
        CHECK(r.error == Err::badArea || r.error == Err::disabled);
        ++areas;
        if (c.parameters.size() < 2 || std::string(c.parameters[1].name) != "scope") continue;
        bool refusesObjects = std::string(c.name) == "DR ALIGN" || std::string(c.name) == "DR GROUP";   // the selection or everything
        Bytes before = saved(id);
        r = call(host, c.selector, args(id, 9999));
        if (r.error != Err::badObject && r.error != Err::disabled && !refusesObjects) std::printf("  %s: %d\n", c.name, int(r.error));
        CHECK(r.error == Err::badObject || r.error == Err::disabled || (r.error == Err::badScope && refusesObjects));
        CHECK(saved(id) == before);
        ++scopes;
    }
    std::printf("  %d with an area, %d with a scope\n", areas, scopes);
    CHECK(areas > 100 && scopes > 50);
}

// L13: each lock stops its own attribute only.
TEST(locks) {
    for (int n : {0, 1, 3, 5, 7, 11, 12, 13, 14, 15, 16, 17, 19, 20, 21, 22, 23, 24, 25}) {
        std::int32_t id = newArea();
        dr_("DR Draw rectangle", {L(id), D(1), D(1), D(2), D(2), L(0), D(0)});
        CHECK(dr_("DR LOCK", {L(id), L(1), L(1 << n), L(1)}).error == Err::ok);
        for (int m : {0, 3, 5, 7, 11, 13, 16, 24}) CHECK_EQ(integer(dr_("DR Get attribute lock", {L(id), L(1), L(m)})), int(m == n));
    }
}

// Codes that only the 2004 manual defines, not the design documents.
TEST(line_ends) {
    std::int32_t id = newArea();
    std::int32_t t = integer(dr_("DR Draw text", {L(id), D(1), D(1), D(3), D(2), T("a\r\nb\rc\nd"), L(0), L(0)}));
    CHECK_EQ(std::get<std::string>(dr_("DR Get text", {L(id), L(t)}).result.v), std::string("a\rb\rc\rd"));
}
TEST(legacy_codes) {
    std::int32_t id = newArea();
    CHECK(dr_("DR SET GLOBAL PREFERENCES", {L(-1), L(-1), L(0), L(2), T(""), T("")}).error == Err::ok);     // the grid is on in new drawings
    std::int32_t snapping = newArea();
    CHECK_EQ(integer(dr_("DR Get display", {L(snapping), L(1)})), 0);
    auto snap = [](std::int32_t a) { return Registry::shared().get(a)->document.state().settings.ruler.snap; };
    CHECK(!snap(id));
    CHECK(snap(snapping));
    dr_("DR NEW DRAWING", {L(id)});
    CHECK(snap(id));
    CHECK(dr_("DR SET GLOBAL PREFERENCES", {L(-1), L(-1), L(0), L(1), T(""), T("")}).error == Err::ok);
    CHECK(!snap(newArea()));
}

// Speed goals of the specification, on whatever computer runs this. Printed; only gross failures fail.
TEST(speed) {
    std::int32_t id = newArea();
    double t = seconds([&] { for (int k = 0; k < 10000; ++k) dr_("DR Draw rectangle", {L(id), D(k % 100 * 0.07), D(k / 100 * 0.1), D(k % 100 * 0.07 + 0.05), D(k / 100 * 0.1 + 0.08), L(0), D(0)}); });
    std::printf("  draw 10,000 rectangles: %.3f s (goal 1)\n", t);
    CHECK(t < 10);
    Bytes b = saved(id);
    t = seconds([&] { CHECK(Document::parse(b).error == Err::ok); });
    std::printf("  open 10,000 objects: %.3f s (goal 1)\n", t);
    CHECK(t < 10);
    std::int32_t small = newArea();
    for (int k = 0; k < 1000; ++k) dr_("DR Draw oval", {L(small), D(k % 40 * 0.18), D(k / 40 * 0.35), D(k % 40 * 0.18 + 0.15), D(k / 40 * 0.35 + 0.3), L(0)});
    t = seconds([&] { for (int k = 0; k < 10; ++k) dr_("DR MOVE", {L(small), L(1 + k), D(0.01), D(0), L(1)}); });
    std::printf("  move one of 1,000: %.3f ms\n", t * 100);
}
