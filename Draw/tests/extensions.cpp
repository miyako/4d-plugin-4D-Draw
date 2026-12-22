// Format 2: effects, connectors and live data, through the commands.
#include "test.h"
#include "../src/core/Commands.h"
#include "../src/core/Geometry.h"
#include "../src/core/Internal.h"
#include "../src/core/Json.h"
#include "../src/core/Persistence.h"
#include "../src/core/Route.h"
#include "../src/core/Styles.h"
#include "../src/render/Renderer.h"
#include <chrono>
#include <cstring>
#include <random>
#include <string>

using namespace dr;

namespace {

struct NoHost final : Host {
    std::int32_t process() override { return 1; }
    bool mayUseInterface() override { return false; }
    Result<std::string> evaluate(const Reference& r) override { return {"<" + r.expression + ">"}; }
    Result<PictureValue> pictureField(std::int32_t, std::int32_t) override { return {{}, Err::badTableField}; }
    Err writeField(std::int32_t, std::int32_t, const Value&) override { return Err::badTableField; }
    Result<Value> readField(std::int32_t, std::int32_t) override { return {{}, Err::badTableField}; }
    Result<Bytes> readFile(const std::string&) override { return {{}, Err::disabled}; }
    Err writeFile(const std::string&, const Bytes&) override { return Err::disabled; }
    Result<std::string> chooseFile(bool, std::string&) override { return {{}, Err::cancelled}; }
    void callMethod(const std::string&, std::span<const Value>) override {}
};
NoHost host;

CallResult run(const char* name, std::vector<Value> args) { return call(host, findCommand(name)->selector, args); }
Value L(std::int32_t v) { return {v}; }
Value D(double v) { return {v}; }
Value T(std::string v) { return {std::move(v)}; }
Value J(std::string v) {                                       // single quotes, to be readable here
    for (char& c : v) if (c == '\'') c = '"';
    return {JsonText{std::move(v)}};
}
std::int32_t integer(const CallResult& r) { auto p = std::get_if<std::int32_t>(&r.result.v); return p ? *p : -1; }
std::string text(const CallResult& r) { auto p = std::get_if<std::string>(&r.result.v); return p ? *p : "?"; }

struct Drawing {
    std::int32_t id;
    Drawing() { render::install(); id = integer(run("DR New offscreen area", {})); }
    ~Drawing() { run("DR DELETE OFFSCREEN AREA", {L(id)}); }
    std::int32_t box(double x, double y, double w = 1, double h = 1) { return integer(run("DR Draw rectangle", {L(id), D(x), D(y), D(x + w), D(y + h), L(0), D(0)})); }
    std::int32_t oval(double x, double y, double w = 1, double h = 1) { return integer(run("DR Draw oval", {L(id), D(x), D(y), D(x + w), D(y + h), L(0)})); }
    std::int32_t line(double x, double y, double x2, double y2) { return integer(run("DR Draw line", {L(id), D(x), D(y), D(x2), D(y2)})); }
    std::int32_t label(const std::string& s, double x = 1, double y = 1) { return integer(run("DR Draw text", {L(id), D(x), D(y), D(x + 3), D(y + 1), T(s), L(0), L(0)})); }
    Err set(std::int32_t scope, const std::string& p) { return run("DR SET OBJECT", {L(id), L(scope), J(p)}).error; }
    Err data(const std::string& p) { return run("DR SET DATA", {L(id), J(p)}).error; }
    std::string json() { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); Bytes b = a->document.serialize(); return {b.begin(), b.end()}; }
    json::Value tree() { json::Value v; json::parse(json(), v); return v; }
    int version() { return tree()["version"].integer(); }
    Object object(std::int32_t n) { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); auto o = a->document.find(n); return o ? *o : Object{}; }
    Segment segment(std::int32_t n) { return std::get<Segment>(object(n).shape); }
    void move(std::int32_t scope, double x, double y) { CHECK(run("DR MOVE", {L(id), L(scope), D(x), D(y), L(1)}).error == Err::ok); }
    bool undo() { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); return a->document.undo(); }
    bool redo() { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); return a->document.redo(); }
    bool modified() { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); return a->document.modified(); }
    Scene scene() { auto a = Registry::shared().get(id); std::lock_guard g(a->mutex); return buildScene(a->document.state(), services().text()); }
    std::string exported(const char* type) {
        auto r = run("DR Export to blob", {L(id), L(-2), T(type), J("{}")});
        if (auto* b = std::get_if<Bytes>(&r.result.v)) return {b->begin(), b->end()};
        return {};
    }
    std::int32_t connect(std::int32_t a, std::int32_t b, const std::string& more = "") {
        std::int32_t n = line(0, 0, 1, 1);
        CHECK(set(n, "{'connector':{'from':{'object':" + std::to_string(a) + "},'to':{'object':" + std::to_string(b) + "}" + more + "}}") == Err::ok);
        return n;
    }
};
bool close(Point a, Point b) { return std::fabs(a.x - b.x) < 1e-6 && std::fabs(a.y - b.y) < 1e-6; }
int count(const std::string& s, const char* part) { int n = 0; for (std::size_t i = 0; (i = s.find(part, i)) != std::string::npos; i += std::strlen(part)) ++n; return n; }

}  // namespace

// ---- DR SET OBJECT and format 2 ----------------------------------------------------------------

TEST(set_object_merges_and_removes) {
    Drawing d;
    std::int32_t a = d.box(1, 1);
    CHECK_EQ(d.version(), 1);
    std::string plain = d.json();
    CHECK(d.set(a, "{'fill':{'opacity':0.5},'line':{'opacity':0.25}}") == Err::ok);
    CHECK_EQ(d.version(), 1);                                 // opacity was already in version 1
    CHECK_NEAR(fillOf(std::as_const(static_cast<const Object&>(d.object(a))))->opacity, 0.5, 0);
    CHECK(d.set(a, "{'shadow':{'blur':4},'fill':{'gradient':{'kind':'linear','angle':270,'stops':[{'at':0,'shade':0.2},{'at':1,'color':'#102030'}]}},'line':{'dash':[4,2],'cap':'round','join':'round'}}") == Err::ok);
    CHECK_EQ(d.version(), 2);
    Object o = d.object(a);
    CHECK_NEAR(o.shadow->blur, 4, 0);
    CHECK_NEAR(fillOf(o)->opacity, 0.5, 0);                   // merged, not replaced
    CHECK(fillOf(o)->gradient->stops[1].color == 0x102030);
    CHECK(lineOf(o)->style->roundCap && lineOf(o)->style->dash.size() == 2);
    CHECK(d.set(a, "{'shadow':null,'fill':{'gradient':null,'opacity':null},'line':{'dash':null,'cap':null,'join':null,'opacity':null}}") == Err::ok);
    CHECK_EQ(d.version(), 1);
    CHECK_EQ(d.json(), plain);
    for (int k = 0; k < 3; ++k) CHECK(d.undo());
    CHECK_EQ(d.json(), plain);
}
TEST(set_object_errors_change_nothing) {
    Drawing d;
    std::int32_t a = d.box(1, 1), t = d.label("x"), l = d.line(0, 0, 1, 1), k = d.connect(a, t);
    std::string before = d.json(), n = std::to_string(a);
    struct { std::int32_t scope; std::string p; Err e; } cases[] = {
        {a, "[]", Err::outOfRange}, {a, "{'name':'x'}", Err::outOfRange}, {a, "{'fill':{'color':'#112233'}}", Err::outOfRange}, {a, "{'fill':{'opacity':2}}", Err::outOfRange},
        {a, "{'shadow':{'blur':-1}}", Err::outOfRange}, {a, "{'shadow':3}", Err::outOfRange}, {a, "{'fill':{'gradient':{'kind':'linear','stops':[{'at':0,'shade':0}]}}}", Err::outOfRange},
        {a, "{'line':{'dash':[0,0]}}", Err::outOfRange}, {t, "{'fill':{'opacity':0.5}}", Err::noAttribute}, {a, "{'picture':{'cornerRadius':3}}", Err::noAttribute},
        {a, "{'connector':{'route':'elbow'}}", Err::wrongType}, {l, "{'connector':{'from':{'object':999}}}", Err::badObject},
        {l, "{'connector':{'from':{'object':" + std::to_string(k) + "}}}", Err::outOfRange}, {l, "{'connector':{'from':{'object':" + std::to_string(l) + "}}}", Err::outOfRange},
        {l, "{'connector':{'from':{'object':" + n + "},'to':{'object':" + n + "}}}", Err::outOfRange}, {l, "{'connector':{'from':{'object':" + n + ",'port':'middle'}}}", Err::outOfRange},
        {999, "{'shadow':{}}", Err::badObject}, {-1, "{'data':{'rules':[{'set':'fill.colour','value':1}]}}", Err::outOfRange}, {a, "{'data':{'rules':[{'set':'level'}]}}", Err::outOfRange},
        {a, "{'data':{'rules':[{'set':'level','value':1,'when':[{'field':'a','op':'~','value':1}]}]}}", Err::outOfRange}, {a, "{'data':{'rules':[{'set':'level','field':'a','scale':{'from':[1,1],'to':[0,1]}}]}}", Err::outOfRange}};
    for (auto& c : cases) if (Err e = d.set(c.scope, c.p); e != c.e) { std::printf("  %s: %d, expected %d\n", c.p.c_str(), int(e), int(c.e)); ++gFailures; }
    CHECK_EQ(d.json(), before);
    CHECK(run("DR SET OBJECT", {L(0), L(1), J("{}")}).error == Err::badArea);
}
TEST(set_object_respects_locks) {
    Drawing d;
    std::int32_t a = d.box(1, 1), b = d.box(3, 1);
    CHECK(run("DR LOCK", {L(d.id), L(a), L(1 << 13), L(1)}).error == Err::ok);
    CHECK(d.set(a, "{'fill':{'opacity':0.5}}") == Err::allLocked);
    CHECK(d.set(a, "{'shadow':{}}") == Err::ok);
    CHECK(d.set(-1, "{'fill':{'opacity':0.5}}") == Err::ok);       // all: the locked one is left out
    CHECK_NEAR(fillOf(static_cast<const Object&>(d.object(b)))->opacity, 0.5, 0);
    CHECK_NEAR(fillOf(static_cast<const Object&>(d.object(a)))->opacity, 1, 0);
    CHECK(d.object(b).shadow == nullptr);
}
TEST(version_2_files) {
    Drawing d;
    std::int32_t a = d.box(1, 1), b = d.oval(4, 3), k = d.connect(a, b, ",'route':'elbow'");
    CHECK(d.set(a, "{'data':{'source':'s','key':'A','rules':[{'set':'text','value':'{x}'},{'set':'level','field':'v','scale':{'from':[0,10],'to':[0,1]},'when':[{'field':'v','op':'in','value':[1,2]},{'field':'w','op':'empty'}]}]}}") == Err::ok);
    std::string s = d.json();
    CHECK_EQ(d.version(), 2);
    auto parse = [](const std::string& t) { return Document::parse(Bytes(t.begin(), t.end())); };
    auto r = parse(s);
    CHECK(r.error == Err::ok);
    CHECK(toJson(r.value).dump() == json::Value([&] { json::Value v; json::parse(s, v); return v; }()).dump());
    auto swap = [&](std::string from, std::string to) { std::string t = s; auto i = t.find(from); CHECK(i != std::string::npos); if (i != std::string::npos) t.replace(i, from.size(), to); return parse(t).error; };
    std::string v = s.find("\"version\": 2") != std::string::npos ? "\"version\": " : "\"version\":";
    CHECK(swap(v + "2", v + "1") == Err::badFileType);        // new properties in an old file
    CHECK(swap(v + "2", v + "3") == Err::newerVersion);
    std::string o = s.find("\"object\": ") != std::string::npos ? "\"object\": " : "\"object\":";
    CHECK(swap(o + std::to_string(a), o + "77") == Err::badFileType);
    CHECK(swap(o + std::to_string(a), o + std::to_string(k)) == Err::badFileType);
    CHECK(swap("\"level\"", "\"levels\"") == Err::badFileType);
}

// ---- connectors --------------------------------------------------------------------------------

TEST(random_routes) {
    std::mt19937_64 g(7);
    auto real = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(g); };
    auto shape = [&](ObjectId id) { Object o; o.id = id; o.type = ObjectType::rectangle; o.shape = Rectangle{}; o.frame = {real(0, 400), real(0, 400), real(5, 150), real(5, 150)}; return o; };
    int routes = 0, bad = 0, most = 0, mostAuto = 0;
    for (int n = 0; n < 60000; ++n) {
        Object a = shape(1), b = shape(2);
        Rect x = a.frame, y = b.frame;
        double gap = std::max({y.x - x.right(), x.x - y.right(), y.y - x.bottom(), x.y - y.bottom()});
        if (gap <= 0.01) continue;
        Connector c;
        c.route = Connector::Route::elbow;
        c.from.object = 1;
        c.to.object = 2;
        bool automatic = n % 4 == 0;
        if (!automatic) { c.from.port = Attachment::Port(1 + g() % 4); c.to.port = Attachment::Port(1 + g() % 4); }
        c.bend = real(0, 1);
        Segment s{{}, {}, {}, {}, std::make_shared<const Connector>(c)};
        route(s, &a, &b);
        const auto& p = s.connector->points;
        ++routes;
        int bends = int(p.size()) - 2;
        (automatic ? mostAuto : most) = std::max(automatic ? mostAuto : most, bends);
        bool ok = p.size() >= 2 && close(p.front(), s.from) && close(p.back(), s.to);
        for (std::size_t i = 1; i < p.size() && ok; ++i) {
            if (std::fabs(p[i].x - p[i - 1].x) > 1e-6 && std::fabs(p[i].y - p[i - 1].y) > 1e-6) ok = false;
            for (const Rect& r : {x, y})
                if (std::max(p[i].x, p[i - 1].x) > r.x + 1e-5 && std::min(p[i].x, p[i - 1].x) < r.right() - 1e-5 && std::max(p[i].y, p[i - 1].y) > r.y + 1e-5 && std::min(p[i].y, p[i - 1].y) < r.bottom() - 1e-5) ok = false;
        }
        bad += !ok;
    }
    std::printf("  %d routes, %d bad, bends: %d, auto %d\n", routes, bad, most, mostAuto);
    CHECK(routes > 20000);
    CHECK_EQ(bad, 0);
    CHECK(most <= 4);
    CHECK(mostAuto <= 2);
}
TEST(connector_ends_on_the_outline) {
    Drawing d;
    std::int32_t a = d.oval(1, 1, 2, 1), b = d.oval(5, 4, 2, 1), k = d.connect(a, b);
    Segment s = d.segment(k);
    auto onOval = [](Point p, Rect f) { double x = (p.x - f.center().x) / (f.width / 2), y = (p.y - f.center().y) / (f.height / 2); return std::fabs(x * x + y * y - 1) < 0.01; };
    CHECK(onOval(s.from, d.object(a).frame));
    CHECK(onOval(s.to, d.object(b).frame));
    std::int32_t e = d.connect(a, b, ",'route':'elbow'"), c = d.connect(a, b, ",'route':'curve'");
    CHECK(onOval(d.segment(e).from, d.object(a).frame));
    CHECK(d.segment(c).connector->points.size() == 4);
    CHECK(d.set(k, "{'connector':{'from':{'object':" + std::to_string(a) + ",'port':'right','gap':6},'to':{'object':" + std::to_string(b) + ",'port':{'x':0,'y':0.5}}}}") == Err::ok);
    s = d.segment(k);
    Rect f = d.object(b).frame;
    CHECK(close(s.to, {f.x, f.center().y}));
}
TEST(connectors_follow) {
    Drawing d;
    std::int32_t a = d.box(1, 1), b = d.box(5, 1), k = d.connect(a, b, ",'route':'elbow'");
    std::string start = d.json();
    Segment s = d.segment(k);
    d.move(b, 0, 2);
    Segment t = d.segment(k);
    CHECK(close(s.from, t.from) && !close(s.to, t.to));
    CHECK(d.undo());
    CHECK_EQ(d.json(), start);                                // one step, with the route
    CHECK(d.redo());
    CHECK(close(d.segment(k).to, t.to));
    d.undo();
    // Everything moves: the route goes along.
    d.move(-1, 1, 1);
    Segment u = d.segment(k);
    CHECK_EQ(u.connector->from.object, a);
    CHECK_EQ(u.connector->to.object, b);
    for (std::size_t i = 0; i < s.connector->points.size(); ++i) CHECK(close(u.connector->points[i], {s.connector->points[i].x + 72, s.connector->points[i].y + 72}) || i >= u.connector->points.size());
    d.undo();
    CHECK_EQ(d.json(), start);
    // Only the line moves: it comes loose.
    d.move(k, 0, 3);
    CHECK_EQ(d.segment(k).connector->from.object, 0);
    CHECK_EQ(d.segment(k).connector->to.object, 0);
    d.undo();
    // A deleted object leaves the end free, and undo attaches it again.
    Point end = d.segment(k).to;
    CHECK(run("DR DELETE", {L(d.id), L(b)}).error == Err::ok);
    CHECK_EQ(d.segment(k).connector->to.object, 0);
    CHECK_EQ(d.segment(k).connector->from.object, a);
    CHECK(close(d.segment(k).to, end));
    CHECK(d.undo());
    CHECK_EQ(d.json(), start);
}
TEST(connectors_in_copies) {
    Drawing d, e;
    std::int32_t a = d.box(1, 1), b = d.box(5, 1), k = d.connect(a, b);
    (void)k;
    CHECK(run("DR AREA TO AREA", {L(d.id), L(e.id), L(2)}).error == Err::ok);
    CHECK(run("DR AREA TO AREA", {L(d.id), L(e.id), L(2)}).error == Err::ok);
    auto t = e.tree();
    const auto& o = t["objects"].items();
    CHECK_EQ(o.size(), std::size_t(6));
    if (o.size() == 6) {
        CHECK_EQ(o[5]["connector"]["from"]["object"].integer(), o[3]["id"].integer());
        CHECK_EQ(o[5]["connector"]["to"]["object"].integer(), o[4]["id"].integer());
        e.move(o[4]["id"].integer(), 0, 1);
        CHECK(!close(e.segment(o[5]["id"].integer()).to, e.segment(o[2]["id"].integer()).to));
    }
}
TEST(connector_to_hidden_object) {
    Drawing d;
    std::int32_t a = d.box(1, 1), b = d.box(5, 1);
    d.connect(a, b);
    std::size_t all = d.scene().items.size();
    CHECK(d.set(b, "{'data':{'source':'s','key':1,'rules':[{'set':'hidden','field':'off'}]}}") == Err::ok);
    CHECK(d.data("{'s':[{'ID':1,'off':true}]}") == Err::ok);
    CHECK_EQ(d.scene().items.size(), all - 2);
    CHECK(d.data("{'s':[{'ID':1,'off':false}]}") == Err::ok);
    CHECK_EQ(d.scene().items.size(), all);
}

// ---- live data ----------------------------------------------------------------------------------

TEST(rules) {
    Drawing d;
    std::int32_t a = d.box(1, 1);
    auto color = [&](const std::string& rules, const std::string& row) {
        CHECK(d.set(a, "{'data':{'source':'s','key':1,'rules':[" + rules + "]}}") == Err::ok);
        CHECK(d.data("{'s':[{'ID':1," + row + "}]}") == Err::ok);
        for (const auto& i : d.scene().items) if (i.fill) return i.fill->color;
        return std::int32_t(-1);
    };
    CHECK(run("DR SET FILL ATTRIBUTES", {L(d.id), L(a), L(3), L(0x111111)}).error == Err::ok);
    const std::string red = "'set':'fill.color','value':'#FF0000'", blue = "{'set':'fill.color','value':'#0000FF'}";
    auto when = [&](const char* op, const std::string& v) { return "{" + red + ",'when':[{'field':'x','op':'" + op + "'" + (v.empty() ? "" : ",'value':" + v) + "}]}," + blue; };
    struct { const char* op; std::string value, row; bool match; } c[] = {
        {"=", "5", "'x':5", true}, {"=", "5", "'x':6", false}, {"=", "'5'", "'x':5", false}, {"#", "5", "'x':6", true}, {"#", "'a'", "'x':6", false},
        {"<", "5", "'x':4", true}, {"<", "5", "'x':5", false}, {"<=", "5", "'x':5", true}, {">", "'2026-01-01'", "'x':'2026-12-23'", true}, {">=", "5", "'x':4.9", false},
        {"=", "'a'", "'x':'A'", false}, {"in", "[1,'b']", "'x':'b'", true}, {"in", "[1,'b']", "'x':2", false}, {"empty", "", "'x':''", true}, {"empty", "", "'x':null", true}, {"empty", "", "'x':0", false},
        {"=", "true", "'x':true", true}, {"=", "5", "'y':5", false}};
    for (auto& k : c) if (std::int32_t v = color(when(k.op, k.value), k.row); v != (k.match ? 0xFF0000 : 0x0000FF)) { std::printf("  %s %s with %s: %06X\n", k.op, k.value.c_str(), k.row.c_str(), unsigned(v)); ++gFailures; }
    CHECK_EQ(color("{'set':'fill.color','field':'c'},{'set':'fill.color','value':'#00FF00'}", "'c':'green'"), 0x00FF00);     // a value that does not fit
    CHECK_EQ(color("{'set':'fill.color','field':'v','scale':{'from':[0,100],'to':['#000000','#C86432']}}", "'v':50"), 0x643219);
    CHECK_EQ(color("{'set':'fill.color','field':'v','scale':{'from':[0,100],'to':['#000000','#C86432']}}", "'v':500"), 0xC86432);
    CHECK_EQ(d.object(a).data->rules.size(), std::size_t(1));
    CHECK_EQ(fillOf(static_cast<const Object&>(d.object(a)))->color, 0x111111);     // the object itself is unchanged
    CHECK(run("DR SET AREA OPTIONS", {L(d.id), J("{'showData':false}")}).error == Err::ok);
    CHECK_EQ(d.scene().items[0].fill->color, 0x111111);
}
TEST(live_text_and_groups) {
    Drawing d;
    std::int32_t t = d.label("fixed"), b = d.box(1, 1);
    CHECK(d.set(t, "{'data':{'rules':[{'set':'text','value':'{name}: {area;##0.0} {{m²} {none}'}]}}") == Err::ok);
    CHECK(d.data("{'rooms':{'key':'code','rows':[{'code':'R1','name':'Réception','area':12.34}]}}") == Err::ok);
    CHECK_EQ(text(run("DR Get text", {L(d.id), L(t)})), std::string("fixed"));
    (void)b;
    CHECK(run("DR GROUP", {L(d.id), L(-1)}).error == Err::ok);
    std::int32_t g = d.tree()["objects"].items()[0]["id"].integer();
    CHECK(d.set(g, "{'data':{'source':'rooms','key':'R1'}}") == Err::ok);
    std::string shown = text(run("DR Get text", {L(d.id), L(t)}));
    CHECK(shown.rfind("Réception: ", 0) == 0 && shown.find("12.3 {m²} ") != std::string::npos);
    CHECK(d.json().find("ception") == std::string::npos);      // rows are never saved
    CHECK(d.json().find("fixed") != std::string::npos);
}
TEST(set_data) {
    Drawing d;
    std::int32_t a = d.box(1, 1);
    CHECK(d.set(a, "{'data':{'source':'s','key':'1','rules':[{'set':'hidden','value':true}]}}") == Err::ok);
    bool before = d.modified();
    CHECK(d.data("{'s':[{'ID':1}]}") == Err::ok);
    CHECK_EQ(d.scene().items.size(), std::size_t(1));          // the number 1 is not the text 1
    CHECK(d.data("{'s':[{'ID':'1'}]}") == Err::ok);
    CHECK_EQ(d.scene().items.size(), std::size_t(0));
    for (const char* bad : {"{'s':3}", "{'s':[3]}", "{'s':[{'id':1}]}", "{'s':{'key':'ID'}}", "{'s':{'rows':[],'k':1}}", "[]"}) CHECK(d.data(bad) == Err::outOfRange);
    CHECK_EQ(d.scene().items.size(), std::size_t(0));          // the rows are kept
    CHECK_EQ(d.modified(), before);
    CHECK(run("DR SET DOCUMENT", {L(d.id), J(d.json()), L(0)}).error == Err::ok);
    CHECK_EQ(d.scene().items.size(), std::size_t(0));          // also when a drawing is opened
    CHECK(d.data("{'s':null}") == Err::ok);
    CHECK_EQ(d.scene().items.size(), std::size_t(1));
    std::string rows = "{'s':[";
    for (int k = 0; k <= 100000; ++k) rows += (k ? ",{'ID':" : "{'ID':") + std::to_string(k) + "}";
    CHECK(d.data(rows + "]}") == Err::tooManyObjects);
}
TEST(effects_in_every_format) {
    Drawing d;
    std::int32_t a = d.box(1, 1, 2, 1), t = d.label("Shadow", 1, 3), l = d.line(1, 5, 4, 5);
    run("DR SET FILL ATTRIBUTES", {L(d.id), L(a), L(3), L(0x3366CC)});
    CHECK(d.set(a, "{'shadow':{},'fill':{'gradient':{'kind':'radial','stops':[{'at':0,'shade':0.3},{'at':1,'shade':-0.2}]}},'data':{'source':'s','key':1,'rules':[{'set':'level','field':'v'}]}}") == Err::ok);
    CHECK(d.set(t, "{'shadow':{'color':'#FF0000'}}") == Err::ok);
    CHECK(d.set(l, "{'line':{'dash':[6,3,1],'cap':'round'}}") == Err::ok);
    std::string plain = d.exported("svg");
    CHECK_EQ(count(plain, "<radialGradient"), 1);
    CHECK_EQ(count(plain, "<feGaussianBlur"), 2);
    CHECK_EQ(count(plain, "stroke-dasharray=\"6 3 1\""), 1);
    CHECK_EQ(count(plain, "<image"), 0);
    CHECK(d.data("{'s':[{'ID':1,'v':0.4}]}") == Err::ok);
    std::string live = d.exported("svg");
    CHECK_EQ(count(live, "clip-path="), count(plain, "clip-path=") + 2);     // the level, and the shadow left out under the pale part
    for (const char* f : {"png", "pdf", "jpeg"}) CHECK(d.exported(f).size() > 1000);
}
TEST(typing_into_a_connected_text) {
    Drawing d;
    std::int32_t t = d.label("a"), b = d.box(5, 5), k = d.connect(t, b);
    auto a = Registry::shared().get(d.id);
    std::lock_guard g(a->mutex);
    Document& doc = a->document;
    std::string before = toJson(doc.state()).dump();
    for (int n = 0; n < 300; ++n) CHECK(doc.transactMerging("Typing", [&](Document& x) {
        Object o = *x.find(t);
        std::get<Text>(o.shape).content += n % 9 ? u"m" : u" ";
        detail::layout(o, false);
        x.replace(t, std::move(o));
        return Err::ok;
    }) == Err::ok);
    CHECK(std::get<Segment>(doc.find(k)->shape).connector->from.object == t);
    CHECK(doc.undo());
    CHECK_EQ(toJson(doc.state()).dump(), before);
}
// Every style with every palette leaves a text readable on a box, WCAG AA.
TEST(styles_are_readable) {
    for (const char* name : styleNames()) for (const Palette& p : palettes()) for (int color = 1; color <= 8; ++color) {
        Drawing d;
        std::int32_t box = d.box(1, 1, 3, 1), label = d.label("Readable");
        CHECK(d.set(-1, std::string("{'style':{'name':'") + name + "','palette':'" + p.name + "','color':" + std::to_string(color) + "}}") == Err::ok);
        Object o = d.object(box), t = d.object(label);
        double c = worstContrast(*fillOf(std::as_const(o)), std::get<Text>(t.shape).style.color);
        if (c < 4.5) std::printf("%s %s %d: %.2f\n", name, p.name, color, c);
        CHECK(c >= 4.5);
    }
}
TEST(style_property) {
    Drawing d;
    std::int32_t box = d.box(1, 1), line = d.line(1, 3, 4, 3);
    CHECK(d.set(-1, "{'style':'card'}") == Err::ok);
    CHECK(d.object(box).shadow != nullptr);
    CHECK(d.json().find("style\":\"") == std::string::npos);    // never stored
    CHECK(d.undo() && d.object(box).shadow == nullptr);
    CHECK(d.set(box, "{'style':{'name':'card'},'shadow':{'blur':99}}") == Err::ok && d.object(box).shadow->blur == 99);  // refined
    CHECK(d.set(box, "{'style':'classic'}") == Err::ok && d.object(box).shadow == nullptr);
    CHECK(d.version() == 1);
    for (const char* bad : {"{'style':'nice'}", "{'style':{'name':'card','palette':'x'}}", "{'style':{'name':'card','color':9}}", "{'style':{'name':'card','size':1}}", "{'style':5}", "{'style':null}"}) CHECK(d.set(box, bad) == Err::outOfRange);
    CHECK(d.set(line, "{'style':'outline'}") == Err::ok);
}

TEST(extension_speed) {
    auto time = [](const std::function<void()>& f) { auto t = std::chrono::steady_clock::now(); f(); return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); };
    Drawing d;
    std::vector<std::int32_t> ids;
    for (int k = 0; k < 5000; ++k) ids.push_back(d.box(k % 100 * 0.07, k / 100 * 0.15, 0.05, 0.1));
    for (int k = 1; k <= 50; ++k) d.connect(ids[0], ids[std::size_t(k * 90)], ",'route':'elbow'");
    double drag = time([&] { for (int k = 0; k < 10; ++k) d.move(ids[0], 0.01, 0); }) / 10;
    std::string rows = "{'s':[";
    for (int k = 0; k < 10000; ++k) rows += (k ? ",{'ID':" : "{'ID':") + std::to_string(k) + ",'name':'Room " + std::to_string(k) + "','free':" + std::to_string(k % 7) + ",'area':12.5}";
    double set = time([&] { CHECK(d.data(rows + "]}") == Err::ok); });
    std::printf("  50 connectors, 5,000 objects: %.1f ms a move; 10,000 rows: %.1f ms\n", drag, set);
#ifdef NDEBUG
    CHECK(drag < 100);
    CHECK(set < 300);
#endif
}

// 1,000 objects with a text on a page of 1,200 x 800 points at 2 pixels a point. Goal: 33 ms.
TEST(drawing_speed) {
    for (const char* name : {"classic", "flat", "card", "glass"}) for (int kind : {0, 1}) {
        Drawing d;
        run("DR SET UPDATE MODE", {L(d.id), L(0)});
        for (int i = 0; i < 1000; ++i) {
            double x = (i % 40) * 0.4, y = (i / 40) * 0.42;
            kind ? d.oval(x, y, 0.35, 0.3) : d.box(x, y, 0.35, 0.3);
        }
        CHECK(d.set(-1, std::string("{'style':'") + name + "','data':{'source':'s','key':1,'rules':[{'set':'line.width','when':[{'field':'v','op':'>','value':5}],'value':3},{'set':'fill.opacity','when':[{'field':'v','op':'<','value':0}],'value':0.5},{'set':'fill.color','field':'c'}]}}") == Err::ok);
        CHECK(d.data("{'s':[{'ID':1,'v':1,'c':'#0B5CAD'}]}") == Err::ok);
        auto a = Registry::shared().get(d.id);
        std::vector<std::uint8_t> px(2400 * 1600 * 4);
        double best = 1e9;
        for (int k = 0; k < 5; ++k) {
            auto t = std::chrono::steady_clock::now();
            std::lock_guard g(a->mutex);
            Scene s = buildScene(a->document.state(), render::textEngine());
            s.area = {0, 0, 1200, 800};
            CHECK(render::raster(s, 2, render::CanvasAppearance::paper, px.data(), 2400, 1600, 2400 * 4) == Err::ok);
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
        }
        std::printf("  %-8s %-10s %.0f ms\n", name, kind ? "ovals" : "rectangles", best);
    }
}
