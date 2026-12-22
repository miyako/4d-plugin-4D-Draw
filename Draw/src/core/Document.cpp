#include "Document.h"
#include "Geometry.h"
#include "Route.h"
#include "Text.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace dr {

double Ruler::pointsPerBase() const { return baseUnit == 6 ? 72 / 2.54 : baseUnit == 11 ? 1 : 72; }

ObjectPtr Document::findIn(const ObjectPtr& o, ObjectId id) const {
    if (o->id == id) return o;
    if (auto* g = std::get_if<Group>(&o->shape))
        for (const auto& c : g->children) if (auto r = findIn(c, id)) return r;
    return nullptr;
}
static void addHints(std::unordered_map<ObjectId, std::size_t>& m, const Object& o, std::size_t i) {
    m[o.id] = i;
    if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) addHints(m, *c, i);
}
std::size_t Document::indexOf(ObjectId id) const {
    const auto& v = state_.objects;
    auto it = hint_.find(id);
    if (it != hint_.end() && it->second < v.size() && findIn(v[it->second], id)) return it->second;
    if (id <= 0 || id >= state_.nextId) return v.size();
    hint_.clear();
    for (std::size_t i = 0; i < v.size(); ++i) addHints(hint_, *v[i], i);
    it = hint_.find(id);
    return it == hint_.end() ? v.size() : it->second;
}
ObjectPtr Document::find(ObjectId id) const {
    std::size_t i = indexOf(id);
    return i < state_.objects.size() ? findIn(state_.objects[i], id) : nullptr;
}
ObjectId Document::topLevel(ObjectId id) const {
    std::size_t i = indexOf(id);
    return i < state_.objects.size() ? state_.objects[i]->id : 0;
}
static bool lockPath(const Object& o, ObjectId id, std::uint32_t& mask) {
    if (o.id == id) { mask |= o.locks; return true; }
    if (auto* g = std::get_if<Group>(&o.shape))
        for (const auto& c : g->children) if (lockPath(*c, id, mask)) { mask |= o.locks; return true; }
    return false;
}
std::uint32_t Document::locks(ObjectId id) const {
    std::uint32_t m = 0;
    std::size_t i = indexOf(id);
    if (i < state_.objects.size()) lockPath(*state_.objects[i], id, m);
    return m;
}

Result<std::vector<ObjectId>> Document::resolve(std::int32_t scope) const {
    Result<std::vector<ObjectId>> r;
    if (scope > 0) {
        if (find(scope)) r.value.push_back(scope); else r.error = Err::badObject;
    } else if (scope == 0) {
        r.value = selection_;
        if (r.value.empty()) r.error = Err::noSelection;
    } else if (scope == -1 || scope == -4 || scope == -5) {
        for (const auto& o : state_.objects) if (scope == -1 || o->background == (scope == -5)) r.value.push_back(o->id);
        if (r.value.empty()) r.error = scope == -1 ? Err::emptyDocument : scope == -4 ? Err::noForeground : Err::noBackground;
    } else r.error = Err::badScope;
    return r;
}
Result<std::vector<ObjectId>> Document::children(std::int32_t scope) const {
    if (scope <= 0) return resolve(scope);
    Result<std::vector<ObjectId>> r;
    ObjectPtr o = find(scope);
    if (!o) { r.error = Err::badObject; return r; }
    if (auto* g = std::get_if<Group>(&o->shape)) for (const auto& c : g->children) r.value.push_back(c->id);
    else r.error = Err::wrongType;
    return r;
}

// ---- transactions ----------------------------------------------------------------------------

void Document::applyChange(const Change& c, bool forward) {
    auto& v = state_.objects;
    auto at = [&](std::size_t i) { return v.begin() + std::ptrdiff_t(i); };
    switch (c.kind) {
        case Change::add: if (forward) v.insert(at(c.index), c.after); else v.erase(at(c.index)); break;
        case Change::erase: if (forward) v.erase(at(c.index)); else v.insert(at(c.index), c.before); break;
        case Change::change: v[c.index] = forward ? c.after : c.before; break;
        case Change::order: v = forward ? c.orderAfter : c.orderBefore; break;
        case Change::settings: state_.settings = forward ? *c.settingsAfter : *c.settingsBefore; break;
        case Change::resource: if (forward) state_.resources[c.key] = c.value; else state_.resources.erase(c.key); break;
    }
}
void Document::record(Change c) {
    touch(c);
    applyChange(c, true);
    if (open_) open_->changes.push_back(std::move(c));
}
void Document::prune() {
    selection_.erase(std::remove_if(selection_.begin(), selection_.end(), [&](ObjectId id) {
        std::size_t i = indexOf(id);
        return i >= state_.objects.size() || state_.objects[i]->id != id;
    }), selection_.end());
}
Err Document::transact(std::string_view label, const std::function<Err(Document&)>& fn) {
    if (depth_) return fn(*this);
    Step step{std::string(label), {}, selection_, {}};
    ObjectId nextId = state_.nextId;
    open_ = &step;
    ++depth_;
    auto rollback = [&] {
        for (auto it = step.changes.rbegin(); it != step.changes.rend(); ++it) applyChange(*it, false);
        state_.nextId = nextId;
        selection_ = step.selectionBefore;
    };
    Err e;
    try { e = fn(*this); if (e == Err::ok) settle(step.changes); }
    catch (...) { rollback(); open_ = nullptr; --depth_; throw; }
    open_ = nullptr;
    --depth_;
    if (e != Err::ok) { rollback(); return e; }
    mergeLabel_.clear();
    if (step.changes.empty()) return e;
    prune();
    step.selectionAfter = selection_;
    ++revision_;
    redo_.clear();
    if (levels_) undo_.push_back(std::move(step));
    if (undo_.size() > levels_) undo_.erase(undo_.begin(), undo_.end() - std::ptrdiff_t(levels_));
    return e;
}
Err Document::transactMerging(std::string_view label, const std::function<Err(Document&)>& fn) {
    bool join = !label.empty() && mergeLabel_ == label && !undo_.empty() && !depth_;
    std::size_t before = undo_.size();
    std::uint64_t revision = revision_;
    Err e = transact(label, fn);
    if (depth_ || e != Err::ok || revision_ == revision) return e;
    if (join && before && undo_.size() >= 2) {
        Step last = std::move(undo_.back());
        undo_.pop_back();
        Step& to = undo_.back();
        for (auto& c : last.changes) {
            // Typing replaces one object over and over: keep only the first and last version.
            // A connector that follows a growing text takes turns with it, hence the search.
            Change* same = nullptr;
            if (c.kind == Change::change)
                for (auto it = to.changes.rbegin(); it != to.changes.rend() && it->kind == Change::change && !same; ++it) if (it->index == c.index) same = &*it;
            if (same) same->after = std::move(c.after);
            else to.changes.push_back(std::move(c));
        }
        to.selectionAfter = std::move(last.selectionAfter);
    }
    mergeLabel_ = label;
    return e;
}
ObjectId Document::newId() { return state_.nextId++; }
ObjectId Document::add(Object o) {
    o.id = newId();
    ObjectId id = o.id;
    insert(std::make_shared<const Object>(std::move(o)), state_.objects.size());
    return id;
}
void Document::insert(ObjectPtr o, std::size_t index) {
    index = std::min(index, state_.objects.size());
    if (index == state_.objects.size()) addHints(hint_, *o, index);
    Change c{};
    c.kind = Change::add;
    c.index = index;
    c.after = std::move(o);
    record(std::move(c));
}
static ObjectPtr rebuilt(const ObjectPtr& o, ObjectId id, const ObjectPtr& with) {
    if (o->id == id) return with;
    auto* g = std::get_if<Group>(&o->shape);
    if (!g) return nullptr;
    for (std::size_t i = 0; i < g->children.size(); ++i)
        if (auto r = rebuilt(g->children[i], id, with)) {
            auto n = std::make_shared<Object>(*o);
            std::get<Group>(n->shape).children[i] = std::move(r);
            refreshGroup(*n);
            return n;
        }
    return nullptr;
}
Err Document::replace(ObjectId id, Object o) {
    std::size_t i = indexOf(id);
    if (i >= state_.objects.size()) return Err::badObject;
    o.id = id;
    Change c{};
    c.kind = Change::change;
    c.index = i;
    c.before = state_.objects[i];
    c.after = rebuilt(c.before, id, std::make_shared<const Object>(std::move(o)));
    record(std::move(c));
    return Err::ok;
}
Err Document::remove(ObjectId id) {
    std::size_t i = indexOf(id);
    if (i >= state_.objects.size()) return Err::badObject;
    if (state_.objects[i]->id == id) {
        Change c{};
        c.kind = Change::erase;
        c.index = i;
        c.before = state_.objects[i];
        record(std::move(c));
        return Err::ok;
    }
    // A member of a group. A group left with one member is replaced by that member.
    std::function<ObjectPtr(const ObjectPtr&)> without = [&](const ObjectPtr& o) -> ObjectPtr {
        auto* g = std::get_if<Group>(&o->shape);
        if (!g) return o;
        auto n = std::make_shared<Object>(*o);
        auto& k = std::get<Group>(n->shape).children;
        k.clear();
        for (const auto& child : g->children) if (child->id != id) k.push_back(without(child));
        if (k.size() == 1) { auto only = std::make_shared<Object>(*k[0]); only->background = o->background; return only; }
        refreshGroup(*n);
        return n;
    };
    Change c{};
    c.kind = Change::change;
    c.index = i;
    c.before = state_.objects[i];
    c.after = without(c.before);
    record(std::move(c));
    return Err::ok;
}
Err Document::reorder(std::vector<ObjectId> ids) {
    if (ids.size() != state_.objects.size()) return Err::badObject;
    std::unordered_map<ObjectId, ObjectPtr> m;
    for (const auto& o : state_.objects) m[o->id] = o;
    Change c{};
    c.kind = Change::order;
    c.orderBefore = state_.objects;
    for (ObjectId id : ids) {
        auto it = m.find(id);
        if (it == m.end() || !it->second) return Err::badObject;
        c.orderAfter.push_back(std::move(it->second));
        it->second = nullptr;
    }
    if (c.orderAfter != c.orderBefore) record(std::move(c));
    // The selection is kept back to front.
    select(selection_);
    return Err::ok;
}
void Document::setSettings(Settings s) {
    Change c{};
    c.kind = Change::settings;
    c.settingsBefore = std::make_shared<const Settings>(state_.settings);
    c.settingsAfter = std::make_shared<const Settings>(std::move(s));
    record(std::move(c));
}
std::string Document::addResource(Resource r) {
    std::string key = r.bytes ? sha256(*r.bytes) : std::string();
    if (state_.resources.count(key)) return key;
    Change c{};
    c.kind = Change::resource;
    c.key = key;
    c.value = std::move(r);
    record(std::move(c));
    return key;
}
std::string Document::keepResource(Resource r) {
    std::string key = r.bytes ? sha256(*r.bytes) : std::string();
    state_.resources.emplace(key, std::move(r));
    return key;
}
void Document::select(std::vector<ObjectId> ids) {
    std::unordered_set<ObjectId> want(ids.begin(), ids.end());
    selection_.clear();
    if (want.empty()) return;
    for (const auto& o : state_.objects) if (want.count(o->id)) selection_.push_back(o->id);
}
bool Document::undo() {
    if (undo_.empty() || depth_) return false;
    Step s = std::move(undo_.back());
    undo_.pop_back();
    for (auto it = s.changes.rbegin(); it != s.changes.rend(); ++it) { touch(*it); applyChange(*it, false); }
    selection_ = s.selectionBefore;
    prune();
    redo_.push_back(std::move(s));
    ++revision_;
    mergeLabel_.clear();
    return true;
}
bool Document::redo() {
    if (redo_.empty() || depth_) return false;
    Step s = std::move(redo_.back());
    redo_.pop_back();
    for (const auto& c : s.changes) { touch(c); applyChange(c, true); }
    selection_ = s.selectionAfter;
    prune();
    undo_.push_back(std::move(s));
    ++revision_;
    mergeLabel_.clear();
    return true;
}
void Document::clearHistory() { undo_.clear(); redo_.clear(); mergeLabel_.clear(); }
void Document::setUndoLevels(int n) {
    levels_ = std::size_t(std::clamp(n, 0, 1000));
    if (undo_.size() > levels_) undo_.erase(undo_.begin(), undo_.end() - std::ptrdiff_t(levels_));
}
static const Connector* connectorOf(const Object& o) { auto* s = std::get_if<Segment>(&o.shape); return s ? s->connector.get() : nullptr; }
static bool holdsConnector(const Object& o) {
    if (auto* g = std::get_if<Group>(&o.shape)) return std::any_of(g->children.begin(), g->children.end(), [](const ObjectPtr& c) { return holdsConnector(*c); });
    return connectorOf(o) != nullptr;
}
static void collectConnectors(const Object& o, std::vector<ObjectId>& out) {
    if (auto* g = std::get_if<Group>(&o.shape)) { for (const auto& c : g->children) collectConnectors(*c, out); return; }
    if (connectorOf(o)) out.push_back(o.id);
}
void Document::load(Snapshot s) {
    if (!s.live) { s.live = std::move(state_.live); s.showData = state_.showData; }
    state_ = std::move(s);
    linksKnown_ = false;
    selection_.clear();
    hint_.clear();
    clearHistory();
    ++revision_;
    saved_ = revision_;
    std::vector<Change> fresh;                               // connectors written without a route
    for (std::size_t i = 0; i < state_.objects.size(); ++i) {
        std::vector<ObjectId> ids;
        collectConnectors(*state_.objects[i], ids);
        if (std::none_of(ids.begin(), ids.end(), [&](ObjectId id) { return std::get<Segment>(findIn(state_.objects[i], id)->shape).connector->stale; })) continue;
        Change c{};
        c.kind = Change::add;
        c.after = state_.objects[i];
        fresh.push_back(std::move(c));
    }
    settle(fresh);
}

void Document::setLive(std::shared_ptr<const LiveData> rows, bool show) {
    state_.live = std::move(rows);
    state_.showData = show;
    bool clean = saved_ == revision_;                        // drawn again, but not changed
    ++revision_;
    if (clean) saved_ = revision_;
}

// ---- connectors --------------------------------------------------------------------------------

void Document::touch(const Change& c) {
    if (linksKnown_ && ((c.before && holdsConnector(*c.before)) || (c.after && holdsConnector(*c.after)))) linksKnown_ = false;
}
// What changed, object by object: the first version seen before, by ID.
static void compare(const ObjectPtr& before, const ObjectPtr& after, std::unordered_map<ObjectId, ObjectPtr>& old, std::unordered_set<ObjectId>& touched) {
    if (before == after) return;
    const ObjectPtr& any = before ? before : after;
    touched.insert(any->id);
    if (before) old.try_emplace(before->id, before);
    auto* a = before ? std::get_if<Group>(&before->shape) : nullptr;
    auto* b = after ? std::get_if<Group>(&after->shape) : nullptr;
    if (a && b && a->children.size() == b->children.size() && std::equal(a->children.begin(), a->children.end(), b->children.begin(), [](const ObjectPtr& p, const ObjectPtr& q) { return p->id == q->id; })) {
        for (std::size_t i = 0; i < a->children.size(); ++i) compare(a->children[i], b->children[i], old, touched);
        return;
    }
    if (a) for (const auto& c : a->children) compare(c, nullptr, old, touched);
    if (b) for (const auto& c : b->children) compare(nullptr, c, old, touched);
}
void Document::settle(const std::vector<Change>& changes) {
    if (changes.empty()) return;
    if (!linksKnown_) {
        links_.clear();
        for (const auto& o : state_.objects) collectConnectors(*o, links_);
        linksKnown_ = true;
    }
    if (links_.empty()) return;
    std::unordered_map<ObjectId, ObjectPtr> old;
    std::unordered_set<ObjectId> touched;
    for (const Change& c : changes) if (c.kind == Change::add || c.kind == Change::erase || c.kind == Change::change) compare(c.before, c.after, old, touched);
    if (touched.empty()) return;
    auto near = [](Point a, Point b) { return std::fabs(a.x - b.x) < 1e-6 && std::fabs(a.y - b.y) < 1e-6; };
    std::vector<ObjectId> links = links_;                     // replace() below makes the list unknown
    for (ObjectId id : links) {
        ObjectPtr now = find(id);
        if (!now) continue;
        const Segment& s = std::get<Segment>(now->shape);
        const Connector& c = *s.connector;
        bool self = touched.count(id) != 0;
        if (!self && !touched.count(c.from.object) && !touched.count(c.to.object)) continue;
        auto was = old.find(id);
        const Segment* before = was == old.end() ? nullptr : std::get_if<Segment>(&was->second->shape);
        ObjectPtr target[2];
        bool again = c.stale, loose[2] = {};
        for (int k = 0; k < 2; ++k) {
            const Attachment& a = k ? c.to : c.from;
            if (!a.object) continue;
            target[k] = find(a.object);
            if (!target[k] || connectorOf(*target[k])) { loose[k] = true; target[k] = nullptr; continue; }
            if (c.stale) continue;
            Point end = k ? s.to : s.from, last = before && before->connector ? (k ? before->to : before->from) : end;
            if (!touched.count(a.object)) {
                if (near(last, end)) continue;
                again = true;
                if (!touched.count((k ? c.from : c.to).object)) { loose[k] = true; target[k] = nullptr; }   // the line was moved alone
                continue;
            }
            auto o = old.find(a.object);
            if (o == old.end()) continue;                     // added in this step, with its line
            bool together = near(placeIn(*o->second, last), placeIn(*target[k], end));
            Rect b0 = boundary(*o->second), b1 = boundary(*target[k]);
            bool changed = !together || !near({b0.x, b0.y}, {b1.x, b1.y}) || !near({b0.width, b0.height}, {b1.width, b1.height});
            if (changed && !(self && together)) again = true;
        }
        if (!again && !loose[0] && !loose[1]) continue;
        Object n = *now;
        auto& t = std::get<Segment>(n.shape);
        if (loose[0] || loose[1]) {
            auto k = std::make_shared<Connector>(c);
            if (loose[0]) k->from = {};
            if (loose[1]) k->to = {};
            t.connector = std::move(k);
        }
        if (again) route(t, target[0].get(), target[1].get());
        n.frame = pathBounds(segmentPath(t), {});
        n.rotation = 0;
        n.flipH = n.flipV = false;
        replace(id, std::move(n));
    }
}

bool Document::refresh(const std::function<bool(Object&)>& fn) {
    std::function<ObjectPtr(const ObjectPtr&)> visit = [&](const ObjectPtr& o) -> ObjectPtr {
        if (auto* g = std::get_if<Group>(&o->shape)) {
            std::shared_ptr<Object> n;
            for (std::size_t i = 0; i < g->children.size(); ++i)
                if (auto c = visit(g->children[i])) {
                    if (!n) n = std::make_shared<Object>(*o);
                    std::get<Group>(n->shape).children[i] = std::move(c);
                }
            if (n) refreshGroup(*n);
            return n;
        }
        auto* t = std::get_if<Text>(&o->shape);
        auto* p = std::get_if<Picture>(&o->shape);
        if (!(t && !t->references.empty()) && !(p && p->reference)) return nullptr;
        auto n = std::make_shared<Object>(*o);
        return fn(*n) ? n : nullptr;
    };
    bool any = false;
    std::vector<Change> changed;
    for (std::size_t i = 0; i < state_.objects.size(); ++i) if (auto n = visit(state_.objects[i])) {
        Change c{};
        c.kind = Change::change;
        c.index = i;
        c.before = std::move(state_.objects[i]);
        c.after = n;
        state_.objects[i] = std::move(n);
        changed.push_back(std::move(c));
        any = true;
    }
    settle(changed);                                         // open_ is null: outside undo, like the values
    if (any) { bool clean = saved_ == revision_; ++revision_; if (clean) saved_ = revision_; }
    return any;
}

}  // namespace dr
