#include "ui/form.hpp"
#include "ui/message_dialog.hpp"
#include <algorithm>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")

namespace fc::ui {
Form::~Form() { if (font_) DeleteObject(font_); }

int Form::run(HWND owner, LPCWSTR title, int width, int height, int initial)
{
    width_ = width;
    height_ = height;
    title_ = title;
    initial_ = initial;
    struct alignas(DWORD) Template { DLGTEMPLATE header; WORD menu, cls, caption; } t{};
    t.header.style = DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    t.header.cx = t.header.cy = 10;
    const auto result = DialogBoxIndirectParamW(GetModuleHandleW(nullptr), &t.header, owner, proc,
                                                  reinterpret_cast<LPARAM>(this));
    if (result < 0) MessageDialog::show(owner, L"Cannot open this dialog.", theme, true);
    return static_cast<int>(result);
}

HWND Form::add(LPCWSTR cls, LPCWSTR text, int id, int x, int y, int w, int h, DWORD style)
{
    auto child = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 1, 1, dlg,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!child) throw 1;
    if (theme.isDark) SetWindowTheme(child, L"DarkMode_Explorer", nullptr);
    children_.push_back({child,x,y,w,h});
    return child;
}

void Form::button(LPCWSTR text, int id, int x, int y, int w, bool primary)
{
    add(L"BUTTON", text, id, x, y, w, 30, WS_TABSTOP | (primary ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON));
}

std::wstring Form::read(int id) const
{
    HWND field = GetDlgItem(dlg, id);
    int size = GetWindowTextLengthW(field);
    std::wstring out(static_cast<size_t>(size) + 1, L'\0');
    out.resize(GetWindowTextW(field, out.data(), size + 1));
    return out;
}

void Form::layout(int dpi, const RECT* target)
{
    auto px = [dpi](int x) { return MulDiv(x, dpi, 96); };
    HFONT next = createUiFont(dpi);
    if (!next) { EndDialog(dlg, -1); return; }
    RECT frame{0,0,px(width_),px(height_)};
    AdjustWindowRectExForDpi(&frame, GetWindowLongW(dlg, GWL_STYLE), FALSE, GetWindowLongW(dlg, GWL_EXSTYLE), dpi);
    const int w = frame.right - frame.left, h = frame.bottom - frame.top;
    RECT anchor{};
    HWND host = GetWindow(dlg, GW_OWNER);
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(target ? MonitorFromRect(target, MONITOR_DEFAULTTONEAREST) :
                    MonitorFromWindow(host, MONITOR_DEFAULTTONEAREST), &mi);
    const auto& work = mi.rcWork;
    if (!GetWindowRect(host, &anchor)) anchor = work;
    int x = target ? target->left : (anchor.left + anchor.right - w) / 2;
    int y = target ? target->top : (anchor.top + anchor.bottom - h) / 2;
    SetWindowPos(dlg, nullptr, std::clamp<int>(x, work.left, std::max(work.left, work.right - w)),
        std::clamp<int>(y, work.top, std::max(work.top, work.bottom - h)), w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    for (const auto& c : children_) {
        SendMessageW(c.hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(next), FALSE);
        MoveWindow(c.hwnd, px(c.x), px(c.y), px(c.w), px(c.h), TRUE);
    }
    if (font_) DeleteObject(font_);
    font_ = next;
}

INT_PTR CALLBACK Form::proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    auto* self = reinterpret_cast<Form*>(GetWindowLongPtrW(w, DWLP_USER));
    if (m == WM_INITDIALOG) {
        self = reinterpret_cast<Form*>(lp);
        SetWindowLongPtrW(w, DWLP_USER, lp);
        self->dlg = w;
        SetWindowTextW(w, self->title_);
        const BOOL dark = self->theme.isDark;
        DwmSetWindowAttribute(w, 20, &dark, sizeof(dark));
        try { self->build(); } catch (...) { EndDialog(w, -1); return TRUE; }
        self->layout(GetDpiForWindow(w), nullptr);
        SendMessageW(w, DM_SETDEFID, self->initial_ == IDCANCEL ? IDCANCEL : IDOK, 0);
        SetFocus(GetDlgItem(w, self->initial_));
        return FALSE;
    }
    if (!self) return FALSE;
    switch (m) {
    case WM_CTLCOLORDLG: case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN: case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wp);
        auto color = m == WM_CTLCOLOREDIT || m == WM_CTLCOLORLISTBOX ? self->theme.bg : self->theme.surface;
        SetTextColor(dc, self->theme.text);
        SetBkColor(dc, color);
        SetDCBrushColor(dc, color);
        return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
    case WM_NOTIFY: {
        auto* nm = reinterpret_cast<NMHDR*>(lp);
        if (nm->code != NM_CUSTOMDRAW) break;
        wchar_t cls[16]{};
        GetClassNameW(nm->hwndFrom, cls, 16);
        if (_wcsicmp(cls, L"Button")) break;
        const auto style = GetWindowLongW(nm->hwndFrom, GWL_STYLE) & BS_TYPEMASK;
        if (style != BS_PUSHBUTTON && style != BS_DEFPUSHBUTTON) break;
        auto* draw = reinterpret_cast<NMCUSTOMDRAW*>(lp);
        if (draw->dwDrawStage != CDDS_PREPAINT) break;
        HDC dc = draw->hdc;
        const int saved = SaveDC(dc);
        const auto& theme = self->theme;
        const auto metrics = scaledMetrics(GetDpiForWindow(w));
        const RECT r = draw->rc;
        auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, theme.surface);
        FillRect(dc, &r, brush);
        SelectObject(dc, brush);
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, GetFocus() == nm->hwndFrom ? theme.accent : theme.border);
        SetDCBrushColor(dc, draw->uItemState & CDIS_SELECTED ? theme.selection :
                            draw->uItemState & CDIS_HOT ? theme.hover : theme.bg);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, 2 * metrics.cornerRadius, 2 * metrics.cornerRadius);
        if (self->font_) SelectObject(dc, self->font_);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, draw->uItemState & CDIS_DISABLED ? theme.textMuted : theme.text);
        wchar_t label[64]{};
        GetWindowTextW(nm->hwndFrom, label, 64);
        RECT text = r;
        DrawTextW(dc, label, -1, &text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        RestoreDC(dc, saved);
        SetWindowLongPtrW(w, DWLP_MSGRESULT, CDRF_SKIPDEFAULT);
        return TRUE;
    }
    case WM_DPICHANGED: self->layout(HIWORD(wp), reinterpret_cast<RECT*>(lp)); return TRUE;
    case WM_CLOSE: EndDialog(w, IDCANCEL); return TRUE;
    case WM_DESTROY: self->closing(); return FALSE;
    case WM_COMMAND: if (LOWORD(wp) == IDCANCEL) { EndDialog(w, IDCANCEL); return TRUE; } break;
    }
    try { return self->event(m, wp, lp); }
    catch (...) { EndDialog(w, -1); return TRUE; }
}
} // namespace fc::ui
