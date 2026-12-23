#pragma once

#include <windows.h>

#include <string_view>

namespace fc::ui {

struct Theme {
    // Legacy members, kept so existing callers still compile.
    COLORREF background; // same value as bg
    COLORREF text;
    COLORREF selection;
    COLORREF accent;
    COLORREF tabActive;   // surfaceRaised
    COLORREF tabInactive; // surface
    // Design Spec tokens.
    COLORREF bg;
    COLORREF surface;
    COLORREF surfaceRaised;
    COLORREF border;
    COLORREF textMuted;
    COLORREF hover;
    COLORREF selectionInactive;
    COLORREF danger;
    bool isDark;
    bool glass = false;

    static const Theme& light();
    static const Theme& dark();
    // Missing or unknown values give dark.
    static Theme fromSetting(std::wstring_view value);

    void applyToListView(HWND listView) const;
};

// Every pixel value of the Design Spec, scaled to one DPI.
struct Metrics {
    int dpi;
    int tabStripHeight, addressRowHeight, commandBarHeight, statusBarHeight;
    int sidebarWidth, previewWidth, searchBoxWidth;
    int cornerRadius, tabCornerRadius, padding, gap;
    int listRowHeight, listHeaderHeight, buttonSize, sidebarItemHeight, tabHeight;
    int fontPixelSize, iconPixelSize;
    int accentBarWidth, tabLineHeight, focusRingWidth;
};

void frostSurface(HDC dc,const RECT& r,const Theme& theme);
Metrics scaledMetrics(int dpi);
// The caller owns the returned font and must DeleteObject it.
HFONT createUiFont(int dpi);
HFONT createIconFont(int dpi);
// percentOfB is clamped to 0..100.
COLORREF blend(COLORREF a, COLORREF b, int percentOfB);

} // namespace fc::ui