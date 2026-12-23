#include "ui/theme.hpp"

#include <commctrl.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>

namespace fc::ui {

namespace {

constexpr int kDesignDpi = 96;

constexpr COLORREF hex(unsigned rgb)
{
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

bool equalsIgnoreCase(std::wstring_view a, std::wstring_view b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) {
            return false;
        }
    }
    return true;
}

int CALLBACK foundProc(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found)
{
    *reinterpret_cast<bool*>(found) = true;
    return 0; // one match is enough, stop enumerating
}

bool fontInstalled(const wchar_t* face)
{
    LOGFONTW query{};
    query.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(query.lfFaceName, face);
    bool found = false;
    if (HDC dc = GetDC(nullptr)) {
        EnumFontFamiliesExW(dc, &query, &foundProc, reinterpret_cast<LPARAM>(&found), 0);
        ReleaseDC(nullptr, dc);
    }
    return found;
}

HFONT makeFont(const wchar_t* face, int pixels)
{
    LOGFONTW font{};
    font.lfHeight = -pixels;
    font.lfWeight = FW_NORMAL;
    font.lfCharSet = DEFAULT_CHARSET;
    font.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(font.lfFaceName, face);
    return CreateFontIndirectW(&font);
}

} // namespace

const Theme& Theme::light()
{
    static const Theme theme{
        .background = hex(0xFFFFFF), .text = hex(0x1A1F29), .selection = hex(0xD5EFEC),
        .accent = hex(0x0D9488), .tabActive = hex(0xEBEEF3), .tabInactive = hex(0xF4F6F9),
        .bg = hex(0xFFFFFF), .surface = hex(0xF4F6F9), .surfaceRaised = hex(0xEBEEF3),
        .border = hex(0xDDE2EA), .textMuted = hex(0x5B6575), .hover = hex(0xEDF0F5),
        .selectionInactive = hex(0xE6E9EE), .danger = hex(0xDC2626), .isDark = false};
    return theme;
}

const Theme& Theme::dark()
{
    static const Theme theme{
        .background = hex(0x0A0A0C), .text = hex(0xE8E8EC), .selection = hex(0x0F3235),
        .accent = hex(0x14B8A6), .tabActive = hex(0x1A1A1F), .tabInactive = hex(0x111114),
        .bg = hex(0x0A0A0C), .surface = hex(0x111114), .surfaceRaised = hex(0x1A1A1F),
        .border = hex(0x26262C), .textMuted = hex(0x8F8F99), .hover = hex(0x1C1C21),
        .selectionInactive = hex(0x1F1F24), .danger = hex(0xEF4444), .isDark = true};
    return theme;
}

Theme Theme::fromSetting(std::wstring_view value)
{
    return equalsIgnoreCase(value, L"light") ? light() : dark();
}

void Theme::applyToListView(HWND listView) const
{
    ListView_SetBkColor(listView, bg);
    ListView_SetTextColor(listView, text);
    ListView_SetTextBkColor(listView, bg);
    InvalidateRect(listView, nullptr, TRUE);
}

Metrics scaledMetrics(int dpi)
{
    if (dpi <= 0) {
        dpi = kDesignDpi;
    }
    const auto s = [dpi](int value) { return MulDiv(value, dpi, kDesignDpi); };
    return Metrics{.dpi = dpi,
                   .tabStripHeight = s(36), .addressRowHeight = s(40),
                   .commandBarHeight = s(40), .statusBarHeight = s(24),
                   .sidebarWidth = s(220), .previewWidth = s(300), .searchBoxWidth = s(240),
                   .cornerRadius = s(6), .tabCornerRadius = s(8), .padding = s(8), .gap = s(4),
                   .listRowHeight = s(30), .listHeaderHeight = s(32), .buttonSize = s(32),
                   .sidebarItemHeight = s(32), .tabHeight = s(30),
                   .fontPixelSize = s(13), .iconPixelSize = s(16),
                   .accentBarWidth = s(3), .tabLineHeight = s(2), .focusRingWidth = s(1)};
}

HFONT createUiFont(int dpi)
{
    static const bool hasVariable = fontInstalled(L"Segoe UI Variable Text");
    return makeFont(hasVariable ? L"Segoe UI Variable Text" : L"Segoe UI",
                    scaledMetrics(dpi).fontPixelSize);
}

HFONT createIconFont(int dpi)
{
    static const bool hasFluent = fontInstalled(L"Segoe Fluent Icons");
    return makeFont(hasFluent ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets",
                    scaledMetrics(dpi).iconPixelSize);
}

COLORREF blend(COLORREF a, COLORREF b, int percentOfB)
{
    const int p = std::clamp(percentOfB, 0, 100);
    const auto mix = [p](int x, int y) { return (x * (100 - p) + y * p + 50) / 100; };
    return RGB(mix(GetRValue(a), GetRValue(b)), mix(GetGValue(a), GetGValue(b)),
               mix(GetBValue(a), GetBValue(b)));
}

} // namespace fc::ui
namespace fc::ui {
// A tinted edge and a soft wash behind opaque child controls. DWM supplies
// the window material separately on systems with backdrop support.
void frostSurface(HDC dc,const RECT& r,const Theme& theme) {
    const int saved=SaveDC(dc);
    auto brush=static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    const COLORREF top=blend(blend(theme.surface,theme.accent,7),theme.text,theme.isDark?5:2);
    const COLORREF bottom=blend(theme.surface,theme.accent,2);
    const int height=r.bottom-r.top;
    for(int i=0;i<32;++i) {
        RECT band{r.left,r.top+i*height/32,r.right,r.top+(i+1)*height/32};
        SetDCBrushColor(dc,blend(top,bottom,100*i/31));
        FillRect(dc,&band,brush);
    }
    SetDCBrushColor(dc,blend(top,theme.text,12));
    FrameRect(dc,&r,brush);
    RestoreDC(dc,saved);
}
}
