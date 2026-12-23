#include "ui/search_box.hpp"

#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>
#include <vector>

namespace fc::ui {
namespace {
constexpr UINT_PTR kSubclassId = 1;
constexpr wchar_t kFrameClass[] = L"FcSearchPill";
constexpr wchar_t kPlaceholder[] = L"Search this folder";
constexpr wchar_t kSearchGlyph[] = L"\uE721";
constexpr wchar_t kCloseGlyph[] = L"\uE711";

// Paints into a memory DC the size of rc (client rect at 0,0), blits on destruction.
class Buffered {
public:
    Buffered(HDC target, const RECT& rc) : target_(target), rc_(rc) {
        dc_ = CreateCompatibleDC(target);
        bmp_ = CreateCompatibleBitmap(target, rc.right, rc.bottom);
        old_ = SelectObject(dc_, bmp_);
    }
    ~Buffered() {
        BitBlt(target_, 0, 0, rc_.right, rc_.bottom, dc_, 0, 0, SRCCOPY);
        SelectObject(dc_, old_);
        DeleteObject(bmp_);
        DeleteDC(dc_);
    }
    Buffered(const Buffered&) = delete;
    Buffered& operator=(const Buffered&) = delete;
    HDC dc() const { return dc_; }

private:
    HDC target_;
    RECT rc_;
    HDC dc_;
    HBITMAP bmp_;
    HGDIOBJ old_;
};

void fillRect(HDC dc, const RECT& rc, COLORREF color) {
    SetBkColor(dc, color);
    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &rc, nullptr, 0, nullptr);
}

void roundRect(HDC dc, const RECT& rc, COLORREF fill, COLORREF line, int lineWidth, int radius) {
    HPEN pen = CreatePen(PS_INSIDEFRAME, lineWidth, line);
    HBRUSH brush = CreateSolidBrush(fill);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius * 2, radius * 2);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void drawText(HDC dc, HFONT font, const wchar_t* s, RECT rc, COLORREF color, UINT flags) {
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, s, -1, &rc, flags | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, old);
}
}  // namespace

SearchBox::~SearchBox() {
    if (hwnd_ != nullptr && IsWindow(hwnd_)) {
        RemoveWindowSubclass(hwnd_, &SearchBox::subclassProc, kSubclassId);
    }
    if (font_ != nullptr) DeleteObject(font_);
    if (iconFont_ != nullptr) DeleteObject(iconFont_);
    if (brush_ != nullptr) DeleteObject(brush_);
}

Result<void> SearchBox::create(HWND parent, HINSTANCE instance) {
    static const ATOM atom = [instance] {
        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = &SearchBox::frameProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kFrameClass;
        return RegisterClassExW(&wc);
    }();
    if (atom == 0) {
        return Fail(ErrorCode::IoError, L"Could not register the search box.", GetLastError());
    }
    // CONTROLPARENT lets Tab reach the inner EDIT through IsDialogMessage.
    frame_ = CreateWindowExW(WS_EX_CONTROLPARENT, kFrameClass, L"",
                             WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 0, 0, parent, nullptr,
                             instance, this);
    if (frame_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Could not create the search box.", GetLastError());
    }
    hwnd_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                            0, 0, 0, 0, frame_, nullptr, instance, nullptr);
    if (hwnd_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Could not create the search box.", GetLastError());
    }
    if (!SetWindowSubclass(hwnd_, &SearchBox::subclassProc, kSubclassId,
                           reinterpret_cast<DWORD_PTR>(this))) {
        return Fail(ErrorCode::IoError, L"Could not subclass the search box.");
    }
    SendMessageW(hwnd_, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(kPlaceholder));
    dpi_ = static_cast<int>(GetDpiForWindow(parent));
    if (dpi_ <= 0) dpi_ = 96;
    applyStyle();
    return Ok();
}

void SearchBox::setBounds(const RECT& rect) {
    if (frame_ == nullptr) {
        return;
    }
    SetWindowPos(frame_, nullptr, rect.left, rect.top, rect.right - rect.left,
                 rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

void SearchBox::setTheme(const Theme& theme) {
    theme_ = theme;
    applyStyle();
}

void SearchBox::setDpi(int dpi) {
    dpi_ = dpi;
    applyStyle();
}

std::wstring SearchBox::text() const {
    if (hwnd_ == nullptr) {
        return {};
    }
    const int length = GetWindowTextLengthW(hwnd_);
    if (length <= 0) {
        return {};
    }
    std::vector<wchar_t> buffer(static_cast<size_t>(length) + 1);
    const int copied = GetWindowTextW(hwnd_, buffer.data(), length + 1);
    return std::wstring(buffer.data(), static_cast<size_t>(copied));
}

void SearchBox::stopTimer() {
    if (timer_) KillTimer(frame_, timer_);
    timer_ = 0;
}

void SearchBox::changed() {
    stopTimer();
    if (clearing_ || composing_) return;
    if (onChanged) onChanged();
    if (!GetWindowTextLengthW(hwnd_)) {
        if (onLive) onLive({});
    } else if (onLive) {
        timer_ = SetTimer(frame_, ++sequence_, 160, nullptr);
        if (!timer_) onLive(text());
    }
}

void SearchBox::clear() {
    stopTimer();
    if (hwnd_ != nullptr && GetWindowTextLengthW(hwnd_)) {
        clearing_ = true;
        SetWindowTextW(hwnd_, L"");
        clearing_ = false;
    }
}

bool SearchBox::closeVisible() const {
    return hwnd_ != nullptr && GetWindowTextLengthW(hwnd_) > 0;
}

void SearchBox::setHot(bool hot) {
    if (hot_ == hot) return;
    hot_ = hot;
    InvalidateRect(frame_, &closeRect_, FALSE);
}

void SearchBox::applyStyle() {
    if (hwnd_ == nullptr) return;  // create() calls this again once the windows exist
    m_ = scaledMetrics(dpi_);
    if (font_ != nullptr) DeleteObject(font_);
    if (iconFont_ != nullptr) DeleteObject(iconFont_);
    if (brush_ != nullptr) DeleteObject(brush_);
    font_ = createUiFont(dpi_);
    iconFont_ = createIconFont(dpi_);
    brush_ = CreateSolidBrush(theme_.surfaceRaised);
    SendMessageW(hwnd_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    SendMessageW(hwnd_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    layout();
    InvalidateRect(frame_, nullptr, FALSE);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void SearchBox::layout() {
    if (hwnd_ == nullptr || font_ == nullptr) return;
    RECT rc;
    GetClientRect(frame_, &rc);
    const int h = rc.bottom;
    const int closeSize = std::max(0, h - 2 * m_.gap);
    closeRect_ = {rc.right - m_.gap - closeSize, m_.gap, rc.right - m_.gap, m_.gap + closeSize};
    searchRect_ = {m_.padding, 0, m_.padding + m_.iconPixelSize, h};

    HDC dc = GetDC(hwnd_);
    HGDIOBJ old = SelectObject(dc, font_);
    TEXTMETRICW tm{};
    GetTextMetricsW(dc, &tm);
    SelectObject(dc, old);
    ReleaseDC(hwnd_, dc);

    const int left = searchRect_.right + 2 * m_.gap;
    const int editH = std::min<int>(tm.tmHeight, h);
    SetWindowPos(hwnd_, nullptr, left, (h - editH) / 2, std::max<int>(0, closeRect_.left - m_.gap - left),
                 editH, SWP_NOZORDER | SWP_NOACTIVATE);
}

void SearchBox::paintFrame() {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(frame_, &ps);
    RECT rc;
    GetClientRect(frame_, &rc);
    {
        Buffered buf(dc, rc);
        HDC m = buf.dc();
        const bool focused = GetFocus() == hwnd_;
        fillRect(m, rc, theme_.surface);  // corners show the row behind the pill
        roundRect(m, rc, theme_.surfaceRaised, focused ? theme_.accent : theme_.border,
                  m_.focusRingWidth, m_.cornerRadius);
        drawText(m, iconFont_, kSearchGlyph, searchRect_, focused ? theme_.accent : theme_.textMuted,
                 DT_CENTER);
        if (closeVisible()) {
            if (hot_) {
                const COLORREF c = pressed_ ? theme_.border : theme_.hover;
                roundRect(m, closeRect_, c, c, 1, m_.cornerRadius);
            }
            drawText(m, iconFont_, kCloseGlyph, closeRect_, hot_ ? theme_.text : theme_.textMuted,
                     DT_CENTER);
        }
    }
    EndPaint(frame_, &ps);
}

// Replaces the system cue banner so the placeholder can use textMuted.
void SearchBox::paintPlaceholder() {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd_, &ps);
    RECT rc;
    GetClientRect(hwnd_, &rc);
    {
        Buffered buf(dc, rc);
        fillRect(buf.dc(), rc, theme_.surfaceRaised);
        drawText(buf.dc(), font_, kPlaceholder, rc, theme_.textMuted, DT_LEFT | DT_END_ELLIPSIS);
    }
    EndPaint(hwnd_, &ps);
}

LRESULT CALLBACK SearchBox::frameProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* created = static_cast<SearchBox*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        created->frame_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(created));
    }
    auto* self = reinterpret_cast<SearchBox*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    if (message == WM_NCDESTROY) {
        self->frame_ = nullptr;
        self->hwnd_ = nullptr;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    return self->onFrameMessage(message, wParam, lParam);
}

LRESULT SearchBox::onFrameMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paintFrame();
            return 0;
        case WM_SIZE:
            layout();
            InvalidateRect(frame_, nullptr, FALSE);
            return 0;
        case WM_CTLCOLOREDIT: {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, theme_.text);
            SetBkColor(dc, theme_.surfaceRaised);
            return reinterpret_cast<LRESULT>(brush_);
        }
        case WM_TIMER:
            if (timer_ && wParam == timer_) {
                stopTimer();
                if (!composing_ && onLive) onLive(text());
            }
            return 0;
        case WM_COMMAND:
            if (HIWORD(wParam) == EN_CHANGE && reinterpret_cast<HWND>(lParam) == hwnd_) {
                changed();
                if (!closeVisible()) hot_ = false;
                InvalidateRect(frame_, &closeRect_, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE: {
            if (!tracking_) {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, frame_, 0};
                tracking_ = TrackMouseEvent(&track) != FALSE;
            }
            const POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            setHot(closeVisible() && PtInRect(&closeRect_, pt));
            return 0;
        }
        case WM_MOUSELEAVE:
            tracking_ = false;
            setHot(false);
            return 0;
        case WM_LBUTTONDOWN:
            if (hot_) {
                pressed_ = true;
                SetCapture(frame_);
                InvalidateRect(frame_, &closeRect_, FALSE);
            } else {
                SetFocus(hwnd_);
            }
            return 0;
        case WM_LBUTTONUP:
            if (pressed_) {
                const bool inside = hot_;
                pressed_ = false;
                ReleaseCapture();
                InvalidateRect(frame_, &closeRect_, FALSE);
                if (inside) {
                    clear();
                    if (onLive) onLive({});
                    SetFocus(hwnd_);
                }
            }
            return 0;
        case WM_CAPTURECHANGED:
            pressed_ = false;
            InvalidateRect(frame_, &closeRect_, FALSE);
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT && hot_ && closeVisible()) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(frame_, message, wParam, lParam);
}

LRESULT CALLBACK SearchBox::subclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                         UINT_PTR, DWORD_PTR refData) {
    auto* self = reinterpret_cast<SearchBox*>(refData);
    switch (message) {
        case WM_IME_STARTCOMPOSITION:
            self->composing_ = true;
            self->stopTimer();
            if (self->onChanged) self->onChanged();
            break;
        case WM_IME_ENDCOMPOSITION: {
            const auto result = DefSubclassProc(hwnd, message, wParam, lParam);
            self->composing_ = false;
            self->changed();
            return result;
        }
        case WM_KEYDOWN:
            if (self->composing_) break;
            if (wParam == 'A' && GetKeyState(VK_CONTROL) < 0) {
                SendMessageW(hwnd, EM_SETSEL, 0, -1);
                return 0;
            }
            if (wParam == VK_RETURN) {
                self->stopTimer();
                const std::wstring query = self->text();
                if (!query.empty() && self->onSearch) {
                    self->onSearch(query);
                }
                return 0;
            }
            if (wParam == VK_ESCAPE) {
                self->clear();
                if (self->onCancel) {
                    self->onCancel();
                }
                return 0;
            }
            break;
        case WM_CHAR:
            if (self->composing_) break;
            if (wParam == VK_RETURN || wParam == VK_ESCAPE) {
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            if (GetWindowTextLengthW(hwnd) == 0) return 1;
            break;
        case WM_PAINT:
            if (GetWindowTextLengthW(hwnd) == 0) {
                self->paintPlaceholder();
                return 0;
            }
            break;
        case WM_SETFOCUS:
        case WM_KILLFOCUS: {
            const LRESULT result = DefSubclassProc(hwnd, message, wParam, lParam);
            if (self->frame_ != nullptr) InvalidateRect(self->frame_, nullptr, FALSE);  // ring
            return result;
        }
        default:
            break;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

}  // namespace fc::ui
