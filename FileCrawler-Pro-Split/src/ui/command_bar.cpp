#include <cwctype>
#include "ui/command_bar.hpp"
#include "ui/icon_pack.hpp"
#include "core/new_items.hpp"

#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>
#include <iterator>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "msimg32.lib") // AlphaBlend

namespace fc::ui {
namespace {

constexpr wchar_t kClassName[] = L"FcCommandBar";
constexpr int kDeleteIndex = 5;
constexpr int kSortIndex = 6;
constexpr int kViewIndex = 7;
constexpr int kCrawlerIndex = 8;
constexpr UINT_PTR kClickTimer = 1;
constexpr int kCrawlerIconSize = 24; // at 96 DPI
constexpr UINT_PTR kFadeTimer = 2;
constexpr float kFadeMs = 300.0f;
constexpr int kDetailsView = 5;
// View menu ids of the Group by submenu, clear of the view ids 1..6.
constexpr UINT kGroupFirst = 11; // None, Name, Date modified, Type, Size
constexpr UINT kGroupLast = 15;
constexpr UINT kGroupAsc = 16;
constexpr UINT kGroupDesc = 17;
constexpr UINT kHiddenId = 21;
constexpr UINT kExtensionsId = 22;

struct ButtonDef {
    const wchar_t* glyph;
    const wchar_t* label;
};

// Sort uses E8CB, which is not in the spec's glyph list.
constexpr ButtonDef kButtons[] = {
    {L"\uE710", L"New"}, {L"\uE8C6", L"Cut"},    {L"\uE8C8", L"Copy"}, {L"\uE77F", L"Paste"},
    {L"\uE8AC", L"Rename"},     {L"\uE74D", L"Delete"}, {L"\uE8CB", L"Sort"},
    {L"\uE8A9", L"View"},
    {L"", L"Project Crawler"}, // drawn from the icon pack, never as text
};

// shortcut: ErrorCode{} is a placeholder because I have not seen core/error.hpp; swap in your Win32 failure code.
Error win32Error(const wchar_t* what)
{
    return Fail(ErrorCode{}, what, GetLastError());
}

void fillRound(HDC dc, const RECT& r, int radius, COLORREF color)
{
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, color);
    SetDCPenColor(dc, color);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius * 2, radius * 2);
}

void drawLabel(HDC dc, HFONT font, const wchar_t* text, RECT r, UINT align, COLORREF color)
{
    SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &r, align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

// Owner-draws every item, including submenu items; dwItemData indexes texts.
void makeOwnerDraw(HMENU menu, auto& texts)
{
    const int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; ++i) {
        wchar_t text[512]{};
        GetMenuStringW(menu, i, text, static_cast<int>(std::size(text)), MF_BYPOSITION);
        texts.emplace_back(text);

        MENUITEMINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_FTYPE | MIIM_SUBMENU;
        GetMenuItemInfoW(menu, i, TRUE, &info);
        const HMENU sub = info.hSubMenu;
        info.fMask = MIIM_FTYPE | MIIM_DATA;
        info.fType |= MFT_OWNERDRAW;
        info.dwItemData = static_cast<ULONG_PTR>(texts.size() - 1);
        SetMenuItemInfoW(menu, i, TRUE, &info);
        if (sub) {
            makeOwnerDraw(sub, texts);
        }
    }
}

} // namespace

CommandBar::~CommandBar()
{
    if (hwnd_) {
        DestroyWindow(hwnd_);
    }
    DeleteObject(uiFont_);
    DeleteObject(iconFont_);
    if (crawlerIcon_) {
        DestroyIcon(crawlerIcon_);
    }
    if (crawlerActiveIcon_) {
        DestroyIcon(crawlerActiveIcon_);
    }
}

Result<void> CommandBar::create(HWND parent, HINSTANCE instance)
{
    static_assert(std::size(kButtons) == kButtonCount);

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &CommandBar::windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return win32Error(L"RegisterClassExW failed for the command bar");
    }

    CreateWindowExW(0, kClassName, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS, 0, 0, 0, 0,
                    parent, nullptr, instance, this);
    if (!hwnd_) {
        return win32Error(L"CreateWindowExW failed for the command bar");
    }

    tooltip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd_, nullptr,
                               instance, nullptr);
    if (!tooltip_) {
        return win32Error(L"CreateWindowExW failed for the command bar tooltip");
    }
    for (int i = 0; i < kButtonCount; ++i) {
        TOOLINFOW ti{};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_SUBCLASS;
        ti.hwnd = hwnd_;
        ti.uId = static_cast<UINT_PTR>(i);
        ti.lpszText = const_cast<LPWSTR>(kButtons[i].label);
        SendMessageW(tooltip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
    }

    enabled_[kViewIndex] = true;
    enabled_[kCrawlerIndex] = true;
    setDpi(static_cast<int>(GetDpiForWindow(hwnd_)));
    return Ok();
}

void CommandBar::setBounds(const RECT& bounds)
{
    if (hwnd_) {
        SetWindowPos(hwnd_, nullptr, bounds.left, bounds.top, bounds.right - bounds.left,
                     bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void CommandBar::setTheme(const Theme& theme)
{
    theme_ = theme;
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void CommandBar::setDpi(int dpi)
{
    metrics_ = scaledMetrics(dpi);
    DeleteObject(uiFont_);
    DeleteObject(iconFont_);
    uiFont_ = createUiFont(dpi);
    iconFont_ = createIconFont(dpi);
    loadCrawlerIcons(dpi);
    layoutButtons();
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void CommandBar::setEnabled(Command command, bool enabled)
{
    const int index = static_cast<int>(command);
    enabled_[index] = enabled;
    invalidateButton(index);
}

void CommandBar::setCrawlerBusy(bool busy)
{
    crawlerBusy_ = busy;
    startFade();
}

void CommandBar::startFade()
{
    if (hwnd_) {
        fadeTick_ = GetTickCount64();
        SetTimer(hwnd_, kFadeTimer, USER_TIMER_MINIMUM, nullptr);
    }
}

// Moves toward teal or grey by the time that really passed, so late timer ticks do not slow it down.
void CommandBar::stepFade()
{
    const float target = crawlerBusy_ || crawlerClickPending_ ? 1.0f : 0.0f;
    const ULONGLONG now = GetTickCount64();
    BOOL animate = TRUE; // false when the user has turned animations off in Windows
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
    const float step = animate ? static_cast<float>(now - fadeTick_) / kFadeMs : 1.0f;
    fadeTick_ = now;
    fade_ = target > fade_ ? std::min(fade_ + step, target) : std::max(fade_ - step, target);
    if (fade_ == target) {
        KillTimer(hwnd_, kFadeTimer);
    }
    invalidateButton(kCrawlerIndex);
}

// Draws the grey logo, then lays the teal one over it at the current opacity.
void CommandBar::drawCrawlerIcon(HDC dc, const RECT& button) const
{
    const int size = MulDiv(kCrawlerIconSize, metrics_.dpi, 96);
    const int x = (button.left + button.right - size) / 2;
    const int y = (button.top + button.bottom - size) / 2;

    HDC teal = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, size, size);
    HGDIOBJ oldBitmap = SelectObject(teal, bitmap);
    BitBlt(teal, 0, 0, size, size, dc, x, y, SRCCOPY); // the bare background, before the grey logo
    DrawIconEx(teal, 0, 0, crawlerActiveIcon_, size, size, 0, nullptr, DI_NORMAL);
    DrawIconEx(dc, x, y, crawlerIcon_, size, size, 0, nullptr, DI_NORMAL);
    const BLENDFUNCTION blendFunction{AC_SRC_OVER, 0, static_cast<BYTE>(fade_ * 255.0f), 0};
    AlphaBlend(dc, x, y, size, size, teal, 0, 0, size, size, blendFunction);
    SelectObject(teal, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(teal);
}

void CommandBar::loadCrawlerIcons(int dpi)
{
    if (crawlerIcon_) {
        DestroyIcon(crawlerIcon_);
    }
    if (crawlerActiveIcon_) {
        DestroyIcon(crawlerActiveIcon_);
    }
    const int size = MulDiv(kCrawlerIconSize, dpi, 96);
    crawlerIcon_ = IconPack::load(L"project_crawler", size);
    crawlerActiveIcon_ = IconPack::load(L"project_crawler_active", size);
}

void CommandBar::setSortSpec(fc::SortSpec spec)
{
    sortSpec_ = spec;
}

LRESULT CALLBACK CommandBar::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE) {
        auto* created = static_cast<CommandBar*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        created->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(created));
    }
    auto* self = reinterpret_cast<CommandBar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self ? self->handleMessage(message, wParam, lParam) : DefWindowProcW(hwnd, message, wParam, lParam);
}

LRESULT CommandBar::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    const POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_ENTERIDLE: // sent as soon as an open menu has painted itself
        if (wParam == MSGF_MENU) {
            paintMenuFrame(reinterpret_cast<HWND>(lParam));
        }
        return 0;
    case WM_MENUCHAR: {
        const auto menu = reinterpret_cast<HMENU>(lParam);
        const int count = GetMenuItemCount(menu);
        int match = -1, matches = 0;
        for (int i = 0; i < count; ++i) {
            MENUITEMINFOW info{sizeof(info)};
            info.fMask = MIIM_DATA | MIIM_STATE | MIIM_FTYPE;
            if (!GetMenuItemInfoW(menu, i, TRUE, &info) || info.dwItemData >= menuText_.size() ||
                (info.fState & MFS_DISABLED) || (info.fType & MFT_SEPARATOR)) continue;
            const auto& text = menuText_[info.dwItemData];
            if (text.empty() || std::towupper(text[0]) != std::towupper(LOWORD(wParam))) continue;
            if (match < 0) match = i;
            ++matches;
        }
        return MAKELRESULT(match, matches == 1 ? MNC_EXECUTE : matches ? MNC_SELECT : MNC_IGNORE);
    }
    case WM_MEASUREITEM:
        measureMenuItem(*reinterpret_cast<MEASUREITEMSTRUCT*>(lParam));
        return TRUE;
    case WM_DRAWITEM:
        drawMenuItem(*reinterpret_cast<DRAWITEMSTRUCT*>(lParam));
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd_, &ps);
        RECT client;
        GetClientRect(hwnd_, &client);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
        HGDIOBJ oldBitmap = SelectObject(mem, bitmap);
        paint(mem);
        const RECT& p = ps.rcPaint;
        BitBlt(dc, p.left, p.top, p.right - p.left, p.bottom - p.top, mem, p.left, p.top, SRCCOPY);
        SelectObject(mem, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(mem);
        EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_SIZE:
        layoutButtons();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd_;
        TrackMouseEvent(&tme);
        setHot(hitTest(pt));
        return 0;
    }
    case WM_MOUSELEAVE:
        setHot(-1);
        return 0;
    case WM_LBUTTONDOWN: {
        const int index = hitTest(pt);
        if (index >= 0 && enabled_[index]) {
            pressed_ = index;
            SetCapture(hwnd_);
            invalidateButton(index);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        const int index = pressed_;
        if (index >= 0) {
            pressed_ = -1; // before ReleaseCapture, which sends WM_CAPTURECHANGED
            ReleaseCapture();
            invalidateButton(index);
            if (hitTest(pt) == index) {
                activate(index);
            }
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        invalidateButton(pressed_);
        pressed_ = -1;
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            POINT cursor;
            GetCursorPos(&cursor);
            ScreenToClient(hwnd_, &cursor);
            const int index = hitTest(cursor);
            SetCursor(LoadCursorW(nullptr, index >= 0 && enabled_[index] ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_TIMER:
        if (wParam == kFadeTimer) {
            stepFade();
            return 0;
        }
        if (wParam == kClickTimer) { // no second click came
            KillTimer(hwnd_, kClickTimer);
            crawlerClickPending_ = false;
            if (onCrawlerClick) {
                onCrawlerClick();
            }
            startFade();
            return 0;
        }
        break;
    case WM_GETDLGCODE:
        return DLGC_WANTALLKEYS;
    case WM_KEYDOWN:
        if (wParam == VK_TAB) {
            const bool back = GetKeyState(VK_SHIFT) < 0;
            if (!moveFocus(back ? -1 : 1)) {
                HWND next = GetNextDlgTabItem(GetParent(hwnd_), hwnd_, back);
                if (next && next != hwnd_) {
                    SetFocus(next);
                }
            }
            return 0;
        }
        if ((wParam == VK_SPACE || wParam == VK_RETURN) && !(lParam & (1 << 30))) { // ignore auto-repeat
            activate(focused_);
            return 0;
        }
        break;
    case WM_SETFOCUS: {
        const bool back = GetKeyState(VK_SHIFT) < 0;
        focused_ = back ? kButtonCount : -1;
        if (!moveFocus(back ? -1 : 1)) {
            focused_ = 0;
        }
        invalidateButton(focused_);
        return 0;
    }
    case WM_KILLFOCUS:
        invalidateButton(focused_);
        return 0;
    case WM_NCDESTROY: {
        HWND hwnd = hwnd_;
        hwnd_ = nullptr;
        tooltip_ = nullptr; // owned by hwnd_, already destroyed
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

void CommandBar::layoutButtons()
{
    if (!hwnd_) {
        return;
    }
    RECT client;
    GetClientRect(hwnd_, &client);
    const Metrics& m = metrics_;
    iconsOnly_ = client.right - client.left < MulDiv(850, m.dpi, 96);

    HDC dc = GetDC(hwnd_);
    HGDIOBJ oldFont = SelectObject(dc, uiFont_);
    const int top = (client.bottom - m.buttonSize) / 2;
    int x = m.padding;
    for (int i = 0; i < kButtonCount; ++i) {
        if (i == 1 || i == kSortIndex) {
            dividerX_[i == 1 ? 0 : 1] = x + m.gap;
            x += m.gap * 3 + m.focusRingWidth;
        }
        int width = m.buttonSize;
        if (!iconsOnly_ && i != kCrawlerIndex) {
            SIZE text{};
            GetTextExtentPoint32W(dc, kButtons[i].label, lstrlenW(kButtons[i].label), &text);
            width = m.padding * 3 + m.iconPixelSize + text.cx;
        }
        if (i == 0 && !iconsOnly_) width += m.padding * 2;
        if (i == kCrawlerIndex) { // pinned to the right edge when there is room
            x = std::max(x, static_cast<int>(client.right) - m.padding - width);
        }
        rects_[i] = {x, top, x + width, top + m.buttonSize};
        x += width + m.gap;

        TOOLINFOW ti{};
        ti.cbSize = sizeof(ti);
        ti.hwnd = hwnd_;
        ti.uId = static_cast<UINT_PTR>(i);
        ti.rect = iconsOnly_ || i == kCrawlerIndex ? rects_[i] : RECT{}; // labelled buttons need no tooltip
        SendMessageW(tooltip_, TTM_NEWTOOLRECTW, 0, reinterpret_cast<LPARAM>(&ti));
    }
    SelectObject(dc, oldFont);
    ReleaseDC(hwnd_, dc);
    SendMessageW(tooltip_, TTM_ACTIVATE, TRUE, 0); // the logo has no label, so tooltips stay on
}

void CommandBar::paint(HDC dc) const
{
    const Metrics& m = metrics_;
    RECT client;
    GetClientRect(hwnd_, &client);
    auto* dcBrush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, theme_.surface);
    if(theme_.glass) frostSurface(dc,client,theme_);
    else FillRect(dc, &client, dcBrush);
    SetBkMode(dc, TRANSPARENT);

    SetDCBrushColor(dc, theme_.border);
    for (int x : dividerX_) {
        const RECT line{x, client.top + m.padding, x + m.focusRingWidth, client.bottom - m.padding};
        FillRect(dc, &line, dcBrush);
    }

    const COLORREF muted = blend(theme_.textMuted, theme_.surface, 40);
    const COLORREF pressedFill =
        theme_.isDark ? blend(theme_.hover, theme_.bg, 50) : blend(theme_.hover, theme_.border, 60);
    const bool hasFocus = GetFocus() == hwnd_;
    for (int i = 0; i < kButtonCount; ++i) {
        const RECT& r = rects_[i];
        const bool enabled = enabled_[i];
        const bool hot = enabled && i == hot_;
        if (hot) {
            fillRound(dc, r, m.cornerRadius, i == pressed_ ? pressedFill : theme_.hover);
        }

        const bool danger = hot && i == kDeleteIndex;
        const COLORREF iconColor = !enabled ? muted : danger ? theme_.danger : theme_.accent;
        const COLORREF textColor = !enabled ? muted : danger ? theme_.danger : theme_.text;
        if (i == kCrawlerIndex) {
            drawCrawlerIcon(dc, r);
        } else if (iconsOnly_) {
            drawLabel(dc, iconFont_, kButtons[i].glyph, r, DT_CENTER, iconColor);
        } else {
            const int iconRight = r.left + m.padding + m.iconPixelSize;
            drawLabel(dc, iconFont_, kButtons[i].glyph, {r.left + m.padding, r.top, iconRight, r.bottom}, DT_CENTER,
                      iconColor);
            drawLabel(dc, uiFont_, kButtons[i].label, {iconRight + m.padding, r.top, r.right, r.bottom}, DT_LEFT,
                      textColor);
        }

        if (i == 0 && !iconsOnly_) {
            const LONG cx = r.right - m.padding - m.gap;
            const LONG cy = (r.top + r.bottom) / 2;
            const LONG half = MulDiv(3, m.dpi, 96);
            const POINT arrow[] = {{cx - half, cy - half / 2}, {cx, cy + half / 2},
                                   {cx + half, cy - half / 2}};
            const auto old = SelectObject(dc, GetStockObject(DC_PEN));
            SetDCPenColor(dc, enabled ? theme_.textMuted : muted);
            Polyline(dc, arrow, 3);
            SelectObject(dc, old);
        }

        if (hasFocus && i == focused_) {
            HPEN ring = CreatePen(PS_INSIDEFRAME, m.focusRingWidth, theme_.accent);
            HGDIOBJ oldPen = SelectObject(dc, ring);
            SelectObject(dc, GetStockObject(NULL_BRUSH));
            RoundRect(dc, r.left, r.top, r.right, r.bottom, m.cornerRadius * 2, m.cornerRadius * 2);
            SelectObject(dc, oldPen);
            DeleteObject(ring);
        }
    }
}

int CommandBar::hitTest(POINT point) const
{
    for (int i = 0; i < kButtonCount; ++i) {
        if (PtInRect(&rects_[i], point)) {
            return i;
        }
    }
    return -1;
}

void CommandBar::invalidateButton(int index) const
{
    if (hwnd_ && index >= 0 && index < kButtonCount) {
        InvalidateRect(hwnd_, &rects_[index], FALSE);
    }
}

void CommandBar::setHot(int index)
{
    if (index != hot_) {
        invalidateButton(hot_);
        hot_ = index;
        invalidateButton(index);
    }
}

bool CommandBar::moveFocus(int step)
{
    for (int i = focused_ + step; i >= 0 && i < kButtonCount; i += step) {
        if (enabled_[i]) {
            invalidateButton(focused_);
            focused_ = i;
            invalidateButton(i);
            return true;
        }
    }
    return false;
}

void CommandBar::activate(int index)
{
    if (index < 0 || index >= kButtonCount || !enabled_[index]) {
        return;
    }
    if (index == kSortIndex) {
        showSortMenu();
    } else if (index == kViewIndex) {
        showViewMenu();
    } else if (index == kCrawlerIndex) {
        if (!crawlerClickPending_) {
            crawlerClickPending_ = true;
            startFade(); // react at once, before the double-click wait ends
            SetTimer(hwnd_, kClickTimer, GetDoubleClickTime(), nullptr);
        } else {
            KillTimer(hwnd_, kClickTimer);
            crawlerClickPending_ = false;
            startFade();
            if (onCrawlerDoubleClick) {
                onCrawlerDoubleClick();
            }
        }
    } else if (onCommand) {
        onCommand(static_cast<Command>(index));
    }
}

void CommandBar::appendSortItems(HMENU menu, UINT base) const
{
    AppendMenuW(menu, MF_STRING, base + 1, L"Name");
    AppendMenuW(menu, MF_STRING, base + 2, L"Size");
    AppendMenuW(menu, MF_STRING, base + 3, L"Modified");
    AppendMenuW(menu, MF_STRING, base + 4, L"Type");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, base + 5, L"Ascending");
    AppendMenuW(menu, MF_STRING, base + 6, L"Descending");
    CheckMenuRadioItem(menu, base + 1, base + 4, base + 1 + static_cast<UINT>(sortSpec_.column), MF_BYCOMMAND);
    CheckMenuRadioItem(menu, base + 5, base + 6, base + 5 + static_cast<UINT>(sortSpec_.direction), MF_BYCOMMAND);
}

void CommandBar::applySort(int choice)
{
    if (choice < 1 || choice > 6) {
        return;
    }
    if (choice <= 4) {
        sortSpec_.column = static_cast<fc::SortColumn>(choice - 1);
    } else {
        sortSpec_.direction = static_cast<fc::SortDirection>(choice - 5);
    }
    if (onSort) {
        onSort(sortSpec_);
    }
}

void CommandBar::appendViewItems(HMENU menu, UINT base) const
{
    // Menu ids are base + 1 + ViewMode value.
    constexpr const wchar_t* kViews[] = {
        L"Extra large icons\tCtrl+Shift+1", L"Large icons\tCtrl+Shift+2",
        L"Medium icons\tCtrl+Shift+3",      L"Small icons\tCtrl+Shift+4",
        L"List\tCtrl+Shift+5",              L"Details\tCtrl+Shift+6",
    };
    for (UINT i = 0; i < std::size(kViews); ++i) {
        AppendMenuW(menu, MF_STRING, base + 1 + i, kViews[i]);
    }
    CheckMenuRadioItem(menu, base + 1, base + static_cast<UINT>(std::size(kViews)),
                       base + 1 + static_cast<UINT>(viewMode_), MF_BYCOMMAND);
}

void CommandBar::applyView(int choice)
{
    if (choice >= 1 && choice <= 6 && onView) {
        onView(choice - 1);
    }
}

HMENU CommandBar::makeNewMenu()
{
    HMENU root = CreatePopupMenu();
    if (!root) return nullptr;
    HMENU section = root;
    std::wstring_view previous;
    int id = new_items::first;
    for (const auto& item : new_items::items) {
        const std::wstring_view group(item.group);
        if (group != previous) {
            if (previous.empty() || group.empty() || item.starter)
                AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
            section = root;
            if (!group.empty()) {
                section = CreatePopupMenu();
                if (!section || !AppendMenuW(root, MF_POPUP, reinterpret_cast<UINT_PTR>(section), item.group)) {
                    if (section) DestroyMenu(section);
                    DestroyMenu(root);
                    return nullptr;
                }
            }
            previous = group;
        }
        AppendMenuW(section, MF_STRING, static_cast<UINT_PTR>(id++), item.label);
    }
    return root;
}

int CommandBar::showNewMenu()
{
    const auto menu = makeNewMenu();
    return menu ? trackMenu(menu, 0) : 0;
}

void CommandBar::showSortMenu()
{
    HMENU menu = CreatePopupMenu();
    appendSortItems(menu, 0);
    applySort(trackMenu(menu, kSortIndex));
}

void CommandBar::showViewMenu()
{
    HMENU menu = CreatePopupMenu();
    appendViewItems(menu, 0);
    appendGroupMenu(menu);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (showHidden_ ? MF_CHECKED : 0u), kHiddenId, L"Hidden items");
    AppendMenuW(menu, MF_STRING | (showExtensions_ ? MF_CHECKED : 0u), kExtensionsId, L"File name extensions");
    const int id = trackMenu(menu, kViewIndex);
    applyView(id); // ignores the group and toggle ids
    applyGroup(id);
    applyShow(id);
}

void CommandBar::appendGroupMenu(HMENU menu) const
{
    HMENU sub = CreatePopupMenu();
    if (!sub) {
        return;
    }
    constexpr const wchar_t* kGroups[] = {L"None", L"Name", L"Date modified", L"Type", L"Size"};
    for (UINT i = 0; i < std::size(kGroups); ++i) {
        AppendMenuW(sub, MF_STRING, kGroupFirst + i, kGroups[i]);
    }
    CheckMenuRadioItem(sub, kGroupFirst, kGroupLast, kGroupFirst + static_cast<UINT>(groupBy_), MF_BYCOMMAND);
    AppendMenuW(sub, MF_SEPARATOR, 0, nullptr);
    const UINT order = groupBy_ == 0 ? MF_GRAYED : 0u; // no order without groups
    AppendMenuW(sub, MF_STRING | order, kGroupAsc, L"Ascending");
    AppendMenuW(sub, MF_STRING | order, kGroupDesc, L"Descending");
    CheckMenuRadioItem(sub, kGroupAsc, kGroupDesc, kGroupAsc + static_cast<UINT>(groupDirection_), MF_BYCOMMAND);

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    const UINT enabled = viewMode_ == kDetailsView ? 0u : MF_GRAYED;
    if (!AppendMenuW(menu, MF_POPUP | enabled, reinterpret_cast<UINT_PTR>(sub), L"Group by")) {
        DestroyMenu(sub); // not owned by the parent menu
    }
}

void CommandBar::applyGroup(int id)
{
    const UINT choice = static_cast<UINT>(id);
    if (choice < kGroupFirst || choice > kGroupDesc || !onGroup) {
        return;
    }
    if (choice <= kGroupLast) {
        onGroup(static_cast<int>(choice - kGroupFirst), groupDirection_);
    } else {
        onGroup(groupBy_, static_cast<int>(choice - kGroupAsc));
    }
}

void CommandBar::applyShow(int id)
{
    if (onShowOptions && id == static_cast<int>(kHiddenId)) {
        onShowOptions(!showHidden_, showExtensions_);
    } else if (onShowOptions && id == static_cast<int>(kExtensionsId)) {
        onShowOptions(showHidden_, !showExtensions_);
    }
}

int CommandBar::trackMenu(HMENU menu, int button)
{
    POINT at{rects_[button].left, rects_[button].bottom};
    ClientToScreen(hwnd_, &at);
    return showMenu(menu, at);
}

int CommandBar::showMenu(HMENU menu, POINT at)
{
    menuText_.clear();
    makeOwnerDraw(menu, menuText_);

    HBRUSH background = CreateSolidBrush(theme_.surface);
    MENUINFO menuInfo{};
    menuInfo.cbSize = sizeof(menuInfo);
    menuInfo.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
    menuInfo.hbrBack = background;
    SetMenuInfo(menu, &menuInfo);

    MONITORINFO mi{sizeof(mi)};
    if (GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &mi)) {
        at.x = std::clamp(at.x, mi.rcWork.left, mi.rcWork.right - 1);
        at.y = std::clamp(at.y, mi.rcWork.top, mi.rcWork.bottom - 1);
    }
    const int id = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_WORKAREA | TPM_NOANIMATION,
                                    at.x, at.y, hwnd_, nullptr);
    DestroyMenu(menu);
    DeleteObject(background);
    return id;
}

void CommandBar::measureMenuItem(MEASUREITEMSTRUCT& item) const
{
    if (item.CtlType != ODT_MENU || item.itemData >= menuText_.size()) {
        return;
    }
    const Metrics& m = metrics_;
    const std::wstring& text = menuText_[item.itemData];
    if (text.empty()) { // separator
        item.itemWidth = 0;
        item.itemHeight = m.padding;
        return;
    }
    HDC dc = GetDC(hwnd_);
    HGDIOBJ oldFont = SelectObject(dc, uiFont_);
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size);
    SelectObject(dc, oldFont);
    ReleaseDC(hwnd_, dc);
    item.itemWidth = size.cx + m.padding * (text.find(L'\t') == text.npos ? 6 : 9); // dot column, gap before the shortcut, right edge
    item.itemHeight = m.listRowHeight;
}

void CommandBar::drawMenuItem(const DRAWITEMSTRUCT& item) const
{
    if (item.CtlType != ODT_MENU || item.itemData >= menuText_.size()) {
        return;
    }
    const Metrics& m = metrics_;
    const std::wstring& text = menuText_[item.itemData];
    const HDC dc = item.hDC;
    const RECT r = item.rcItem;
    const int saved = SaveDC(dc);
    auto* dcBrush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, theme_.surface);
    FillRect(dc, &r, dcBrush);
    SetBkMode(dc, TRANSPARENT);

    if (text.empty()) {
        const int y = (r.top + r.bottom) / 2;
        const RECT line{r.left + m.padding, y, r.right - m.padding, y + m.focusRingWidth};
        SetDCBrushColor(dc, theme_.border);
        FillRect(dc, &line, dcBrush);
    } else {
        const bool disabled = (item.itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;
        const COLORREF muted = blend(theme_.textMuted, theme_.surface, 40);
        if ((item.itemState & ODS_SELECTED) && !disabled) {
            const RECT pill{r.left + m.gap, r.top, r.right - m.gap, r.bottom};
            fillRound(dc, pill, m.cornerRadius, theme_.hover);
        }
        if (item.itemState & ODS_CHECKED) {
            const int x = r.left + m.padding * 2;
            const int y = (r.top + r.bottom) / 2;
            SelectObject(dc, GetStockObject(DC_BRUSH));
            SelectObject(dc, GetStockObject(DC_PEN));
            SetDCBrushColor(dc, theme_.accent);
            SetDCPenColor(dc, theme_.accent);
            Ellipse(dc, x - m.accentBarWidth, y - m.accentBarWidth, x + m.accentBarWidth, y + m.accentBarWidth);
        }
        const size_t tab = text.find(L'\t');
        const RECT area{r.left + m.padding * 4, r.top, r.right - m.padding * 2, r.bottom};
        drawLabel(dc, uiFont_, text.substr(0, tab).c_str(), area, DT_LEFT, disabled ? muted : theme_.text);
        if (tab != std::wstring::npos) {
            drawLabel(dc, uiFont_, text.c_str() + tab + 1, area, DT_RIGHT, disabled ? muted : theme_.textMuted);
        }
    }
    RestoreDC(dc, saved);
}

// Windows draws a light frame around the popup, so paint the theme's border over it.
void CommandBar::paintMenuFrame(HWND popup) const
{
    RECT frame{};
    RECT client{};
    if (!GetWindowRect(popup, &frame) || !GetClientRect(popup, &client)) {
        return;
    }
    const int width = (frame.right - frame.left - client.right) / 2;
    OffsetRect(&frame, -frame.left, -frame.top);
    const HDC dc = GetWindowDC(popup);
    auto* dcBrush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    for (int i = 0; i < width; ++i) {
        SetDCBrushColor(dc, i == 0 ? theme_.border : theme_.surface);
        FrameRect(dc, &frame, dcBrush);
        InflateRect(&frame, -1, -1);
    }
    ReleaseDC(popup, dc);
}

} // namespace fc::ui
