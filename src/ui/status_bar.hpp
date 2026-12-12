#pragma once

#include <windows.h>

#include "core/result.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

// Empty surface-colored strip. shortcut: header-only, move to status_bar.cpp when it gets content.
class StatusBar {
public:
    StatusBar() = default;
    StatusBar(const StatusBar&) = delete;
    StatusBar& operator=(const StatusBar&) = delete;

    Result<void> create(HWND parent, HINSTANCE instance)
    {
        static const ATOM classAtom = [instance] {
            WNDCLASSEXW windowClass{};
            windowClass.cbSize = sizeof(windowClass);
            windowClass.style = CS_HREDRAW | CS_VREDRAW;
            windowClass.lpfnWndProc = &StatusBar::windowProc;
            windowClass.hInstance = instance;
            windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            windowClass.lpszClassName = L"FileCrawler.StatusBar";
            return RegisterClassExW(&windowClass);
        }();
        if (classAtom == 0) {
            return Fail(ErrorCode::IoError, L"RegisterClassExW failed", GetLastError());
        }
        hwnd_ = CreateWindowExW(0, L"FileCrawler.StatusBar", L"", WS_CHILD | WS_VISIBLE,
                                0, 0, 0, 0, parent, nullptr, instance, this);
        if (hwnd_ == nullptr) {
            return Fail(ErrorCode::IoError, L"CreateWindowExW failed", GetLastError());
        }
        return Ok();
    }

    HWND handle() const { return hwnd_; }

    void setBounds(const RECT& bounds)
    {
        MoveWindow(hwnd_, bounds.left, bounds.top, bounds.right - bounds.left,
                   bounds.bottom - bounds.top, TRUE);
    }

    void setTheme(const Theme& theme)
    {
        theme_ = theme;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void setDpi(int) { InvalidateRect(hwnd_, nullptr, FALSE); }

    // Shows text in the status bar that is a child of parent. An empty string clears it.
    static void setMessage(HWND parent, const wchar_t* text)
    {
        if (const HWND bar = FindWindowExW(parent, nullptr, L"FileCrawler.StatusBar", nullptr)) {
            SetWindowTextW(bar, text);
            InvalidateRect(bar, nullptr, FALSE);
        }
    }

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        const auto* self = reinterpret_cast<const StatusBar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (message == WM_ERASEBKGND) {
            return 1;
        }
        if (message == WM_PAINT && self != nullptr) {
            self->paint(hwnd);
            return 0;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    void paint(HWND hwnd) const
    {
        PAINTSTRUCT ps{};
        const HDC target = BeginPaint(hwnd, &ps);
        RECT client{};
        GetClientRect(hwnd, &client);
        const HDC dc = CreateCompatibleDC(target);
        const HBITMAP bitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
        const HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        SetDCBrushColor(dc, theme_.surface);
        FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));

        const int dpi = static_cast<int>(GetDpiForWindow(hwnd));
        const auto makeFont = [dpi](const wchar_t* face) {
            return CreateFontW(-MulDiv(13, dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
        };
        HFONT font = makeFont(L"Segoe UI Variable Text");
        const HGDIOBJ oldFont = SelectObject(dc, font);
        wchar_t face[LF_FACESIZE]{};
        GetTextFaceW(dc, LF_FACESIZE, face);
        if (lstrcmpiW(face, L"Segoe UI Variable Text") != 0) {
            SelectObject(dc, oldFont);
            DeleteObject(font);
            font = makeFont(L"Segoe UI");
            SelectObject(dc, font);
        }

        wchar_t text[128]{};
        GetWindowTextW(hwnd, text, 128);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, theme_.textMuted);
        RECT area = client;
        area.left += MulDiv(8, dpi, 96);
        DrawTextW(dc, text, -1, &area, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

        BitBlt(target, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldFont);
        DeleteObject(font);
        SelectObject(dc, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(dc);
        EndPaint(hwnd, &ps);
    }

    HWND hwnd_ = nullptr;
    Theme theme_ = Theme::dark();
};

} // namespace fc::ui
