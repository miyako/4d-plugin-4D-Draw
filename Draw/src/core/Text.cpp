#include "Text.h"
#include <algorithm>
#include <array>
#include <cstring>

namespace dr {

void appendUtf8(std::string& out, std::uint32_t c) {
    if (c < 0x80) out += char(c);
    else if (c < 0x800) { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 63)); }
    else if (c < 0x10000) { out += char(0xE0 | c >> 12); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
    else { out += char(0xF0 | c >> 18); out += char(0x80 | (c >> 12 & 63)); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
}

namespace {
// Reads one code point. Returns false, and advances one byte, on malformed input.
bool next(std::string_view s, std::size_t& i, std::uint32_t& cp) {
    auto b = [&](std::size_t k) { return std::uint32_t(static_cast<unsigned char>(s[k])); };
    std::uint32_t c = b(i);
    if (c < 0x80) { cp = c; ++i; return true; }
    int n = c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 0;
    if (!n || i + std::size_t(n) >= s.size()) { ++i; return false; }
    cp = c & (0x3Fu >> n);
    for (int k = 1; k <= n; ++k) {
        std::uint32_t t = b(i + std::size_t(k));
        if ((t & 0xC0) != 0x80) { ++i; return false; }
        cp = cp << 6 | (t & 63);
    }
    static const std::uint32_t least[] = {0, 0x80, 0x800, 0x10000};
    if (cp < least[n] || cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) { ++i; return false; }
    i += std::size_t(n) + 1;
    return true;
}
}  // namespace

bool validUtf8(std::string_view s) {
    std::uint32_t cp;
    for (std::size_t i = 0; i < s.size();) {
        if (static_cast<unsigned char>(s[i]) < 0x80) { ++i; continue; }
        if (!next(s, i, cp)) return false;
    }
    return true;
}
std::u16string toUtf16(std::string_view s) {
    std::u16string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        std::uint32_t cp = 0;
        if (!next(s, i, cp)) cp = 0xFFFD;
        if (cp < 0x10000) out += char16_t(cp);
        else { cp -= 0x10000; out += char16_t(0xD800 + (cp >> 10)); out += char16_t(0xDC00 + (cp & 1023)); }
    }
    return out;
}
std::string toUtf8(std::u16string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        std::uint32_t c = s[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000)
            c = 0x10000 + ((c - 0xD800) << 10) + (std::uint32_t(s[++i]) - 0xDC00);
        else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        appendUtf8(out, c);
    }
    return out;
}
std::string lower(std::string_view s) {
    std::u16string t = toUtf16(s);
    for (char16_t& c : t) {
        if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)) c = char16_t(c + 32);
        else if (c >= 0x400 && c <= 0x40F) c = char16_t(c + 80);
        else if (c >= 0x100 && c <= 0x137 && !(c & 1)) c = char16_t(c + 1);
        else if (c >= 0xFF21 && c <= 0xFF3A) c = char16_t(c + 32);
    }
    return toUtf8(t);
}
bool sameName(std::string_view a, std::string_view b) { return a == b || lower(a) == lower(b); }

std::string base64(const Bytes& d) {
    static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((d.size() + 2) / 3 * 4);
    for (std::size_t i = 0; i < d.size(); i += 3) {
        std::size_t n = std::min<std::size_t>(3, d.size() - i);
        std::uint32_t v = std::uint32_t(d[i]) << 16 | (n > 1 ? std::uint32_t(d[i + 1]) << 8 : 0) | (n > 2 ? d[i + 2] : 0);
        out += k[v >> 18];
        out += k[v >> 12 & 63];
        out += n > 1 ? k[v >> 6 & 63] : '=';
        out += n > 2 ? k[v & 63] : '=';
    }
    return out;
}
bool fromBase64(std::string_view s, Bytes& out) {
    out.clear();
    if (s.size() % 4) return false;
    std::size_t pad = 0;
    while (pad < 2 && pad < s.size() && s[s.size() - 1 - pad] == '=') ++pad;
    out.reserve(s.size() / 4 * 3);
    std::uint32_t v = 0;
    int bits = 0;
    for (char c : s.substr(0, s.size() - pad)) {
        int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (d < 0) return false;
        v = v << 6 | std::uint32_t(d);
        if ((bits += 6) >= 8) { bits -= 8; out.push_back(std::uint8_t(v >> bits)); }
    }
    return true;
}

std::string sha256(const Bytes& data) {
    static const std::uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    std::uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    auto rot = [](std::uint32_t x, int n) { return x >> n | x << (32 - n); };
    auto block = [&](const std::uint8_t* p) {
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = std::uint32_t(p[i*4]) << 24 | std::uint32_t(p[i*4+1]) << 16 | std::uint32_t(p[i*4+2]) << 8 | p[i*4+3];
        for (int i = 16; i < 64; ++i) {
            std::uint32_t a = rot(w[i-15],7) ^ rot(w[i-15],18) ^ w[i-15] >> 3, b = rot(w[i-2],17) ^ rot(w[i-2],19) ^ w[i-2] >> 10;
            w[i] = w[i-16] + a + w[i-7] + b;
        }
        std::uint32_t v[8];
        std::memcpy(v, h, sizeof h);
        for (int i = 0; i < 64; ++i) {
            std::uint32_t t1 = v[7] + (rot(v[4],6) ^ rot(v[4],11) ^ rot(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            std::uint32_t t2 = (rot(v[0],2) ^ rot(v[0],13) ^ rot(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int k = 7; k > 0; --k) v[k] = v[k-1];
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; ++i) h[i] += v[i];
    };
    std::size_t n = data.size(), i = 0;
    for (; i + 64 <= n; i += 64) block(data.data() + i);
    std::uint8_t tail[128] = {};
    std::size_t rest = n - i;
    if (rest) std::memcpy(tail, data.data() + i, rest);
    tail[rest] = 0x80;
    std::size_t size = rest < 56 ? 64 : 128;
    std::uint64_t bits = std::uint64_t(n) * 8;
    for (int k = 0; k < 8; ++k) tail[size - 1 - std::size_t(k)] = std::uint8_t(bits >> (8 * k));
    block(tail);
    if (size == 128) block(tail + 64);
    static const char hex[] = "0123456789abcdef";
    std::string out;
    for (std::uint32_t x : h) for (int k = 28; k >= 0; k -= 4) out += hex[x >> k & 15];
    return out;
}

// ---- references ----------------------------------------------------------------------------

std::string referenceName(const Reference& r) {
    std::string s = "<<";
    if (r.kind == Reference::Kind::expression) s += r.expression;
    else {
        s += "[" + (r.tableName.empty() ? "Table " + std::to_string(r.table) : r.tableName) + "]";
        s += r.fieldName.empty() ? "Field " + std::to_string(r.field) : r.fieldName;
    }
    if (!r.format.empty()) s += ";" + r.format;
    return s + ">>";
}

Displayed display(const Text& t, bool values) {
    Displayed d;
    d.text.style = t.style;
    d.text.justify = t.justify;
    d.text.fixedFrame = t.fixedFrame;
    d.text.expandUp = t.expandUp;
    std::int32_t n = std::int32_t(t.content.size());
    d.start.resize(std::size_t(n) + 1);
    if (t.references.empty()) {
        d.text.content = t.content;
        d.text.runs = t.runs;
        for (std::int32_t i = 0; i <= n; ++i) d.start[std::size_t(i)] = i;
        return d;
    }
    std::size_t r = 0;
    for (std::int32_t i = 0; i < n; ++i) {
        d.start[std::size_t(i)] = std::int32_t(d.text.content.size());
        while (r < t.references.size() && t.references[r].at < i) ++r;
        if (r < t.references.size() && t.references[r].at == i) {
            const Reference& ref = t.references[r];
            d.text.content += values && ref.value ? plainText(toUtf16(*ref.value)) : toUtf16(referenceName(ref));
        } else d.text.content += t.content[std::size_t(i)];
    }
    d.start[std::size_t(n)] = std::int32_t(d.text.content.size());
    for (const Run& run : t.runs) {
        Run m{d.fromContent(run.start), 0, run.style};
        m.length = d.fromContent(run.start + run.length) - m.start;
        if (m.length > 0) d.text.runs.push_back(m);
    }
    return d;
}
std::int32_t Displayed::fromContent(std::int32_t i) const {
    return start[std::size_t(std::clamp<std::int32_t>(i, 0, std::int32_t(start.size()) - 1))];
}
std::int32_t Displayed::toContent(std::int32_t p, bool end) const {
    auto it = std::lower_bound(start.begin(), start.end(), p);
    if (it == start.end()) return std::int32_t(start.size()) - 1;
    std::int32_t i = std::int32_t(it - start.begin());
    return *it == p || end || !i ? i : i - 1;
}

// ---- styles ----------------------------------------------------------------------------------

TextStyle styleAt(const Text& t, std::int32_t index) {
    for (const Run& r : t.runs) if (index >= r.start && index < r.start + r.length) return r.style;
    return t.style;
}
void normalizeRuns(Text& t) {
    std::int32_t n = std::int32_t(t.content.size());
    std::sort(t.runs.begin(), t.runs.end(), [](const Run& a, const Run& b) { return a.start < b.start; });
    std::vector<Run> out;
    std::int32_t end = 0;
    for (Run r : t.runs) {
        std::int32_t stop = std::min(n, r.start + r.length);
        r.start = std::max(r.start, end);
        r.length = stop - r.start;
        if (r.length <= 0) continue;
        end = stop;
        if (r.style == t.style) continue;
        if (!out.empty() && out.back().start + out.back().length == r.start && out.back().style == r.style) out.back().length += r.length;
        else out.push_back(r);
    }
    t.runs = std::move(out);
}
void changeStyle(Text& t, std::int32_t first, std::int32_t last, const std::function<void(TextStyle&)>& fn) {
    std::int32_t n = std::int32_t(t.content.size());
    first = std::clamp(first, 0, n);
    last = std::clamp(last, first, n);
    if (first == 0 && last == n) {
        fn(t.style);
        for (Run& r : t.runs) fn(r.style);
        normalizeRuns(t);
        return;
    }
    if (first == last) return;
    std::vector<Run> out;
    std::int32_t at = 0;
    auto add = [&](std::int32_t a, std::int32_t b, const TextStyle& base) {     // [a, b) has one style
        for (std::int32_t cuts[] = {a, std::clamp(first, a, b), std::clamp(last, a, b), b}, k = 0; k < 3; ++k) {
            if (cuts[k] == cuts[k + 1]) continue;
            Run r{cuts[k], cuts[k + 1] - cuts[k], base};
            if (r.start >= first && r.start < last) fn(r.style);
            out.push_back(r);
        }
    };
    for (const Run& r : t.runs) {
        if (r.start > at) add(at, r.start, t.style);
        add(r.start, r.start + r.length, r.style);
        at = r.start + r.length;
    }
    if (at < n) add(at, n, t.style);
    t.runs = std::move(out);
    normalizeRuns(t);
}
void replaceText(Text& t, std::int32_t first, std::int32_t last, std::u16string_view with, const std::optional<TextStyle>& style) {
    std::int32_t n = std::int32_t(t.content.size());
    first = std::clamp(first, 0, n);
    last = std::clamp(last, first, n);
    std::int32_t added = std::int32_t(with.size()), shift = added - (last - first);
    TextStyle inherited = style ? *style : styleAt(t, first < last ? first : first > 0 ? first - 1 : 0);
    if (n == 0 && !style) inherited = t.style;
    std::vector<Run> runs;
    for (const Run& r : t.runs) {
        std::int32_t a = r.start, b = r.start + r.length;
        if (a < first) runs.push_back({a, std::min(b, first) - a, r.style});
        if (b > last) { std::int32_t s = std::max(a, last); runs.push_back({s + shift, b - s, r.style}); }
    }
    if (added) runs.push_back({first, added, inherited});
    t.runs = std::move(runs);
    std::vector<Reference> refs;
    for (Reference& r : t.references) {
        if (r.at < first) refs.push_back(std::move(r));
        else if (r.at >= last) { r.at += shift; refs.push_back(std::move(r)); }
    }
    t.references = std::move(refs);
    t.content.replace(std::size_t(first), std::size_t(last - first), with);
    normalizeRuns(t);
}
void insertReference(Text& t, std::int32_t first, std::int32_t last, Reference r) {
    static const char16_t mark[] = {kReferenceChar};
    replaceText(t, first, last, std::u16string_view(mark, 1));
    r.at = std::min(first, std::int32_t(t.content.size()) - 1);
    auto it = std::lower_bound(t.references.begin(), t.references.end(), r.at, [](const Reference& a, std::int32_t at) { return a.at < at; });
    t.references.insert(it, std::move(r));
}
std::u16string plainText(std::u16string_view s) {
    std::u16string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        char16_t c = s[i];
        if (c == '\r') { out += u'\n'; if (i + 1 < s.size() && s[i + 1] == '\n') ++i; }
        else if (c == '\n' || c == '\t' || (c >= 0x20 && c != 0x7F && c != kReferenceChar)) out += c;
    }
    return out;
}

}  // namespace dr
