#include "ui/message_dialog.hpp"

#include <dwmapi.h>

#include <algorithm>
#include <cwchar>

#pragma comment(lib, "dwmapi.lib")

namespace fc::ui {
namespace {

constexpr DWORD kDwmImmersiveDarkMode = 20; // DWMWA_USE_IMMERSIVE_DARK_MODE
constexpr int kIconId = 100;
constexpr int kTextId = 101;

struct State {
    const std::wstring& text;
    const Theme& theme;
    bool warning;
    HFONT font = nullptr;
    HFONT iconFont = nullptr;
    HBRUSH background = nullptr;
};

HWND addChild(HWND dlg, const wchar_t* cls, const wchar_t* text, DWORD style, int id, const RECT& r, HFONT font)
{
    HWND child = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, r.left, r.top, r.right - r.left,
                                 r.bottom - r.top, dlg, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 GetModuleHandleW(nullptr), nullptr);
    if (child) {
        SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    return child;
}

void initDialog(HWND dlg, State& state)
{
    const int dpi = static_cast<int>(GetDpiForWindow(dlg));
    const auto px = [dpi](int v) { return MulDiv(v, dpi, 96); };
    state.font = createUiFont(dpi);
    state.iconFont = createIconFont(dpi);
    state.background = CreateSolidBrush(state.theme.surface);

    const BOOL dark = state.theme.isDark ? TRUE : FALSE;
    DwmSetWindowAttribute(dlg, kDwmImmersiveDarkMode, &dark, sizeof(dark));

    const int margin = px(24);
    const int iconWidth = px(32);
    const int textLeft = margin + iconWidth + px(12);
    const int textWidth = px(340);

    RECT measured{0, 0, textWidth, 0};
    HDC dc = GetDC(dlg);
    const HGDIOBJ oldFont = SelectObject(dc, state.font);
    DrawTextW(dc, state.text.c_str(), -1, &measured, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, oldFont);
    ReleaseDC(dlg, dc);
    const int textHeight = std::max<int>(measured.bottom, iconWidth);

    const int width = textLeft + textWidth + margin;
    const int buttonTop = margin + textHeight + px(20);
    const int height = buttonTop + px(32) + px(16);

    addChild(dlg, L"STATIC", state.warning ? L"" : L"", SS_CENTER, kIconId,
             {margin, margin, margin + iconWidth, margin + iconWidth}, state.iconFont);
    addChild(dlg, L"STATIC", state.text.c_str(), SS_LEFT | SS_NOPREFIX, kTextId,
             {textLeft, margin, textLeft + textWidth, margin + textHeight}, state.font);
    const HWND ok = addChild(dlg, L"BUTTON", L"OK", WS_TABSTOP | BS_OWNERDRAW, IDOK,
                             {width - margin - px(88), buttonTop, width - margin, buttonTop + px(32)}, state.font);

    RECT window{0, 0, width, height};
    AdjustWindowRectExForDpi(&window, static_cast<DWORD>(GetWindowLongW(dlg, GWL_STYLE)), FALSE,
                             static_cast<DWORD>(GetWindowLongW(dlg, GWL_EXSTYLE)), static_cast<UINT>(dpi));
    const int w = window.right - window.left;
    const int h = window.bottom - window.top;
    RECT area{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (HWND owner = GetWindow(dlg, GW_OWNER)) {
        GetWindowRect(owner, &area);
    }
    SetWindowPos(dlg, nullptr, (area.left + area.right - w) / 2, (area.top + area.bottom - h) / 2, w, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    SetFocus(ok);
}

void drawButton(const DRAWITEMSTRUCT& item, const State& state)
{
    const HDC dc = item.hDC;
    RECT r = item.rcItem;
    FillRect(dc, &r, state.background);
    const COLORREF fill = (item.itemState & ODS_SELECTED) != 0 ? state.theme.hover : state.theme.bg;
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, fill);
    // The accent outline doubles as the focus ring.
    SetDCPenColor(dc, (item.itemState & ODS_FOCUS) != 0 ? state.theme.accent : state.theme.border);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, 8, 8);
    SelectObject(dc, state.font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, state.theme.text);
    DrawTextW(dc, L"OK", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

INT_PTR CALLBACK dialogProc(HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_INITDIALOG) {
        SetWindowLongPtrW(dlg, DWLP_USER, lParam);
        initDialog(dlg, *reinterpret_cast<State*>(lParam));
        return FALSE; // focus is already set
    }
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(dlg, DWLP_USER));
    if (!state) {
        return FALSE;
    }
    switch (message) {
    case WM_CTLCOLORDLG:
        return reinterpret_cast<INT_PTR>(state->background);
    case WM_CTLCOLORSTATIC: {
        const HDC dc = reinterpret_cast<HDC>(wParam);
        const bool icon = GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == kIconId;
        const COLORREF mark = state->warning ? state->theme.danger : state->theme.accent;
        SetTextColor(dc, icon ? mark : state->theme.text);
        SetBkMode(dc, TRANSPARENT);
        return reinterpret_cast<INT_PTR>(state->background);
    }
    case WM_DRAWITEM:
        drawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam), *state);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
            EndDialog(dlg, 0);
            return TRUE;
        }
        return FALSE;
    default:
        return FALSE;
    }
}

} // namespace

void MessageDialog::show(HWND owner, const std::wstring& text, const Theme& theme, bool warning)
{
    State state{text, theme, warning};

    alignas(DWORD) unsigned char buffer[96] = {};
    auto* dialog = reinterpret_cast<DLGTEMPLATE*>(buffer);
    dialog->style = DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    dialog->cx = 10;
    dialog->cy = 10;
    // Layout after the header: menu (WORD), class (WORD), then the title.
    auto* title = reinterpret_cast<wchar_t*>(buffer + sizeof(DLGTEMPLATE) + 2 * sizeof(WORD));
    wcscpy_s(title, 16, L"FileCrawler");

    if (DialogBoxIndirectParamW(GetModuleHandleW(nullptr), dialog, owner, dialogProc,
                                reinterpret_cast<LPARAM>(&state)) == -1) {
        MessageBoxW(owner, text.c_str(), L"FileCrawler", MB_OK); // never lose a message
    }
    DeleteObject(state.font);
    DeleteObject(state.iconFont);
    DeleteObject(state.background);
}

} // namespace fc::ui
