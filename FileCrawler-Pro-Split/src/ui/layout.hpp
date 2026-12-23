#pragma once

#include <windows.h>

#include <algorithm>

namespace fc::ui {

struct Layout {
    RECT tabStripRect;
    RECT addressRowRect;
    RECT addressBarRect; // inside addressRowRect
    RECT searchBoxRect;  // inside addressRowRect
    RECT commandBarRect;
    RECT sidebarRect;
    RECT listRect;
    RECT previewRect;    // zero width when hidden
    RECT statusBarRect;
};

inline constexpr int kTabStripHeight = 36;
inline constexpr int kAddressRowHeight = 40;
inline constexpr int kCommandBarHeight = 40;
inline constexpr int kStatusBarHeight = 24;
inline constexpr int kSidebarWidth = 220;
inline constexpr int kRailWidth = 48;
inline constexpr int kRailInset = 6;
inline constexpr int kPreviewWidth = 300;
inline constexpr int kSearchBoxWidth = 240;
inline constexpr int kNavButtonSize = 32;
inline constexpr int kNavButtonCount = 4; // sidebar, back, forward, up
inline constexpr int kPadding = 8;
inline constexpr int kGap = 4;
inline constexpr int kLineWidth = 1; // border line left uncovered between regions
inline constexpr int kBaseDpi = 96;

// Pure: no window calls, so it can be unit tested.
inline Layout computeLayout(RECT client, bool previewVisible, int dpi, bool compact = false)
{
    if (dpi <= 0) {
        dpi = kBaseDpi;
    }
    const auto scale = [dpi](int value) -> LONG { return (value * dpi + kBaseDpi / 2) / kBaseDpi; };
    const LONG line = scale(kLineWidth);
    const LONG pad = scale(kPadding);

    LONG y = client.top;
    const auto takeRow = [&](int height) {
        const LONG top = std::min(y, client.bottom);
        const LONG bottom = std::min(top + scale(height), client.bottom);
        y = bottom + line;
        return RECT{client.left, top, client.right, bottom};
    };

    Layout layout{};
    layout.tabStripRect = takeRow(kTabStripHeight);
    layout.addressRowRect = takeRow(kAddressRowHeight);
    layout.commandBarRect = takeRow(kCommandBarHeight);

    const LONG bodyTop = std::min(y, client.bottom);
    const LONG statusTop = std::max(client.bottom - scale(kStatusBarHeight), bodyTop);
    const LONG bodyBottom = std::max(statusTop - line, bodyTop);
    layout.statusBarRect = {client.left, statusTop, client.right, client.bottom};

    const LONG inset = compact ? scale(kRailInset) : 0;
    const LONG sidebarRight = std::min(client.left + scale(compact ? kRailWidth + 2 * kRailInset : kSidebarWidth),
                                       client.right);
    const LONG listLeft = std::min(sidebarRight + line, client.right);
    const LONG previewLeft = previewVisible
        ? std::max(client.right - scale(kPreviewWidth), listLeft)
        : client.right;
    const LONG listRight = previewVisible ? std::max(previewLeft - line, listLeft) : client.right;
    const LONG sideLeft = std::min(client.left + inset, sidebarRight);
    const LONG sideTop = std::min(bodyTop + inset, bodyBottom);
    layout.sidebarRect = {sideLeft, sideTop, std::max(sideLeft, sidebarRight - inset),
                          std::max(sideTop, bodyBottom - inset)};
    layout.listRect = {listLeft, bodyTop, listRight, bodyBottom};
    layout.previewRect = {previewLeft, bodyTop, client.right, bodyBottom};

    const RECT& row = layout.addressRowRect;
    const LONG boxTop = std::min(row.top + scale(kGap), row.bottom);
    const LONG boxBottom = std::min(boxTop + scale(kNavButtonSize), row.bottom);
    const LONG navWidth = scale(kPadding + kNavButtonCount * kNavButtonSize + (kNavButtonCount - 1) * kGap);
    const LONG addressLeft = std::min(row.left + navWidth + pad, row.right);
    const LONG rightEdge = std::max(row.right - pad, addressLeft);
    const LONG searchWidth = std::min(scale(kSearchBoxWidth), (rightEdge - addressLeft) / 2);
    const LONG searchLeft = rightEdge - searchWidth;
    layout.addressBarRect = {addressLeft, boxTop, std::max(searchLeft - pad, addressLeft), boxBottom};
    layout.searchBoxRect = {searchLeft, boxTop, rightEdge, boxBottom};
    return layout;
}

} // namespace fc::ui
