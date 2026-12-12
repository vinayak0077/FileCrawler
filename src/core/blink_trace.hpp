// TEMPORARY: timestamps to OutputDebugString (read with DebugView or the VS Output window). Delete after diagnosing.
#pragma once
#include <windows.h>
#include <cwchar>

namespace fc::blink {
inline void log(const wchar_t* what, long long a = 0, long long b = 0, long long c = 0)
{
    static const double perMs = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart / 1000.0; }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    wchar_t line[192];
    swprintf(line, 192, L"[blink %10.3f ms] %ls  %lld %lld %lld\n", now.QuadPart / perMs, what, a, b, c);
    OutputDebugStringW(line);
}
} // namespace fc::blink
