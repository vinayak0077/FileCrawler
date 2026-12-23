#include "ui/icon_pack.hpp"

#include <algorithm>
#ifdef NOMINMAX
using std::max; // gdiplus.h needs these two when windows.h min/max macros are off
using std::min;
#endif
#include <objidl.h>
#include <gdiplus.h>

#include <string>
#include <string_view>

#ifdef _MSC_VER
#pragma comment(lib, "gdiplus.lib")
#endif

namespace fc::ui {
namespace {

constexpr int kSizes[] = {16, 20, 24, 25, 28, 30, 32, 36, 40, 48, 60, 64, 72, 80, 84, 96, 120, 128, 144, 160, 168, 192, 224, 240, 256};

int pickSize(int pixels)
{
    for (const int size : kSizes) {
        if (size >= pixels) {
            return size;
        }
    }
    return 256;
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
    // ProjectCrawler uses the original grey/teal art and command-bar scaling.
    const std::wstring_view key(name);
    if (key == L"project_crawler" || key == L"project_crawler_active") {
        int nativeSize = 48;
        for (int px : {16, 20, 24, 32, 48}) {
            if (px >= pixelSize) {
                nativeSize = px;
                break;
            }
        }
        const std::wstring originalPath = root + L"\\" + std::to_wstring(nativeSize) + L"\\" + name + L".png";
        Gdiplus::Bitmap original(originalPath.c_str());
        HICON result = nullptr;
        if (original.GetLastStatus() != Gdiplus::Ok || original.GetHICON(&result) != Gdiplus::Ok)
            return nullptr;
        return result;
    }
    if (pixelSize <= 0) return nullptr;
    const int preferred = pickSize(pixelSize);
    // Read one native image per slot. Older or partial packs can fall back to 128/48.
    const int candidates[] = {preferred, 128, 48};
    for (int i = 0; i < 3; ++i) {
        const int size = candidates[i];
        if (i && size == preferred) continue;
        const std::wstring path = root + L"\\" + std::to_wstring(size) + L"\\" + name + L".png";
        Gdiplus::Bitmap bitmap(path.c_str());
        if (bitmap.GetLastStatus() != Gdiplus::Ok) continue;
        HICON icon = nullptr;
        if (pixelSize != size && pixelSize <= 512) {
            Gdiplus::Bitmap scaled(pixelSize, pixelSize, PixelFormat32bppPARGB);
            if (scaled.GetLastStatus() == Gdiplus::Ok) {
                bool drawn = false;
                {
                    Gdiplus::Graphics g(&scaled);
                    g.Clear(Gdiplus::Color(0, 0, 0, 0));
                    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                    drawn = g.DrawImage(&bitmap, 0, 0, pixelSize, pixelSize) == Gdiplus::Ok;
                }
                if (drawn && scaled.GetHICON(&icon) == Gdiplus::Ok && icon) return icon;
            }
        }
        if (bitmap.GetHICON(&icon) == Gdiplus::Ok && icon) return icon;
    }
    return nullptr;
}

} // namespace fc::ui
