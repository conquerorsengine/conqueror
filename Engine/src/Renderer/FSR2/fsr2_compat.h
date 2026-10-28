#pragma once
// AMD FidelityFX FSR 2 SDK (External/FidelityFX-FSR2) GCC / Clang compatibility: the SDK uses the MSVC-specific wcscpy_s and
// _countof. Added with -include to the SDK sources only (Engine/CMakeLists.txt).
#include <cstddef>
#include <cstring>
#include <cwchar>

#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif

// On Windows (MSVC, MinGW sec_api) wcscpy_s already exists
#if !defined(_WIN32)
template <size_t N>
inline int wcscpy_s(wchar_t (&dst)[N], const wchar_t* src)
{
    std::wcsncpy(dst, src, N - 1);
    dst[N - 1] = 0;
    return 0;
}

inline int wcscpy_s(wchar_t* dst, size_t n, const wchar_t* src)
{
    std::wcsncpy(dst, src, n - 1);
    dst[n - 1] = 0;
    return 0;
}
#endif
