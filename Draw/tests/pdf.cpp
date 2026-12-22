// Place PDF Page. The files are written here, so that sizes and colours are known.
#include "test.h"
#include "../src/core/Commands.h"
#include "../src/core/Internal.h"
#include "../src/core/Json.h"
#include "../src/core/PdfPage.h"
#include "../src/render/Renderer.h"
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <thread>

using namespace dr;

namespace {

struct Page { std::string box, extra, content; };
Bytes pdfOf(const std::vector<Page>& pages) {
    std::string s = "%PDF-1.4\n", kids;
    std::vector<std::size_t> at;
    auto object = [&](const std::string& body) { at.push_back(s.size()); s += std::to_string(at.size()) + " 0 obj\n" + body + "\nendobj\n"; };
    for (std::size_t i = 0; i < pages.size(); ++i) kids += std::to_string(4 + i * 2) + " 0 R ";
    object("<</Type/Catalog/Pages 2 0 R>>");
    object("<</Type/Pages/Count " + std::to_string(pages.size()) + "/Kids[" + kids + "]>>");
    object("<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>");
    for (std::size_t i = 0; i < pages.size(); ++i) {
        object("<</Type/Page/Parent 2 0 R/MediaBox[" + pages[i].box + "]" + pages[i].extra + "/Resources<</Font<</F 3 0 R>>>>/Contents " + std::to_string(5 + i * 2) + " 0 R>>");
        object("<</Length " + std::to_string(pages[i].content.size()) + ">>\nstream\n" + pages[i].content + "\nendstream");
    }
    std::size_t start = s.size();
    char line[32];
    s += "xref\n0 " + std::to_string(at.size() + 1) + "\n0000000000 65535 f \n";
    for (std::size_t k : at) { std::snprintf(line, sizeof line, "%010zu 00000 n \n", k); s += line; }
    s += "trailer\n<</Size " + std::to_string(at.size() + 1) + "/Root 1 0 R>>\nstartxref\n" + std::to_string(start) + "\n%%EOF\n";
    return {s.begin(), s.end()};
}
const std::string kRedTopLeft = "1 0 0 rg 0 100 150 100 re f";        // PDF counts from the bottom

struct FileHost final : Host {
    std::map<std::string, Bytes> files;
    std::string chosen;
    std::int32_t process() override { return 1; }
    bool mayUseInterface() override { return !chosen.empty(); }
    Result<std::string> evaluate(const Reference&) override { return {""}; }
    Result<PictureValue> pictureField(std::int32_t, std::int32_t) override { return {{}, Err::badTableField}; }
    Err writeField(std::int32_t, std::int32_t, const Value&) override { return Err::badTableField; }
    Result<Value> readField(std::int32_t, std::int32_t) override { return {{}, Err::badTableField}; }
    Result<Bytes> readFile(const std::string& p) override { auto i = files.find(p); return i == files.end() ? Result<Bytes>{{}, Err::notFound} : Result<Bytes>{i->second}; }
    Err writeFile(const std::string&, const Bytes&) override { return Err::disabled; }
    Result<std::string> chooseFile(bool, std::string& type) override { CHECK(type == "pdf"); return {chosen}; }
    void callMethod(const std::string&, std::span<const Value>) override {}
};
Value L(std::int32_t v) { return {v}; }
Value T(std::string v) { return {std::move(v)}; }
Value J(std::string v) { for (char& c : v) if (c == '\'') c = '"'; return {JsonText{std::move(v)}}; }

struct Test {
    FileHost host;
    std::int32_t id = 0;
    std::int32_t object = 0;
    Test() {
        render::install();
        id = std::get<std::int32_t>(run("DR New offscreen area", {}).result.v);
        host.files["two.pdf"] = pdfOf({{"0 0 300 200", "", kRedTopLeft + " BT /F 20 Tf 10 20 Td (Secret plan) Tj ET"}, {"0 0 100 400", "", "0 0 1 rg 0 0 100 400 re f"}});
        host.files["turned.pdf"] = pdfOf({{"0 0 300 200", "/Rotate 90", kRedTopLeft}});
        host.files["cropped.pdf"] = pdfOf({{"0 0 300 200", "/CropBox[100 100 200 200]", kRedTopLeft}});
        host.files["text.pdf"] = {'h', 'e', 'l', 'l', 'o'};
        host.files["empty.pdf"] = {};
    }
    ~Test() { run("DR DELETE OFFSCREEN AREA", {L(id)}); }
    CallResult run(const char* name, std::vector<Value> args) { return call(host, findCommand(name)->selector, args); }
    Err place(const std::string& path, int page = 1, const std::string& options = "{}") {
        auto r = run("DR Place PDF page", {L(id), T(path), L(page), J(options)});
        object = std::get<std::int32_t>(r.result.v);
        return r.error;
    }
    Snapshot state() { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); return a->document.state(); }
    std::string saved() { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); Bytes b = a->document.serialize(); return {b.begin(), b.end()}; }
    std::uint32_t pixel(double x, double y) {                          // of the drawing at 72 dpi
        Scene s = buildScene(state(), render::textEngine());
        s.area = {0, 0, 700, 800};
        std::vector<std::uint8_t> p(700 * 800 * 4);
        CHECK(render::raster(s, 1, render::CanvasAppearance::paper, p.data(), 700, 800, 700 * 4) == Err::ok);
        auto* q = &p[(std::size_t(y) * 700 + std::size_t(x)) * 4];
        return std::uint32_t(q[2]) << 16 | std::uint32_t(q[1]) << 8 | q[0];
    }
};

}  // namespace

TEST(pdf_place) {
    Test t;
    std::int32_t box = std::get<std::int32_t>(t.run("DR Draw rectangle", {L(t.id), {1.0}, {1.0}, {2.0}, {2.0}, L(0), {0.0}}).result.v);
    CHECK(t.run("DR SELECT", {L(t.id), L(box), L(1)}).error == Err::ok);
    Snapshot before = t.state();
    CHECK(t.place("two.pdf") == Err::ok);
    Snapshot s = t.state();
    CHECK(s.objects.size() == 2 && s.objects[0]->id == t.object && t.object != box);        // at the back
    const Object& o = *s.objects[0];
    CHECK(o.type == ObjectType::picture && o.locks == detail::lockMask());
    CHECK(o.frame == (Rect{0, 0, 300, 200}));
    CHECK(s.settings.width == before.settings.width);
    CHECK(t.pixel(20, 20) == 0xFF0000 && t.pixel(200, 20) == 0xFFFFFF && t.pixel(20, 120) == 0xFFFFFF);
    CHECK(t.saved().find("Secret") == std::string::npos && t.saved().find("%PDF") == std::string::npos);
    CHECK(t.saved().find("\"version\":1") != std::string::npos);  // an ordinary picture: any version opens it
    CHECK(t.run("DR DO COMMAND", {L(t.id), L(2001)}).error == Err::ok);                      // one undo step
    CHECK(t.state().objects.size() == 1);

    CHECK(t.place("two.pdf", 2, "{'x':1,'y':2,'lock':false,'dpi':72}") == Err::ok);
    const Object b = *t.state().objects[0];
    CHECK(b.locks == 0 && b.frame == (Rect{72, 144, 100, 400}));
    CHECK(t.place("two.pdf", 2, "{'resize':true}") == Err::ok);
    CHECK(t.state().settings.width == 100 && t.state().settings.height == 400);
}

TEST(pdf_turned_and_cropped) {
    Test t;
    CHECK(t.place("turned.pdf") == Err::ok);                           // clockwise: the red corner is top right
    CHECK(t.state().objects[0]->frame == (Rect{0, 0, 200, 300}));
    CHECK(t.pixel(180, 20) == 0xFF0000 && t.pixel(20, 20) == 0xFFFFFF && t.pixel(180, 200) == 0xFFFFFF);
    Test u;
    CHECK(u.place("cropped.pdf") == Err::ok);
    CHECK(u.state().objects[0]->frame == (Rect{0, 0, 100, 100}));
    CHECK(u.pixel(25, 50) == 0xFF0000 && u.pixel(75, 50) == 0xFFFFFF);
}

TEST(pdf_errors) {
    Test t;
    std::ifstream f(std::string(__FILE__).substr(0, std::string(__FILE__).find_last_of("/\\")) + "/documents/locked.pdf", std::ios::binary);
    t.host.files["locked.pdf"] = Bytes((std::istreambuf_iterator<char>(f)), {});
    CHECK(!t.host.files["locked.pdf"].empty());
    t.host.files["huge.pdf"] = pdfOf({{"0 0 14000 14000", "", kRedTopLeft}});
    struct { const char* path; int page; const char* options; Err expected; } cases[] = {
        {"none.pdf", 1, "{}", Err::notFound}, {"text.pdf", 1, "{}", Err::badFileType}, {"empty.pdf", 1, "{}", Err::badFileType},
        {"two.pdf", 0, "{}", Err::outOfRange}, {"two.pdf", 3, "{}", Err::outOfRange}, {"two.pdf", 1, "{'dpi':10}", Err::outOfRange},
        {"two.pdf", 1, "{'dpi':'high'}", Err::outOfRange}, {"two.pdf", 1, "{'size':1}", Err::outOfRange}, {"two.pdf", 1, "{'x':1e9}", Err::badCoordinates},
        {"locked.pdf", 1, "{}", Err::permission}, {"locked.pdf", 1, "{'password':'guess'}", Err::permission},
        {"huge.pdf", 1, "{'dpi':200}", Err::bitmapTooLarge}, {"huge.pdf", 1, "{'dpi':50,'resize':true}", Err::outOfRange}, {"huge.pdf", 1, "{'resize':true,'dpi':72}", Err::bitmapTooLarge}};
    for (const auto& c : cases) {
        Err e = t.place(c.path, c.page, c.options);
        if (e != c.expected) std::printf("  %s %d %s: %d, not %d\n", c.path, c.page, c.options, int(e), int(c.expected));
        CHECK(e == c.expected && t.object == 0 && t.state().objects.empty());
    }
    CHECK(t.place("huge.pdf", 1, "{'resize':true}") == Err::badDocumentSize && t.state().objects.empty());
    CHECK(t.place("locked.pdf", 1, "{'password':'open sesame'}") == Err::ok);
    CHECK(t.pixel(20, 20) == 0xFF2600 && t.saved().find("sesame") == std::string::npos);   // Apple's Generic RGB red, in sRGB

    auto pages = t.run("DR Get PDF pages", {T("two.pdf")});
    json::Value v;
    CHECK(pages.error == Err::ok && json::parse(std::get<JsonText>(pages.result.v).utf8, v));
    CHECK(v["pages"].items().size() == 2 && v["pages"].items()[1]["height"].number() == 400);
    CHECK(t.run("DR Get PDF pages", {T("locked.pdf")}).error == Err::permission);
    CHECK(t.run("DR Get PDF pages", {T("locked.pdf"), T("open sesame")}).error == Err::ok);
}

TEST(pdf_large_pages) {
    render::install();
    Bytes b = pdfOf({{"0 0 3370 2384", "", kRedTopLeft}, {"0 0 7000 7000", "", kRedTopLeft}, {"0 0 1 1", "", ""}});
    auto a0 = render::pdfPage(b, "", 1, 200, 64e6), big = render::pdfPage(b, "", 2, 200, 64e6), dot = render::pdfPage(b, "", 3, 200, 64e6);
    CHECK(a0 && a0.value.pixelWidth == 9361 && a0.value.pixelHeight == 6622);            // still 200 dpi
    CHECK(big && std::abs(big.value.pixelWidth - 8000) < 2 && big.value.width == 7000);
    CHECK(dot && dot.value.pixelWidth == 3);
}

TEST(pdf_menu) {
    Test t;
    CHECK(t.run("DR DO COMMAND", {L(t.id), L(1015)}).error == Err::disabled);                // no interface here
    t.host.chosen = "two.pdf";
    CHECK(t.run("DR DO COMMAND", {L(t.id), L(1015)}).error == Err::ok);
    auto a = Registry::shared().get(t.id);
    CHECK(a->panel == 1015 && a->pdf && a->pdf->pages.size() == 2 && t.state().objects.empty());
    t.host.chosen = "text.pdf";
    CHECK(t.run("DR DO COMMAND", {L(t.id), L(1015)}).error == Err::badFileType);
}

TEST(pdf_damaged_files) {
    render::install();
    Bytes good = pdfOf({{"0 0 300 200", "", kRedTopLeft + " BT /F 20 Tf 10 20 Td (Plan) Tj ET q 1 0 0 1 5 5 cm 0 0 m 50 50 l S Q"}, {"0 0 100 400", "", "0 0 1 rg 0 0 100 400 re f"}});
    std::mt19937 r(7);
    int drawn = 0, refused = 0;
    for (int i = 0; i < 3000; ++i) {
        Bytes b = good;
        for (int k = 1 + int(r() % 12); k > 0; --k) b[r() % b.size()] = std::uint8_t(r());
        if (i % 5 == 0) b.resize(r() % b.size());
        auto p = render::pdfPage(b, "", 1, 72, 1e6);
        p ? ++drawn : ++refused;
        CHECK(p || p.error == Err::badFileType || p.error == Err::outOfRange || p.error == Err::permission || p.error == Err::bitmapTooLarge);
    }
    std::printf("  %d drawn, %d refused\n", drawn, refused);
    CHECK(drawn > 100 && refused > 100);
}

TEST(pdf_two_processes) {
    render::install();
    Bytes b = pdfOf({{"0 0 300 200", "", kRedTopLeft}});
    auto one = render::pdfPage(b, "", 1, 100, 0);
    std::atomic<int> wrong = 0;
    std::vector<std::thread> all;
    for (int i = 0; i < 6; ++i) all.emplace_back([&] { for (int k = 0; k < 30; ++k) { auto p = render::pdfPage(b, "", 1, 100, 0); if (!p || *p.value.picture.bytes != *one.value.picture.bytes) ++wrong; } });
    for (auto& t : all) t.join();
    CHECK(wrong == 0);
}
