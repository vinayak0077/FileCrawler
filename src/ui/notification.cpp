#include "ui/notification.hpp"

#include <commctrl.h>
#include <algorithm>

namespace fc::ui {

bool Notification::show(HWND host, const wchar_t* text, const Theme& theme, UINT durationMs, int bottomInset)
{
    if (!host || !text || !*text || GetWindowThreadProcessId(host, nullptr) != GetCurrentThreadId())
        return false;
    theme_ = theme;
    if (window_ && GetParent(window_) != host) dismiss();
    if (window_) {
        KillTimer(window_, expiry_);
        if (!SetWindowTextW(window_, text)) {
            dismiss();
            return false;
        }
    } else {
        window_ = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", text,
            WS_CHILD | SS_NOPREFIX | SS_LEFTNOWORDWRAP, 0, 0, 0, 0, host, nullptr,
            GetModuleHandleW(nullptr), nullptr);
        if (!window_) return false;
        if (!SetWindowSubclass(window_, proc, 1, reinterpret_cast<DWORD_PTR>(this))) {
            DestroyWindow(window_);
            window_ = nullptr;
            return false;
        }
    }
    // KillTimer does not remove a WM_TIMER already queued for the old message.
    if (++expiry_ == 0) ++expiry_;
    layout(bottomInset);
    if (!window_ || !SetTimer(window_, expiry_, std::clamp(durationMs, 1000u, 10000u), nullptr)) {
        dismiss();
        return false;
    }
    ShowWindow(window_, SW_SHOWNOACTIVATE);
    NotifyWinEvent(EVENT_SYSTEM_ALERT, window_, OBJID_CLIENT, CHILDID_SELF);
    return window_ != nullptr;
}

void Notification::layout(int bottomInset)
{
    if (!window_) return;
    HWND host = GetParent(window_);
    RECT r{};
    const int dpi = static_cast<int>(GetDpiForWindow(host));
    if (!dpi || !GetClientRect(host, &r)) {
        dismiss();
        return;
    }
    if (dpi != dpi_) {
        HFONT next = createUiFont(dpi);
        if (!next) {
            dismiss();
            return;
        }
        if (font_) DeleteObject(font_);
        font_ = next;
        dpi_ = dpi;
    }
    const auto m = scaledMetrics(dpi);
    r.bottom -= std::max(0, bottomInset);
    const int width = std::min<int>(r.right - 2 * m.padding, 44 * m.padding);
    const int height = m.buttonSize + m.padding;
    if (width < 4 * m.padding || r.bottom < height + 2 * m.padding ||
        !SetWindowPos(window_, HWND_TOP, r.right - width - m.padding, r.bottom - height - m.padding,
                      width, height, SWP_NOACTIVATE)) {
        dismiss();
        return;
    }
    InvalidateRect(window_, nullptr, FALSE);
}

void Notification::dismiss()
{
    if (window_) DestroyWindow(window_);
}

LRESULT CALLBACK Notification::proc(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
    auto& self = *reinterpret_cast<Notification*>(data);
    switch (msg) {
    case WM_TIMER:
        if (wp == self.expiry_) {
            self.dismiss();
            return 0;
        }
        break;
    case WM_NCDESTROY:
        KillTimer(w, self.expiry_);
        RemoveWindowSubclass(w, proc, id);
        self.window_ = nullptr;
        if (self.font_) DeleteObject(self.font_);
        self.font_ = nullptr;
        self.dpi_ = 0;
        break;
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(w, &ps);
        RECT r{};
        GetClientRect(w, &r);
        const auto& t = self.theme_;
        const auto m = scaledMetrics(self.dpi_);
        const auto brush = reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, t.surfaceRaised);
        FillRect(dc, &r, brush);
        SetDCBrushColor(dc, t.border);
        FrameRect(dc, &r, brush);
        RECT stripe{0, 0, m.accentBarWidth, r.bottom};
        SetDCBrushColor(dc, t.accent);
        FillRect(dc, &stripe, brush);
        InflateRect(&r, -2 * m.padding, 0);
        wchar_t text[512]{};
        GetWindowTextW(w, text, 512);
        const auto old = SelectObject(dc, self.font_);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, t.text);
        DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(dc, old);
        EndPaint(w, &ps);
        return 0;
    }
    }
    return DefSubclassProc(w, msg, wp, lp);
}

} // namespace fc::ui
