// Pages of PDF files, drawn by PDFium. The only file that knows PDFium.
//
// The library is loaded on first use from the plugin's own folder, never from a search path.
// It is not thread-safe: one lock covers every call. It stays loaded until the process ends.
#include "Skia.h"
#include "fpdfview.h"
#include "include/core/SkStream.h"
#include "include/encode/SkJpegEncoder.h"
#include "include/encode/SkPngEncoder.h"
#include <cmath>
#include <filesystem>
#include <mutex>
#include <new>
#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace dr::render {
namespace {

std::mutex& mutex() { static auto* m = new std::mutex; return *m; }

std::filesystem::path folder() {                              // of the plugin, drawctl or the tests
#if defined(_WIN32)
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&mutex), &m);
    std::wstring s(32768, L'\0');
    s.resize(GetModuleFileNameW(m, s.data(), DWORD(s.size())));
    return std::filesystem::path(s).parent_path();
#else
    Dl_info i{};
    std::error_code e;
    if (!dladdr(reinterpret_cast<void*>(&mutex), &i) || !i.dli_fname) return {};
    return std::filesystem::absolute(i.dli_fname, e).parent_path();
#endif
}
void* open() {
    auto f = folder();
    if (f.empty()) return nullptr;
#if defined(_WIN32)
    return LoadLibraryExW((f / L"pdfium.dll").c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
#elif defined(__APPLE__)
    for (auto p : {f.parent_path() / "Frameworks/libpdfium.dylib", f / "libpdfium.dylib"})
        if (void* h = dlopen(p.c_str(), RTLD_NOW | RTLD_LOCAL)) return h;
    return nullptr;
#else
    return dlopen((f / "libpdfium.so").c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
}
void* symbol(void* h, const char* name) {
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(h), name));
#else
    return dlsym(h, name);
#endif
}

struct Library {
    bool ok = false;
#define DR_PDFIUM(X) X(InitLibrary) X(LoadMemDocument64) X(GetLastError) X(CloseDocument) X(GetPageCount) X(GetPageSizeByIndexF) X(LoadPage) X(ClosePage) X(RenderPageBitmap)
#define DR_PDFIUM_BITMAP(X) X(CreateEx) X(FillRect) X(Destroy)
#define DR_DECLARE(n) decltype(&FPDF_##n) n = nullptr;
#define DR_DECLARE_BITMAP(n) decltype(&FPDFBitmap_##n) n = nullptr;
    DR_PDFIUM(DR_DECLARE)
    DR_PDFIUM_BITMAP(DR_DECLARE_BITMAP)
    Library() {
        void* h = open();
        if (!h) return;
        bool all = true;
#define DR_LOAD(n) n = reinterpret_cast<decltype(n)>(symbol(h, "FPDF_" #n)); all = all && n;
#define DR_LOAD_BITMAP(n) n = reinterpret_cast<decltype(n)>(symbol(h, "FPDFBitmap_" #n)); all = all && n;
        DR_PDFIUM(DR_LOAD)
        DR_PDFIUM_BITMAP(DR_LOAD_BITMAP)
        if (!all) return;
        InitLibrary();
        ok = true;
    }
};
const Library& library() { static auto* l = new Library; return *l; }

struct File {                                                 // hold the lock while one exists
    const Library& l;
    FPDF_DOCUMENT d = nullptr;
    Err error = Err::ok;
    File(const Library& k, const Bytes& b, const std::string& password) : l(k) {
        if (!l.ok) { error = Err::disabled; return; }
        d = l.LoadMemDocument64(b.data(), b.size(), password.empty() ? nullptr : password.c_str());
        if (!d) error = l.GetLastError() == FPDF_ERR_PASSWORD ? Err::permission : Err::badFileType;
    }
    ~File() { if (d) l.CloseDocument(d); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
};
bool sizeOf(const File& f, int page, Point& size) {
    FS_SIZEF s{};
    if (!f.l.GetPageSizeByIndexF(f.d, page, &s) || !(s.width > 0) || !(s.height > 0) || s.width > 1e6f || s.height > 1e6f) return false;
    size = {s.width, s.height};
    return true;
}
Bytes bytesOf(SkDynamicMemoryWStream& s) { auto d = s.detachAsData(); return {d->bytes(), d->bytes() + d->size()}; }

}  // namespace

Result<std::vector<Point>> pdfPages(const Bytes& b, const std::string& password) {
    std::lock_guard g(mutex());
    File f(library(), b, password);
    if (f.error != Err::ok) return {{}, f.error};
    int n = f.l.GetPageCount(f.d);
    if (n < 1) return {{}, Err::badFileType};
    std::vector<Point> r;
    for (int i = 0; i < n; ++i) {
        Point s;
        if (!sizeOf(f, i, s)) s = {};                         // this page is damaged; others may be good
        r.push_back(s);
    }
    return {std::move(r)};
}

Result<PdfPicture> pdfPage(const Bytes& b, const std::string& password, int page, double dpi, double mostPixels) {
    try {
        Pixels p;
        PdfPicture r;
        double scale = dpi / 72;
        {
            std::lock_guard g(mutex());
            File f(library(), b, password);
            if (f.error != Err::ok) return {{}, f.error};
            if (page < 1 || page > f.l.GetPageCount(f.d)) return {{}, Err::outOfRange};
            Point s;
            if (!sizeOf(f, page - 1, s)) return {{}, Err::badFileType};
            r.width = s.x;
            r.height = s.y;
            if (mostPixels > 0 && s.x * s.y * scale * scale > mostPixels) scale = std::sqrt(mostPixels / (s.x * s.y));
            double w = std::max(1.0, std::round(s.x * scale)), h = std::max(1.0, std::round(s.y * scale));
            if (w * h > 100e6 || w > 60000 || h > 60000) return {{}, Err::bitmapTooLarge};
            p.width = int(w);
            p.height = int(h);
            p.bgra.resize(std::size_t(p.width) * std::size_t(p.height) * 4);
            std::unique_ptr<fpdf_page_t__, decltype(f.l.ClosePage)> one(f.l.LoadPage(f.d, page - 1), f.l.ClosePage);
            if (!one) return {{}, Err::badFileType};
            std::unique_ptr<fpdf_bitmap_t__, decltype(f.l.Destroy)> bitmap(f.l.CreateEx(p.width, p.height, FPDFBitmap_BGRx, p.bgra.data(), p.width * 4), f.l.Destroy);
            if (!bitmap) return {{}, Err::memory};
            f.l.FillRect(bitmap.get(), 0, 0, p.width, p.height, 0xFFFFFFFF);
            f.l.RenderPageBitmap(bitmap.get(), one.get(), 0, 0, p.width, p.height, 0, FPDF_ANNOT | FPDF_PRINTING);
        }
        SkPixmap m(SkImageInfo::Make(p.width, p.height, kBGRA_8888_SkColorType, kOpaque_SkAlphaType, SkColorSpace::MakeSRGB()), p.bgra.data(), std::size_t(p.width) * 4);
        SkDynamicMemoryWStream out;
        SkPngEncoder::Options fast;
        fast.fZLibLevel = 4;                                  // an A0 plan: 0.4 s and 10.8 MB; the defaults take 1.0 s and 13.1 MB
        fast.fFilterFlags = SkPngEncoder::FilterFlag::kNone;  // pages are mostly flat
        if (!SkPngEncoder::Encode(&out, m, fast)) return {{}, Err::memory};
        r.picture = {"image/png", r.width, r.height, std::make_shared<const Bytes>(bytesOf(out))};
        if (r.picture.bytes->size() > 8u << 20) {             // a scan
            SkJpegEncoder::Options k;
            k.fQuality = 90;
            if (SkJpegEncoder::Encode(&out, m, k)) {
                Bytes j = bytesOf(out);
                if (j.size() < r.picture.bytes->size()) r.picture = {"image/jpeg", r.width, r.height, std::make_shared<const Bytes>(std::move(j))};
            }
        }
        r.pixelWidth = p.width;
        r.pixelHeight = p.height;
        return {std::move(r)};
    } catch (const std::bad_alloc&) { return {{}, Err::memory}; }
}

}  // namespace dr::render
