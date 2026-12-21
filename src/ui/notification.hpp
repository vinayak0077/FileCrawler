#pragma once

#include "ui/theme.hpp"

namespace fc::ui {

// Keep one per host on its UI thread. A new message replaces the previous one.
// Call layout on host resize/DPI changes. Destruction of either side cancels expiry.
class Notification {
public:
    Notification() = default;
    ~Notification() { dismiss(); }
    Notification(const Notification&) = delete;
    Notification& operator=(const Notification&) = delete;

    bool show(HWND host, const wchar_t* text, const Theme& theme, UINT durationMs = 4000, int bottomInset = 0);
    void layout(int bottomInset = 0);
    void setTheme(const Theme& theme)
    {
        theme_ = theme;
        if (window_) InvalidateRect(window_, nullptr, FALSE);
    }
    void dismiss();
    HWND handle() const { return window_; }

private:
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    HWND window_{};
    UINT_PTR expiry_{};
    HFONT font_{};
    int dpi_{};
    Theme theme_ = Theme::dark();
};

} // namespace fc::ui
