#include "ui/progress_dialog.hpp"

#include <commctrl.h>

namespace fc::ui {

namespace {

constexpr wchar_t kClassName[] = L"FileCrawler.ProgressDialog";
constexpr int kCancelId = 1;
constexpr UINT_PTR kShowTimerId = 1;
constexpr UINT kShowDelayMs = 300;
constexpr int kClientWidth = 360;
constexpr int kClientHeight = 96;
constexpr int kBaseDpi = 96;

} // namespace

ProgressDialog::~ProgressDialog()
{
    if (hwnd_ != nullptr) {
        DestroyWindow(hwnd_);
    }
}

Result<void> ProgressDialog::create(HWND owner, HINSTANCE instance)
{
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&controls);

    static const ATOM classAtom = [instance] {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &ProgressDialog::windowProc;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_BTNFACE + 1));
        windowClass.lpszClassName = kClassName;
        return RegisterClassExW(&windowClass);
    }();
    if (classAtom == 0) {
        return Fail(ErrorCode::IoError, L"RegisterClassExW failed", GetLastError());
    }

    const int dpi = static_cast<int>(GetDpiForWindow(owner));
    constexpr DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT frame{0, 0, MulDiv(kClientWidth, dpi, kBaseDpi), MulDiv(kClientHeight, dpi, kBaseDpi)};
    AdjustWindowRectExForDpi(&frame, style, FALSE, 0, static_cast<UINT>(dpi));
    CreateWindowExW(0, kClassName, L"FileCrawler", style, 0, 0, frame.right - frame.left,
                    frame.bottom - frame.top, owner, nullptr, instance, this);
    if (hwnd_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the progress dialog failed", GetLastError());
    }

    const auto px = [dpi](int value) { return MulDiv(value, dpi, kBaseDpi); };
    label_ = CreateWindowExW(0, WC_STATICW, L"", WS_CHILD | WS_VISIBLE | SS_LEFT, px(16), px(12),
                             px(328), px(20), hwnd_, nullptr, instance, nullptr);
    bar_ = CreateWindowExW(0, PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE | PBS_SMOOTH, px(16),
                           px(38), px(328), px(18), hwnd_, nullptr, instance, nullptr);
    cancel_ = CreateWindowExW(0, WC_BUTTONW, L"Cancel",
                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, px(260), px(64),
                              px(84), px(24), hwnd_,
                              reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCancelId)), instance,
                              nullptr);
    if (label_ == nullptr || bar_ == nullptr || cancel_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the progress controls failed", GetLastError());
    }

    const HWND controlsToStyle[] = {label_, bar_, cancel_};
    for (const HWND control : controlsToStyle) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),
                     TRUE);
    }
    SendMessageW(bar_, PBM_SETRANGE32, 0, 100);
    return Ok();
}

void ProgressDialog::show(const std::wstring& text)
{
    SetWindowTextW(label_, text.c_str());
    SendMessageW(bar_, PBM_SETPOS, 0, 0);
    EnableWindow(cancel_, TRUE);

    RECT owner{};
    RECT self{};
    GetWindowRect(GetWindow(hwnd_, GW_OWNER), &owner);
    GetWindowRect(hwnd_, &self);
    const int x = owner.left + ((owner.right - owner.left) - (self.right - self.left)) / 2;
    const int y = owner.top + ((owner.bottom - owner.top) - (self.bottom - self.top)) / 2;
    SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    SetTimer(hwnd_, kShowTimerId, kShowDelayMs, nullptr);
}

void ProgressDialog::setPercent(unsigned percent)
{
    SendMessageW(bar_, PBM_SETPOS, percent, 0);
}

void ProgressDialog::hide()
{
    KillTimer(hwnd_, kShowTimerId);
    ShowWindow(hwnd_, SW_HIDE);
}

void ProgressDialog::requestCancel()
{
    EnableWindow(cancel_, FALSE);
    if (onCancel) {
        onCancel();
    }
}

LRESULT CALLBACK ProgressDialog::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    ProgressDialog* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<ProgressDialog*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<ProgressDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    return self->handleMessage(message, wParam, lParam);
}

LRESULT ProgressDialog::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == kCancelId) {
            requestCancel();
            return 0;
        }
        break;
    case WM_CLOSE:
        requestCancel();
        return 0;
    case WM_TIMER:
        if (wParam == kShowTimerId) {
            KillTimer(hwnd_, kShowTimerId);
            ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
            return 0;
        }
        break;
    default:
        break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

} // namespace fc::ui
