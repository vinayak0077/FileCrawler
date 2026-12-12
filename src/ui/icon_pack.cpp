#include "ui/icon_pack.hpp"

#include <algorithm>
#ifdef NOMINMAX
using std::max; // gdiplus.h needs these two when windows.h min/max macros are off
using std::min;
#endif
#include <objidl.h>
#include <gdiplus.h>

#include <string>

#ifdef _MSC_VER
#pragma comment(lib, "gdiplus.lib")
#endif

namespace fc::ui {
namespace {

constexpr int kSizes[] = {16, 20, 24, 32, 48};

int pickSize(int pixels)
{
    for (const int size : kSizes) {
        if (size >= pixels) {
            return size;
        }
    }
    return 48;
}

// GDI+ starts on first use and shuts down at exit.
struct GdiplusSession {
    ULONG_PTR token = 0;
    GdiplusSession()
    {
        Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&token, &input, nullptr);
    }
    ~GdiplusSession()
    {
        if (token != 0) {
            Gdiplus::GdiplusShutdown(token);
        }
    }
};

// <exe folder>\assets\icons, or the same under up to four parent folders. Empty when not found.
const std::wstring& iconRoot()
{
    static const std::wstring root = [] {
        wchar_t buffer[MAX_PATH * 2];
        const DWORD length = GetModuleFileNameW(nullptr, buffer, ARRAYSIZE(buffer));
        if (length == 0 || length >= ARRAYSIZE(buffer)) {
            return std::wstring();
        }
        std::wstring dir(buffer, length);
        for (int i = 0; i < 5; ++i) {
            const size_t slash = dir.find_last_of(L'\\');
            if (slash == std::wstring::npos) {
                break;
            }
            dir.resize(slash);
            const std::wstring candidate = dir + L"\\assets\\icons";
            if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                return candidate;
            }
        }
        return std::wstring();
    }();
    return root;
}

} // namespace

HICON IconPack::load(const wchar_t* name, int pixelSize)
{
    const std::wstring& root = iconRoot();
    if (root.empty() || name == nullptr) {
        return nullptr;
    }
    static const GdiplusSession session;
    const std::wstring path = root + L"\\" + std::to_wstring(pickSize(pixelSize)) + L"\\" + name + L".png";
    Gdiplus::Bitmap bitmap(path.c_str());
    HICON icon = nullptr;
    if (bitmap.GetLastStatus() != Gdiplus::Ok || bitmap.GetHICON(&icon) != Gdiplus::Ok) {
        return nullptr;
    }
    return icon;
}

} // namespace fc::ui
