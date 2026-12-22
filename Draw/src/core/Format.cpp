#include "Format.h"
#include "Json.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>

namespace dr {

static const char* const kNames[] = {
    "Short", "Abbreviated", "Long", "MM/DD/YYYY", "Month Date, Year", "Abbr: Month Date, Year",
    "HH:MM:SS", "HH:MM", "Hour Min Sec", "Hour Min", "HH:MM AM/PM"};
static const char* const kMonths[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
static const char* const kDays[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

const char* const* formatNames(int& count) { count = int(std::size(kNames)); return kNames; }
static int nameIndex(const std::string& f) {
    for (std::size_t i = 0; i < std::size(kNames); ++i) if (f == kNames[i]) return int(i);
    return -1;
}
bool isDateFormat(const std::string& f) { int i = nameIndex(f); return i >= 0 && i < 6; }
bool isTimeFormat(const std::string& f) { return nameIndex(f) >= 6; }
std::string canonicalFormat(const std::string& f) {
    if (f.empty() || f.size() > 2 || f.find_first_not_of("0123456789") != std::string::npos) return f;
    int n = std::stoi(f);
    if (n >= 1 && n <= 18) return "";
    if (n >= 19 && n < 19 + int(std::size(kNames))) return kNames[n - 19];
    return f;
}

static std::string fixed(double v, int decimals) {
    char b[400];
    std::snprintf(b, sizeof b, "%.*f", decimals, v);
    for (char* p = b; *p; ++p) if (*p == ',') *p = '.';
    return b;
}
std::string formatValue(double v, const std::string& all) {
    if (!std::isfinite(v)) return "";
    if (all.empty() || nameIndex(all) >= 0) return json::formatNumber(std::round(v * 1e10) / 1e10);
    // positive;negative;zero
    std::string f = all;
    std::size_t a = all.find(';');
    bool own = false;
    if (a != std::string::npos) {
        std::size_t b = all.find(';', a + 1);
        if (v == 0 && b != std::string::npos) return all.substr(b + 1).find_first_of("#0") == std::string::npos ? all.substr(b + 1) : formatValue(v, all.substr(b + 1));
        f = all.substr(0, a);
        if (v < 0) { f = all.substr(a + 1, b == std::string::npos ? b : b - a - 1); v = -v; own = true; }
    }
    std::size_t start = f.find_first_of("#0^*");
    if (start == std::string::npos) return own ? f : f + formatValue(v, "");
    std::size_t end = f.find_last_of("#0^*");
    std::string prefix = f.substr(0, start), pattern = f.substr(start, end - start + 1), suffix = f.substr(end + 1);
    if (suffix.find('%') != std::string::npos || prefix.find('%') != std::string::npos) v *= 100;
    std::size_t dot = pattern.find('.');
    int decimals = 0, least = 0, whole = 0;
    if (dot != std::string::npos) for (std::size_t i = dot + 1; i < pattern.size(); ++i) { ++decimals; if (pattern[i] == '0') least = decimals; }
    for (char c : pattern.substr(0, dot)) if (c == '0') ++whole;
    std::string s = fixed(std::fabs(v), decimals), ip = s.substr(0, s.find('.')), fp = decimals ? s.substr(s.find('.') + 1) : "";
    while (int(fp.size()) > least && fp.back() == '0') fp.pop_back();
    if (ip == "0" && !whole && !fp.empty()) ip.clear();
    while (int(ip.size()) < whole) ip = "0" + ip;
    if (pattern.find(',') != std::string::npos) for (std::ptrdiff_t i = std::ptrdiff_t(ip.size()) - 3; i > 0; i -= 3) ip.insert(std::size_t(i), ",");
    std::string out = ip + (fp.empty() ? "" : "." + fp);
    if (v < 0 && out.find_first_of("123456789") != std::string::npos) out = "-" + out;
    return prefix + out + suffix;
}
std::string formatDate(int y, int m, int d, const std::string& name) {
    if (!y && !m && !d) return "";
    m = std::clamp(m, 1, 12);
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int w = y - (m < 3), day = (w + w / 4 - w / 100 + w / 400 + t[m - 1] + d) % 7;
    char b[96];
    std::string month = kMonths[m - 1], brief = month.substr(0, 3), week = kDays[(day + 7) % 7];
    switch (nameIndex(name)) {
        case 1: std::snprintf(b, sizeof b, "%s, %s %d, %d", week.substr(0, 3).c_str(), brief.c_str(), d, y); break;
        case 2: std::snprintf(b, sizeof b, "%s, %s %d, %d", week.c_str(), month.c_str(), d, y); break;
        case 3: std::snprintf(b, sizeof b, "%02d/%02d/%04d", m, d, y); break;
        case 4: std::snprintf(b, sizeof b, "%s %d, %d", month.c_str(), d, y); break;
        case 5: std::snprintf(b, sizeof b, "%s %d, %d", brief.c_str(), d, y); break;
        default: std::snprintf(b, sizeof b, "%02d/%02d/%02d", m, d, y % 100); break;
    }
    return b;
}
std::string formatTime(std::int64_t s, const std::string& name) {
    int h = int(s / 3600), m = int(s / 60 % 60), k = int(s % 60);
    char b[96];
    switch (nameIndex(name)) {
        case 7: std::snprintf(b, sizeof b, "%02d:%02d", h, m); break;
        case 8: std::snprintf(b, sizeof b, "%d hours %d minutes %d seconds", h, m, k); break;
        case 9: std::snprintf(b, sizeof b, "%d hours %d minutes", h, m); break;
        case 10: std::snprintf(b, sizeof b, "%d:%02d %s", h % 12 ? h % 12 : 12, m, h % 24 < 12 ? "AM" : "PM"); break;
        default: std::snprintf(b, sizeof b, "%02d:%02d:%02d", h, m, k); break;
    }
    return b;
}
std::string measure(double v, bool fractions, int divisions) {
    if (!fractions) return json::formatNumber(std::round(v * 1000) / 1000);
    int d = std::max(1, divisions);
    long long n = std::llround(std::fabs(v) * d), whole = n / d, part = n % d;
    std::string s = v < 0 && n ? "-" : "";
    if (!part) return s + std::to_string(whole);
    long long g = std::gcd(part, (long long)d);
    return s + (whole ? std::to_string(whole) + " " : "") + std::to_string(part / g) + "/" + std::to_string(d / g);
}

}  // namespace dr
