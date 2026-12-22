// Windows: icudtl.dat is embedded as RCDATA "ICUDTL" and handed to ICU before the first text call.
#if defined(_WIN32)
#include <windows.h>
#include "third_party/externals/icu/source/common/unicode/udata.h"

namespace dr::render {
bool setIcuData(const void* data) {
    UErrorCode e = U_ZERO_ERROR;
    udata_setCommonData(data, &e);
    return U_SUCCESS(e);
}
void loadIcu() {
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&loadIcu), &m);
    HRSRC r = FindResourceW(m, L"ICUDTL", MAKEINTRESOURCEW(10));      // RT_RCDATA
    if (!r) return;
    if (HGLOBAL g = LoadResource(m, r)) setIcuData(LockResource(g));
}
}  // namespace dr::render
#endif
