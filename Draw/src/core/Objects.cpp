// Operations on objects that commands and menus share.
#include "Internal.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace dr::detail {

Object object(Document& d, ObjectId id) {
    ObjectPtr o = d.find(id);
    require(o != nullptr, Err::badObject);
    return *o;
}
void put(Document& d, Object o) { ObjectId id = o.id; check(d.replace(id, std::move(o))); }

static void collect(const Object& o, Ids& out) {
    if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) collect(*c, out);
    else out.push_back(o.id);
}
Ids leaves(const Document& d, const Ids& ids) {
    Ids out;
    for (ObjectId id : ids) if (auto o = d.find(id)) collect(*o, out);
    return out;
}
bool locked(const Document& d, ObjectId id, int attribute) { return attribute >= 0 && (d.locks(id) >> attribute & 1); }

void layout(Object& o, bool values) {
    auto* t = std::get_if<Text>(&o.shape);
    if (!t || t->fixedFrame) return;
    Text shownText = display(*t, values).text;
    double h = services().text().height(shownText, o.frame.width);
    if (std::fabs(h - o.frame.height) < 1e-9) return;
    Rect f = o.frame;
    if (t->expandUp) f.y = f.bottom() - h;
    f.height = h;
    setFrame(o, f);
}
Rect inkBounds(const Object& o) {
    if (auto* g = std::get_if<Group>(&o.shape)) {
        Rect r;
        bool first = true;
        for (const auto& c : g->children) if (!c->hidden) { Rect b = inkBounds(*c); r = first ? b : unite(r, b); first = false; }
        return first ? o.frame : r;
    }
    Rect b = boundary(o);
    double grow = 0;
    if (const Line* l = lineOf(o)) if (l->pattern != 1) grow = std::max(l->width, 0.25) / 2;
    if (auto* s = std::get_if<Segment>(&o.shape)) if (s->endmarks.at != EndmarkAt::none) grow = std::max(grow, std::max(6.0, s->line.width * 4) / 2 + s->line.width / 2);
    Rect r{b.x - grow, b.y - grow, b.width + 2 * grow, b.height + 2 * grow};
    if (!o.shadow || o.shadow->opacity <= 0) return r;
    double soft = o.shadow->blur * 1.5;
    return unite(r, {r.x + o.shadow->dx - soft, r.y + o.shadow->dy - soft, r.width + 2 * soft, r.height + 2 * soft});
}
Rect unionBounds(const Document& d, const Ids& ids) {
    Rect r;
    bool first = true;
    for (ObjectId id : ids) if (auto o = d.find(id)) { Rect b = boundary(*o); r = first ? b : unite(r, b); first = false; }
    return r;
}

using NewIds = std::unordered_map<ObjectId, ObjectId>;
static ObjectPtr renumbered(const ObjectPtr& o, Document& d, NewIds& ids) {
    auto n = std::make_shared<Object>(*o);
    if (auto* g = std::get_if<Group>(&n->shape)) for (auto& c : g->children) c = renumbered(c, d, ids);
    ids[o->id] = n->id = d.newId();
    return n;
}
// Attachments of copied connectors: to the copy of their object, or none when it was not copied.
static ObjectPtr reattached(const ObjectPtr& o, const std::function<ObjectId(ObjectId)>& to) {
    if (auto* g = std::get_if<Group>(&o->shape)) {
        std::shared_ptr<Object> n;
        for (std::size_t i = 0; i < g->children.size(); ++i)
            if (auto c = reattached(g->children[i], to); c != g->children[i]) {
                if (!n) n = std::make_shared<Object>(*o);
                std::get<Group>(n->shape).children[i] = std::move(c);
            }
        return n ? n : o;
    }
    auto* s = std::get_if<Segment>(&o->shape);
    if (!s || !s->connector) return o;
    auto k = std::make_shared<Connector>(*s->connector);
    for (Attachment* a : {&k->from, &k->to}) if (a->object && !(a->object = to(a->object))) *a = {};
    auto n = std::make_shared<Object>(*o);
    std::get<Segment>(n->shape).connector = std::move(k);
    return n;
}
static void trust(Object& o) {
    if (auto* t = std::get_if<Text>(&o.shape)) for (auto& r : t->references) r.trusted = true;
    if (auto* p = std::get_if<Picture>(&o.shape)) if (p->reference) p->reference->trusted = true;
    if (auto* g = std::get_if<Group>(&o.shape)) for (auto& c : g->children) { auto n = std::make_shared<Object>(*c); trust(*n); c = std::move(n); }
}
void setTrusted(Snapshot& s) { for (auto& o : s.objects) { auto n = std::make_shared<Object>(*o); trust(*n); o = std::move(n); } }
Ids append(Document& d, const Snapshot& from, double dx, double dy, bool trusted) {
    std::size_t total = 0;
    for (const auto& o : from.objects) total += std::size_t(countObjects(*o));
    for (const auto& o : d.state().objects) total += std::size_t(countObjects(*o));
    require(total <= kMaxObjects, Err::tooManyObjects);
    for (const auto& [key, r] : from.resources) d.addResource(r);
    Ids ids;
    NewIds renamed;
    std::vector<ObjectPtr> copies;
    for (const auto& o : from.objects) copies.push_back(renumbered(o, d, renamed));
    for (const auto& o : copies) {
        auto n = std::make_shared<Object>(*reattached(o, [&](ObjectId id) { auto it = renamed.find(id); return it == renamed.end() ? 0 : it->second; }));
        if (dx != 0 || dy != 0) translate(*n, dx, dy);
        if (trusted) trust(*n);
        ids.push_back(n->id);
        d.insert(std::move(n), d.state().objects.size());
    }
    return ids;
}
Snapshot subset(const Document& d, const Ids& ids) {
    Snapshot s = d.state();
    s.objects.clear();
    for (ObjectId id : ids) if (auto o = d.find(id)) s.objects.push_back(o);
    std::unordered_set<ObjectId> inside;
    std::function<void(const Object&)> visit = [&](const Object& o) { inside.insert(o.id); if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) visit(*c); };
    for (const auto& o : s.objects) visit(*o);
    for (auto& o : s.objects) o = reattached(o, [&](ObjectId id) { return inside.count(id) ? id : 0; });
    return s;
}
ObjectId addPicture(Document& d, Resource r, Point at) {
    Object o;
    o.type = ObjectType::picture;
    o.name = d.state().settings.defaults.name;
    o.refnum = d.state().settings.defaults.refnum;
    o.frame = {at.x, at.y, std::max(1.0, r.width), std::max(1.0, r.height)};
    Picture p;
    p.resource = d.addResource(std::move(r));
    o.shape = std::move(p);
    return d.add(std::move(o));
}
Snapshot freshSnapshot() {
    Snapshot s;
    s.settings.page = {612, 792, 36, 36, 36, 36, false};
    s.settings.defaults.textStyle.font = applicationFont();
    return s;
}
void applyDefaults(const Defaults& d, Object& o) {
    o.name = d.name;
    o.refnum = d.refnum;
    if (Fill* f = fillOf(o)) *f = d.fill;
    if (Line* l = lineOf(o)) *l = d.line;
    if (auto* s = std::get_if<Segment>(&o.shape)) s->endmarks = d.endmarks;
    if (auto* t = std::get_if<Text>(&o.shape)) { t->style = d.textStyle; t->justify = d.justify; t->fixedFrame = d.fixedFrame; t->expandUp = d.expandUp; }
}

// ---- arrangement -------------------------------------------------------------------------------

ObjectId group(Document& d, const Ids& ids) {
    require(ids.size() >= 2, Err::fewObjects);
    std::unordered_set<ObjectId> set(ids.begin(), ids.end());
    Group g;
    bool background = true;
    std::size_t top = 0, i = 0;
    int depth = 0;
    for (const auto& o : d.state().objects) {
        if (set.count(o->id)) {
            auto c = std::make_shared<Object>(*o);
            background &= o->background;
            c->background = false;
            depth = std::max(depth, groupDepth(*o));
            g.children.push_back(std::move(c));
            top = i;
        }
        ++i;
    }
    require(g.children.size() >= 2, Err::fewObjects);
    require(depth < 64, Err::tooManyObjects);
    std::size_t index = top + 1 - g.children.size();
    for (const auto& c : g.children) check(d.remove(c->id));
    Object o;
    o.type = ObjectType::group;
    o.id = d.newId();
    o.background = background;
    o.shape = std::move(g);
    refreshGroup(o);
    ObjectId id = o.id;
    d.insert(std::make_shared<const Object>(std::move(o)), index);
    if (!background) d.select({id});
    return id;
}
bool ungroup(Document& d, const Ids& ids, int level) {
    Ids selected, now = ids;
    bool any = false, groups = false;
    for (int n = 0; level < 0 || n < level; ++n) {
        Ids next;
        for (ObjectId id : now) {
            ObjectPtr o = d.find(id);
            if (!o || o->type != ObjectType::group) { selected.push_back(id); continue; }
            groups = true;
            if (locked(d, id, 1)) { selected.push_back(id); continue; }
            any = true;
            auto children = std::get<Group>(o->shape).children;
            if (d.topLevel(id) == id) {
                std::size_t at = d.indexOf(id);
                check(d.remove(id));
                for (const auto& c : children) {
                    auto k = std::make_shared<Object>(*c);
                    k->background = o->background;
                    k->hidden = k->hidden || o->hidden;
                    d.insert(std::move(k), at++);
                    next.push_back(c->id);
                }
            } else {                                      // inside another group: splice into the parent
                Object top = object(d, d.topLevel(id));
                std::function<bool(Object&)> splice = [&](Object& p) {
                    auto* g = std::get_if<Group>(&p.shape);
                    if (!g) return false;
                    for (std::size_t i = 0; i < g->children.size(); ++i) {
                        if (g->children[i]->id == id) {
                            g->children.erase(g->children.begin() + std::ptrdiff_t(i));
                            g->children.insert(g->children.begin() + std::ptrdiff_t(i), children.begin(), children.end());
                            return true;
                        }
                        auto n = std::make_shared<Object>(*g->children[i]);
                        if (splice(*n)) { g->children[i] = std::move(n); return true; }
                    }
                    return false;
                };
                splice(top);
                put(d, std::move(top));
                for (const auto& c : children) next.push_back(c->id);
            }
        }
        now = std::move(next);
        if (now.empty()) break;
    }
    selected.insert(selected.end(), now.begin(), now.end());
    if (any) {
        Ids visible;
        for (ObjectId id : selected) if (auto o = d.find(id); o && !o->background) visible.push_back(id);
        d.select(visible);
    }
    return any || !groups;
}
void align(Document& d, const Ids& ids, int h, int v) {
    Rect u = unionBounds(d, ids);
    for (ObjectId id : ids) {
        if (locked(d, id, 7)) continue;
        Object o = object(d, id);
        Rect b = boundary(o);
        double dx = h == 1 ? u.x - b.x : h == 2 ? u.center().x - b.center().x : h == 3 ? u.right() - b.right() : 0;
        double dy = v == 1 ? u.y - b.y : v == 2 ? u.center().y - b.center().y : v == 3 ? u.bottom() - b.bottom() : 0;
        if (std::fabs(dx) < 1e-9 && std::fabs(dy) < 1e-9) continue;
        translate(o, dx, dy);
        put(d, std::move(o));
    }
}
void restack(Document& d, const Ids& ids, int how) {
    std::unordered_set<ObjectId> set(ids.begin(), ids.end());
    Ids order;
    for (const auto& o : d.state().objects) order.push_back(o->id);
    auto in = [&](ObjectId id) { return set.count(id) != 0; };
    if (how == 1) std::stable_partition(order.begin(), order.end(), [&](ObjectId id) { return !in(id); });
    else if (how == 2) std::stable_partition(order.begin(), order.end(), in);
    else if (how == 3) { for (std::size_t i = order.size(); i-- > 1;) if (in(order[i - 1]) && !in(order[i])) std::swap(order[i - 1], order[i]); }
    else for (std::size_t i = 1; i < order.size(); ++i) if (in(order[i]) && !in(order[i - 1])) std::swap(order[i - 1], order[i]);
    check(d.reorder(std::move(order)));
}
void removeObjects(Document& d, const Ids& ids) {
    bool any = false;
    for (ObjectId id : ids) if (!locked(d, id, 0)) { check(d.remove(id)); any = true; }
    require(any, Err::allLocked);
}

// Styles of whole text objects, or of the highlighted characters when edit is given.
void changeText(Document& d, const Ids& ids, const Area::Edit* edit, std::optional<TextStyle>* typing, int lock, const std::function<void(TextStyle&)>& fn) {
    bool has = false, any = false;
    for (ObjectId id : edit ? Ids{edit->object} : leaves(d, ids)) {
        Object o = object(d, id);
        auto* t = std::get_if<Text>(&o.shape);
        if (!t) continue;
        has = true;
        if (locked(d, id, lock)) continue;
        any = true;
        if (edit && edit->first == edit->last) {
            TextStyle s = typing && *typing ? **typing : styleAt(*t, edit->first > 0 ? edit->first - 1 : 0);
            fn(s);
            if (typing) *typing = s;
            continue;
        }
        if (edit) changeStyle(*t, edit->first, edit->last, fn);
        else changeStyle(*t, 0, std::int32_t(t->content.size()), fn);
        layout(o, d.state().settings.showValues);
        put(d, std::move(o));
    }
    require(has, Err::noAttribute);
    require(any, Err::allLocked);
}

// ---- text editing ------------------------------------------------------------------------------

Displayed shown(const Document& d, const Text& t) { return display(t, d.state().settings.showValues); }
std::u16string visibleText(const Document& d, const Object& o) {
    auto* t = std::get_if<Text>(&o.shape);
    if (!t) return {};
    if (d.state().data() && o.data) if (ObjectId top = d.topLevel(o.id))
        if (auto l = lookIn(d.state().data(), *d.find(top), o.id)) return shown(d, std::get<Text>(l->object.shape)).text.content;
    return shown(d, *t).text.content;
}
bool visible(const Document& d, const Object& o) { return !o.hidden && !shownHidden(d.state().data(), o); }
void clusterRange(const Displayed& s, const Text& t, std::int32_t& first, std::int32_t& last) {
    TextEngine& e = services().text();
    std::int32_t n = std::int32_t(t.content.size());
    first = std::clamp(first, 0, n);
    last = std::clamp(last, first, n);
    bool caretOnly = first == last;
    first = s.toContent(e.clusterStart(s.text, s.fromContent(first)), false);
    last = caretOnly ? first : s.toContent(e.clusterEnd(s.text, s.fromContent(last)), true);
}
std::optional<Area::Edit> currentEdit(Area& a) {
    if (!a.edit) return {};
    ObjectPtr o = a.document.find(a.edit->object);
    const Text* t = o ? std::get_if<Text>(&o->shape) : nullptr;
    if (!t) { a.edit.reset(); a.typing.reset(); return {}; }
    std::int32_t n = std::int32_t(t->content.size());
    a.edit->first = std::clamp(a.edit->first, 0, n);
    a.edit->last = std::clamp(a.edit->last, a.edit->first, n);
    return a.edit;
}

}  // namespace dr::detail
