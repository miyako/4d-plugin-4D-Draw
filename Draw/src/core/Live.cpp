#include "Live.h"
#include "Format.h"
#include "Geometry.h"
#include "Text.h"
#include <algorithm>
#include <cmath>

namespace dr {

using json::Value;

std::string rowKey(const Value& v) {
    if (v.isNumber()) return "n" + json::formatNumber(v.number());
    if (v.isString()) return "t" + v.string();
    return {};
}
bool parseColor(const std::string& s, std::int32_t& out) {
    if (s.size() != 7 || s[0] != '#' || s.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) return false;
    out = std::int32_t(std::stoul(s.substr(1), nullptr, 16));
    return true;
}
const Value* rowOf(const LiveData* d, const Object& o, const Value* inherited) {
    if (!o.data || o.data->source.empty()) return inherited;
    if (!d) return nullptr;
    auto s = d->sources.find(o.data->source);
    if (s == d->sources.end()) return nullptr;
    auto r = s->second->rows.find(rowKey(o.data->key.isNull() ? Value(o.refnum) : o.data->key));
    return r == s->second->rows.end() ? nullptr : &r->second;
}

bool matches(const Condition& c, const Value& row) {
    using Op = Condition::Op;
    const Value* v = row.find(c.field);
    if (!v) return false;
    if (c.op == Op::empty) return v->isNull() || (v->isString() && v->string().empty());
    auto same = [](const Value& a, const Value& b) { return a.type() == b.type() && !a.isObject() && !a.isArray() && a == b; };
    if (c.op == Op::in) return std::any_of(c.value.items().begin(), c.value.items().end(), [&](const Value& k) { return same(*v, k); });
    if (v->type() != c.value.type()) return false;              // different types never match, not even as "different"
    if (c.op == Op::equal) return same(*v, c.value);
    if (c.op == Op::different) return !same(*v, c.value);
    int order;
    if (v->isNumber()) order = v->number() < c.value.number() ? -1 : v->number() > c.value.number();
    else if (v->isString()) { int k = v->string().compare(c.value.string()); order = k < 0 ? -1 : k > 0; }
    else return false;
    switch (c.op) {
        case Op::less: return order < 0;
        case Op::lessEqual: return order <= 0;
        case Op::greater: return order > 0;
        default: return order >= 0;
    }
}

static std::string shownValue(const Value& v, const std::string& format) {
    if (v.isNumber()) return isTimeFormat(format) ? formatTime(std::int64_t(v.number()), format) : formatValue(v.number(), format);
    if (v.isBool()) return v.boolean() ? "True" : "False";
    if (!v.isString()) return {};
    const std::string& s = v.string();
    auto digits = [&](std::size_t at, std::size_t n) { return s.find_first_not_of("0123456789", at) >= at + n || s.find_first_not_of("0123456789", at) == std::string::npos; };
    if (isDateFormat(format) && s.size() >= 10 && s[4] == '-' && s[7] == '-' && digits(0, 4) && digits(5, 2) && digits(8, 2))
        return formatDate(std::stoi(s.substr(0, 4)), std::stoi(s.substr(5, 2)), std::stoi(s.substr(8, 2)), format);
    return s;
}
std::string fillPlaceholders(const std::string& p, const Value& row) {
    std::string out;
    for (std::size_t i = 0; i < p.size(); ++i) {
        if (p[i] != '{') { out += p[i]; continue; }
        if (i + 1 < p.size() && p[i + 1] == '{') { out += '{'; ++i; continue; }
        std::size_t e = p.find('}', i);
        if (e == std::string::npos) { out.append(p, i, std::string::npos); break; }
        std::string name = p.substr(i + 1, e - i - 1), format;
        if (std::size_t k = name.find(';'); k != std::string::npos) { format = canonicalFormat(name.substr(k + 1)); name.resize(k); }
        if (const Value* v = row.find(name)) out += shownValue(*v, format);
        i = e;
    }
    return out;
}

// The value a rule gives, or null when it does not apply.
static Value valueOf(const Rule& r, const Value& row) {
    for (const Condition& c : r.when) if (!matches(c, row)) return {};
    if (r.field.empty()) return r.value;
    const Value* v = row.find(r.field);
    if (!v) return {};
    if (r.scale.empty()) return *v;
    if (!v->isNumber()) return {};
    double x = v->number();
    const auto& s = r.scale;
    if (x <= s.front().first) return s.front().second;
    if (x >= s.back().first) return s.back().second;
    std::size_t i = 1;
    while (s[i].first < x) ++i;
    double t = (x - s[i - 1].first) / (s[i].first - s[i - 1].first);
    const Value &a = s[i - 1].second, &b = s[i].second;
    if (a.isNumber() && b.isNumber()) return a.number() + (b.number() - a.number()) * t;
    std::int32_t p, q;
    if (!parseColor(a.string(), p) || !parseColor(b.string(), q)) return {};
    static const char hex[] = "0123456789ABCDEF";
    std::string out = "#";
    for (int k = 16; k >= 0; k -= 8) { int c = int(std::lround((p >> k & 255) + ((q >> k & 255) - (p >> k & 255)) * t)); out += hex[c >> 4]; out += hex[c & 15]; }
    return out;
}

std::optional<Look> look(const Object& o, const Value* row) {
    if (!row || !o.data || o.data->rules.empty()) return {};
    using Set = Rule::Set;
    std::optional<Look> out;
    std::uint32_t done = 0;
    for (const Rule& r : o.data->rules) {
        std::uint32_t bit = 1u << int(r.set);
        if (done & bit) continue;
        Value v = valueOf(r, *row);
        if (v.isNull()) continue;
        if (!out) out = Look{o, {}};
        Object& k = out->object;
        Fill* fill = fillOf(k);
        Line* line = lineOf(k);
        Text* text = std::get_if<Text>(&k.shape);
        std::int32_t c = 0;
        bool color = v.isString() && parseColor(v.string(), c), unit = v.isNumber() && v.number() >= 0 && v.number() <= 1;
        bool pattern = v.isInteger() && v.number() >= 1 && v.number() <= 36, ok = false;
        auto shadow = [&](auto change) { if (!k.shadow) return; auto s = std::make_shared<Shadow>(*k.shadow); change(*s); k.shadow = std::move(s); ok = true; };
        switch (r.set) {
            case Set::fillColor: if (fill && color) { fill->color = c; ok = true; } break;
            case Set::fillPattern: if (fill && pattern) { fill->pattern = v.integer(); ok = true; } break;
            case Set::fillOpacity: if (fill && unit) { fill->opacity = v.number(); ok = true; } break;
            case Set::lineColor: if (line && color) { line->color = c; ok = true; } break;
            case Set::linePattern: if (line && pattern) { line->pattern = v.integer(); ok = true; } break;
            case Set::lineOpacity: if (line && unit) { line->opacity = v.number(); ok = true; } break;
            case Set::lineWidth: if (line && v.isNumber() && v.number() >= 0 && v.number() <= 1000) { line->width = v.number(); ok = true; } break;
            case Set::textColor: if (text && color) { text->style.color = c; for (Run& n : text->runs) n.style.color = c; ok = true; } break;
            case Set::text:
                if (text && !v.isArray() && !v.isObject()) {
                    std::string s = r.field.empty() && v.isString() ? fillPlaceholders(v.string(), *row) : shownValue(v, "");
                    text->content = plainText(toUtf16(s));
                    std::replace(text->content.begin(), text->content.end(), kReferenceChar, u' ');
                    text->runs.clear();
                    text->references.clear();
                    ok = true;
                }
                break;
            case Set::level: if (fill && unit && !std::holds_alternative<Arc>(k.shape)) { out->level = v.number(); ok = true; } break;
            case Set::hidden: if (v.isBool()) { k.hidden = v.boolean(); ok = true; } break;
            case Set::shadowColor: if (color) shadow([&](Shadow& s) { s.color = c; }); break;
            case Set::shadowOpacity: if (unit) shadow([&](Shadow& s) { s.opacity = v.number(); }); break;
        }
        if (ok) done |= bit;
    }
    if (!done) return {};
    return out;
}

static std::optional<Look> find(const LiveData* d, const Object& o, ObjectId id, const Value* row) {
    row = rowOf(d, o, row);
    if (o.id == id) return look(o, row);
    if (auto* g = std::get_if<Group>(&o.shape)) for (const auto& c : g->children) if (auto r = find(d, *c, id, row)) return r;
    return {};
}
std::optional<Look> lookIn(const LiveData* d, const Object& top, ObjectId id) { return d ? find(d, top, id, nullptr) : std::nullopt; }
bool shownHidden(const LiveData* d, const Object& top) {
    if (!d || !top.data) return false;
    auto l = look(top, rowOf(d, top, nullptr));
    return l && l->object.hidden;
}

}  // namespace dr
