#include "ui/icon_button.hpp"

#include <windowsx.h>

namespace fc::ui {
namespace {

constexpr wchar_t kClassName[] = L"FileCrawler.IconButton";

void fillRounded(HDC dc, int width, int height, int radius, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_NULL, 0, 0);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, 0, 0, width + 1, height + 1, radius * 2, radius * 2);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void strokeRounded(HDC dc, int width, int height, int radius, int penWidth, COLORREF color)
{
    HPEN pen = CreatePen(PS_SOLID, penWidth, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    const int inset = penWidth / 2;
    RoundRect(dc, inset, inset, width - inset, height - inset, radius * 2, radius * 2);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

} // namespace

IconButton::~IconButton()
{
    if (hwnd_ != nullptr) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (font_ != nullptr) {
        DeleteObject(font_);
        font_ = nullptr;
    }
}

Result<void> IconButton::create(HWND parent, HINSTANCE instance, int id, wchar_t glyph, const wchar_t* name)
{
    static const ATOM atom = [instance] {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &IconButton::windowProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClassName;
        return RegisterClassExW(&wc);
    }();
    if (atom == 0) {
        return Fail(ErrorCode::IoError, L"RegisterClassExW failed for the icon button", GetLastError());
    }
    id_ = id;
    glyph_ = glyph;
    hwnd_ = CreateWindowExW(0, kClassName, name != nullptr ? name : L"", WS_CHILD | WS_TABSTOP | WS_VISIBLE, 0, 0, 0,
                            0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, this);
    if (hwnd_ == nullptr) {
        return Fail(ErrorCode::IoError, L"CreateWindowExW failed for the icon button", GetLastError());
    }
    return Ok();
}

void IconButton::setBounds(int x, int y, int size)
{
    if (hwnd_ != nullptr) {
        SetWindowPos(hwnd_, nullptr, x, y, size, size, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void IconButton::setTheme(const Theme& theme)
{
    theme_ = theme;
    refresh();
}

void IconButton::refresh()
{
    if (hwnd_ != nullptr) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void IconButton::setHot(bool hot)
{
    if (hot_ != hot) {
        hot_ = hot;
        refresh();
    }
}

void IconButton::setPressed(bool pressed)
{
    if (pressed_ != pressed) {
        pressed_ = pressed;
        refresh();
    }
}

void IconButton::click()
{
    HWND parent = GetParent(hwnd_);
    if (parent != nullptr) {
        SendMessageW(parent, WM_COMMAND, MAKEWPARAM(id_, BN_CLICKED), reinterpret_cast<LPARAM>(hwnd_));
    }
}

void IconButton::ensureFont(int dpi)
{
    if (font_ != nullptr && fontDpi_ == dpi) {
        return;
    }
    if (font_ != nullptr) {
        DeleteObject(font_);
    }
    const bool navigation = glyph_ == L'\xE700' || glyph_ == L'\xE72B' ||
                            glyph_ == L'\xE72A' || glyph_ == L'\xE74A';
    font_ = createIconFont(navigation ? MulDiv(dpi, 13, 16) : dpi);
    fontDpi_ = dpi;
}

void IconButton::paint()
{
    PAINTSTRUCT ps;
    HDC target = BeginPaint(hwnd_, &ps);
    RECT rc;
    GetClientRect(hwnd_, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width > 0 && height > 0) {
        const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
        const Metrics metrics = scaledMetrics(dpi);
        ensureFont(dpi);

        HDC dc = CreateCompatibleDC(target);
        HBITMAP bitmap = CreateCompatibleBitmap(target, width, height);
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);

        HBRUSH background = CreateSolidBrush(theme_.bg);
        FillRect(dc, &rc, background);
        DeleteObject(background);

        if (pressed_ || hot_) {
            const COLORREF pill = pressed_ ? blend(theme_.hover, theme_.accent, 25) : theme_.hover;
            fillRounded(dc, width, height, metrics.cornerRadius, pill);
        }
        if (focused_) {
            strokeRounded(dc, width, height, metrics.cornerRadius, metrics.focusRingWidth, theme_.accent);
        }

        const wchar_t text[2] = {glyph_, 0};
        HGDIOBJ oldFont = SelectObject(dc, font_);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, (hot_ || pressed_) ? theme_.accent : theme_.text);
        DrawTextW(dc, text, 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, oldFont);

        BitBlt(target, 0, 0, width, height, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(dc);
    }
    EndPaint(hwnd_, &ps);
}

LRESULT CALLBACK IconButton::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    IconButton* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<IconButton*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<IconButton*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    const LRESULT result = self->handleMessage(message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
    }
    return result;
}

LRESULT IconButton::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint();
        return 0;
    case WM_GETDLGCODE:
        return DLGC_BUTTON;
    case WM_MOUSEMOVE:
        if (!tracking_) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
            tracking_ = TrackMouseEvent(&track) != FALSE;
        }
        setHot(true);
        return 0;
    case WM_MOUSELEAVE:
        tracking_ = false;
        setHot(false);
        return 0;
    case WM_LBUTTONDOWN:
        SetCapture(hwnd_);
        setPressed(true);
        return 0;
    case WM_LBUTTONUP: {
        const bool wasPressed = pressed_;
        if (GetCapture() == hwnd_) {
            ReleaseCapture();
        }
        setPressed(false);
        RECT rc;
        GetClientRect(hwnd_, &rc);
        const POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (wasPressed && PtInRect(&rc, point)) {
            click();
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        setPressed(false);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_SPACE || wParam == VK_RETURN) {
            setPressed(true);
            return 0;
        }
        break;
    case WM_KEYUP:
        if (wParam == VK_SPACE || wParam == VK_RETURN) {
            const bool wasPressed = pressed_;
            setPressed(false);
            if (wasPressed) {
                click();
            }
            return 0;
        }
        break;
    case WM_SETFOCUS:
        focused_ = true;
        refresh();
        return 0;
    case WM_KILLFOCUS:
        focused_ = false;
        setPressed(false);
        return 0;
    case WM_ENABLE:
        refresh();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

} // namespace fc::ui
