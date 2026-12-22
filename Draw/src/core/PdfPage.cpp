// Place PDF Page: a page of a PDF file becomes a locked picture at the back.
#include "Internal.h"
#include "Json.h"
#include "PdfPage.h"
#include <cmath>

namespace dr {

using namespace detail;

Result<ObjectId> placePdf(const std::shared_ptr<Area>& area, const Bytes& file, const PdfPlacement& p) {
    // Drawn without the area's lock: a large page takes a second.
    auto r = services().pdfPage(file, p.password, p.page, p.dpi.value_or(200), p.dpi ? 0 : 64e6);
    if (!r) return {0, r.error};
    ObjectId id = 0;
    std::lock_guard g(area->mutex);
    Document& doc = area->document;
    Point at = p.at.value_or(doc.state().settings.origin);
    Err e = doc.transact("Place PDF Page", [&](Document& d) {
        if (p.resize) {
            Settings s = d.state().settings;
            s.width = at.x + r.value.width;
            s.height = at.y + r.value.height;
            if (!(s.width >= 1 && s.height >= 1 && s.width <= kMaxDocument && s.height <= kMaxDocument)) return Err::badDocumentSize;
            d.setSettings(s);
        }
        Ids selected = d.selection();
        id = addPicture(d, std::move(r.value.picture), at);
        Object o = object(d, id);
        o.frame = {at.x, at.y, r.value.width, r.value.height};
        if (p.lock) o.locks = lockMask();
        if (Err k = d.remove(id); k != Err::ok) return k;
        d.insert(std::make_shared<const Object>(std::move(o)), 0);
        d.select(selected);
        return Err::ok;
    });
    if (e != Err::ok) return {0, e};
    return {id};
}

Err openPdf(Host& host, const std::shared_ptr<Area>& area) {
    { std::lock_guard g(area->mutex); if (!menuState(*area, 1015).enabled) return Err::disabled; }
    if (!host.mayUseInterface()) return Err::disabled;
    std::string type = "pdf";
    auto path = host.chooseFile(false, type);
    if (!path) return path.error;
    auto b = host.readFile(path.value);
    if (!b) return b.error;
    auto p = std::make_shared<PendingPdf>();
    p->file = std::move(b.value);
    auto pages = services().pdfPages(p->file, "");
    if (!pages && pages.error != Err::permission) return pages.error;
    p->pages = std::move(pages.value);
    std::lock_guard g(area->mutex);
    area->pdf = std::move(p);
    area->panel = 1015;
    ++area->redraws;
    return Err::ok;
}

namespace {

void getPages(Ctx& c) {
    Bytes b = take(c.host.readFile(c.s(0)));
    json::Value pages = json::Value::array(), v = json::Value::object();
    for (Point s : take(services().pdfPages(b, c.given(1) ? c.s(1) : ""))) {
        json::Value k = json::Value::object();
        k.append("width", json::Value(s.x));
        k.append("height", json::Value(s.y));
        pages.push(std::move(k));
    }
    v.append("pages", std::move(pages));
    c.result({JsonText{v.dump()}});
}
void placePage(Ctx& c) {
    c.result({0});
    c.open();
    PdfPlacement p;
    p.page = c.i(2);
    require(p.page >= 1, Err::outOfRange);
    std::string text = c.json(3);
    json::Value v;
    if (!text.empty()) require(json::parse(text, v) && (v.isObject() || v.isNull()), Err::outOfRange);
    std::optional<double> x, y;
    for (const auto& [k, o] : v.members()) {
        if (o.isNull()) continue;
        if (k == "dpi") { require(o.isNumber() && o.number() >= 72 && o.number() <= 600, Err::outOfRange); p.dpi = o.number(); }
        else if (k == "x" || k == "y") { require(o.isNumber(), Err::outOfRange); (k == "x" ? x : y) = k == "x" ? c.x(o.number()) : c.y(o.number()); }
        else if (k == "lock") { require(o.isBool(), Err::outOfRange); p.lock = o.boolean(); }
        else if (k == "resize") { require(o.isBool(), Err::outOfRange); p.resize = o.boolean(); }
        else if (k == "password") { require(o.isString(), Err::outOfRange); p.password = o.string(); }
        else fail(Err::outOfRange, "Unknown option: " + k);
    }
    if (x || y) p.at = Point{x.value_or(c.set().origin.x), y.value_or(c.set().origin.y)};
    auto area = c.area;
    std::string path = c.s(1);
    c.unlock();
    c.result({take(placePdf(area, take(c.host.readFile(path)), p))});
}

}  // namespace

std::span<const Entry> detail::pdfHandlers() {
    static const Entry e[] = {{"DR Get PDF pages", getPages}, {"DR Place PDF page", placePage}};
    return e;
}

}  // namespace dr
