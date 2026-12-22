// The document inside a PNG (compressed iTXt) or an SVG (<metadata>), and the PNG's physical size.
#include "Skia.h"
#include "../core/Text.h"
#include "third_party/externals/zlib/zlib.h"
#include <cmath>
#include <cstring>

namespace dr::render {

static constexpr char kKey[] = "com.4d.draw.document";
static constexpr std::uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
static constexpr std::size_t kMost = 256u << 20;

static std::uint32_t be32(const std::uint8_t* p) { return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3]; }
static void put32(Bytes& b, std::uint32_t v) { for (int s = 24; s >= 0; s -= 8) b.push_back(std::uint8_t(v >> s)); }
static void chunk(Bytes& out, const char* type, const Bytes& data) {
    put32(out, std::uint32_t(data.size()));
    std::size_t at = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    put32(out, std::uint32_t(crc32(0, out.data() + at, uInt(out.size() - at))));
}
template <class F> static void eachChunk(const Bytes& b, F f) {          // f(type, data, length, start, end) -> continue
    if (b.size() < 8 || std::memcmp(b.data(), kSignature, 8)) return;
    for (std::size_t i = 8; i + 12 <= b.size();) {
        std::size_t n = be32(&b[i]);
        if (n > b.size() - i - 12) return;
        if (!f(reinterpret_cast<const char*>(&b[i + 4]), &b[i + 8], n, i, i + 12 + n)) return;
        i += 12 + n;
    }
}
Bytes pngWithChunks(const Bytes& png, double scale, const Bytes* document) {
    Bytes out(png.begin(), png.begin() + 8);
    eachChunk(png, [&](const char* type, const std::uint8_t*, std::size_t, std::size_t a, std::size_t e) {
        if (!std::memcmp(type, "IEND", 4) && document) {
            uLongf n = compressBound(uLong(document->size()));
            Bytes z(n);
            compress2(z.data(), &n, document->data(), uLong(document->size()), 9);
            Bytes d(kKey, kKey + sizeof kKey);                    // keyword and its zero
            d.insert(d.end(), {1, 0, 0, 0});                      // compressed, deflate, no language, no translated keyword
            d.insert(d.end(), z.begin(), z.begin() + std::ptrdiff_t(n));
            chunk(out, "iTXt", d);
        }
        if (std::memcmp(type, "pHYs", 4)) out.insert(out.end(), png.begin() + std::ptrdiff_t(a), png.begin() + std::ptrdiff_t(e));
        if (!std::memcmp(type, "IHDR", 4)) {
            Bytes d;
            std::uint32_t v = std::uint32_t(std::lround(scale * 72 / 0.0254));
            put32(d, v);
            put32(d, v);
            d.push_back(1);
            chunk(out, "pHYs", d);
        }
        return true;
    });
    return out;
}
double pngPixelsPerPoint(const Bytes& b) {
    double v = 0;
    eachChunk(b, [&](const char* type, const std::uint8_t* d, std::size_t n, std::size_t, std::size_t) {
        if (!std::memcmp(type, "pHYs", 4) && n == 9 && d[8] == 1 && be32(d) == be32(d + 4)) v = be32(d) * 0.0254 / 72;
        return std::memcmp(type, "IDAT", 4) != 0;
    });
    // 72 and 144 dpi do not divide evenly into metres.
    return std::fabs(v - std::round(v * 100) / 100) < 1e-3 ? std::round(v * 100) / 100 : v;
}
Result<Bytes> embeddedDocument(const Bytes& b) {
    Result<Bytes> r;
    r.error = Err::noPicture;
    eachChunk(b, [&](const char* type, const std::uint8_t* d, std::size_t n, std::size_t, std::size_t) {
        if (std::memcmp(type, "iTXt", 4) || n < sizeof kKey + 4 || std::memcmp(d, kKey, sizeof kKey)) return true;
        std::size_t i = sizeof kKey;
        bool compressed = d[i] == 1;
        i += 2;
        for (int k = 0; k < 2; ++k) { while (i < n && d[i]) ++i; ++i; }
        if (i > n) { r.error = Err::badFileType; return false; }
        if (!compressed) { r.value.assign(d + i, d + n); r.error = Err::ok; return false; }
        z_stream z{};
        if (inflateInit(&z) != Z_OK) { r.error = Err::memory; return false; }
        z.next_in = const_cast<Bytef*>(d + i);
        z.avail_in = uInt(n - i);
        int e = Z_OK;
        while (e == Z_OK && r.value.size() < kMost) {
            std::size_t at = r.value.size();
            r.value.resize(at + 65536);
            z.next_out = r.value.data() + at;
            z.avail_out = 65536;
            e = inflate(&z, Z_NO_FLUSH);
            r.value.resize(at + 65536 - z.avail_out);
        }
        inflateEnd(&z);
        r.error = e == Z_STREAM_END ? Err::ok : Err::badFileType;
        if (r.error != Err::ok) r.value.clear();
        return false;
    });
    if (r.error != Err::noPicture || b.size() < 8 || !std::memcmp(b.data(), kSignature, 8)) return r;
    std::string_view s(reinterpret_cast<const char*>(b.data()), b.size());
    // 4D may rewrite the attributes; the id is what counts.
    std::size_t at = s.find(std::string("id=\"") + kKey + "\"");
    if (at == std::string_view::npos) return r;
    std::size_t from = s.find('>', at), to = s.find("</metadata", at);
    r.error = Err::badFileType;
    if (from == std::string_view::npos || to == std::string_view::npos || from + 1 > to) return r;
    std::string_view t = s.substr(from + 1, to - from - 1);
    for (std::size_t i = 0; i < t.size(); ++i) {
        auto entity = [&](std::string_view e, char c) { if (t.substr(i, e.size()) != e) return false; r.value.push_back(std::uint8_t(c)); i += e.size() - 1; return true; };
        if (t[i] != '&') r.value.push_back(std::uint8_t(t[i]));
        else if (!entity("&lt;", '<') && !entity("&gt;", '>') && !entity("&amp;", '&') && !entity("&quot;", '"') && !entity("&apos;", '\'')) return {{}, Err::badFileType};
    }
    r.error = Err::ok;
    return r;
}

}  // namespace dr::render
