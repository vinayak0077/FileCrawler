#include "ui/tab_strip.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "core/log.hpp"

namespace fc::ui {

namespace {

constexpr wchar_t kClassName[] = L"FcTabStrip";
constexpr int kMinTabWidth = 80;
constexpr int kDefaultTabWidth = 160;
constexpr int kNewButtonSize = 28;
constexpr int kCloseSize = 20;
constexpr int kTearOffDistance = 32;

void fillRect(HDC dc, const RECT& rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void fillRound(HDC dc, const RECT& r, int radius, COLORREF color)
{
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, color);
    SetDCPenColor(dc, color);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius * 2, radius * 2);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
}

void outlineRound(HDC dc, const RECT& r, int radius, int width, COLORREF color)
{
    HPEN pen = CreatePen(PS_INSIDEFRAME, width, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius * 2, radius * 2);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

void drawGlyph(HDC dc, HFONT font, wchar_t glyph, RECT box, COLORREF color)
{
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, &glyph, 1, &box, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

}  // namespace

Result<void> TabStrip::create(HWND parent, HINSTANCE instance) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &TabStrip::wndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return Fail(ErrorCode::IoError, L"Cannot register the tab strip class.", GetLastError());
    }

    hwnd_ = CreateWindowExW(0, kClassName, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP,
                            0, 0, 0, 0, parent, nullptr, instance, this);
    if (!hwnd_) {
        return Fail(ErrorCode::IoError, L"Cannot create the tab strip.", GetLastError());
    }

    dropTarget_ = platform::DropTarget::create();
    dropTarget_->onOver = [this](POINT screen) {
        const size_t tab = tabAtScreenPoint(screen);
        setDropTab(tab);
        return tab != kNoTab;
    };
    dropTarget_->onLeave = [this] { setDropTab(kNoTab); };
    dropTarget_->onDrop = [this](std::vector<Path> paths, DWORD effect, POINT screen) {
        const size_t tab = tabAtScreenPoint(screen);
        setDropTab(kNoTab);
        if (tab != kNoTab && onDropOnTab) {
            onDropOnTab(tab, std::move(paths), effect);
        }
    };
    if (auto attached = dropTarget_->attach(hwnd_); !attached.ok()) {
        Log::warn(L"Tab drops are unavailable: " + attached.error().message);
        releaseDropTarget();
    }
    return Ok();
}

void TabStrip::setBounds(const RECT& bounds) {
    if (!hwnd_) return;
    MoveWindow(hwnd_, bounds.left, bounds.top, bounds.right - bounds.left,
               bounds.bottom - bounds.top, TRUE);
}

void TabStrip::setTabs(const std::vector<std::wstring>& titles, size_t active) {
    titles_ = titles;
    active_ = active;
    focus_ = std::min(focus_, titles_.size());
    pressed_ = {};
    dragging_ = false;
    insert_ = kNoTab;
    if (!hwnd_) return;
    refreshHot();  // tabs may have moved under a still cursor
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void TabStrip::setTheme(const Theme& theme)
{
    theme_ = theme;
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

LRESULT CALLBACK TabStrip::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    TabStrip* self = nullptr;
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lp);
        self = static_cast<TabStrip*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<TabStrip*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    if (msg == WM_NCDESTROY) {
        self->releaseDropTarget();
        self->releaseFonts();
        self->hwnd_ = nullptr;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->onMessage(msg, wp, lp);
}

LRESULT TabStrip::onMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT:
        paint();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
    case WM_DPICHANGED_AFTERPARENT:
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&track);
        const POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        setHot(hitTest(pt));
        if (pressed_.kind == HitKind::Tab) updateDrag(pt);
        return 0;
    }
    case WM_MOUSELEAVE:
        setHot({});
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && (hot_.kind == HitKind::Close || hot_.kind == HitKind::New)) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        return DefWindowProcW(hwnd_, msg, wp, lp);
    case WM_LBUTTONDOWN:
        downPt_ = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        pressed_ = hitTest(downPt_);
        if (pressed_.kind != HitKind::None) {
            SetCapture(hwnd_);
            invalidateHit(pressed_);
        }
        return 0;
    case WM_LBUTTONUP: {
        const Hit pressed = pressed_;
        if (pressed.kind == HitKind::None) return 0;
        const bool dragged = dragging_;
        const bool torn = outside_;
        const size_t to = insert_;
        pressed_ = {};
        ReleaseCapture();  // WM_CAPTURECHANGED clears the drag state
        invalidateHit(pressed);
        if (dragged) {
            // Callbacks go last: they may change the tabs or destroy the window.
            if (torn && onTearOff) onTearOff(pressed.index);
            else if (to != kNoTab && onMove) onMove(pressed.index, to);
            return 0;
        }
        const Hit hit = hitTest({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        if (hit != pressed) return 0;
        if (hit.kind == HitKind::Tab && onSelect) onSelect(hit.index);
        else if (hit.kind == HitKind::Close && onClose) onClose(hit.index);
        else if (hit.kind == HitKind::New && onNew) onNew();
        return 0;
    }
    case WM_CAPTURECHANGED: {
        const Hit pressed = pressed_;
        pressed_ = {};
        invalidateHit(pressed);
        if (dragging_) {
            dragging_ = false;
            outside_ = false;
            insert_ = kNoTab;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MBUTTONUP: {
        const Hit hit = hitTest({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        if ((hit.kind == HitKind::Tab || hit.kind == HitKind::Close) && onClose) onClose(hit.index);
        return 0;
    }
    case WM_SETFOCUS:
        focus_ = std::min(active_, titles_.size());
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_KILLFOCUS:
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_GETDLGCODE: {
        const auto* message = reinterpret_cast<const MSG*>(lp);
        const bool enter = message && message->message == WM_KEYDOWN && message->wParam == VK_RETURN;
        return DLGC_WANTARROWS | (enter ? DLGC_WANTMESSAGE : 0);
    }
    case WM_KEYDOWN:
        onKey(wp);
        return 0;
    default:
        return DefWindowProcW(hwnd_, msg, wp, lp);
    }
}

void TabStrip::onKey(WPARAM key) {
    if (key == VK_LEFT && focus_ > 0) {
        --focus_;
    } else if (key == VK_RIGHT && focus_ < titles_.size()) {
        ++focus_;
    } else if (key == VK_RETURN || key == VK_SPACE) {
        if (focus_ < titles_.size()) {
            if (onSelect) onSelect(focus_);
        } else if (onNew) {
            onNew();
        }
        return;
    } else {
        return;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

int TabStrip::dpi() const {
    const UINT value = hwnd_ ? GetDpiForWindow(hwnd_) : 96;
    return static_cast<int>(value ? value : 96);
}

int TabStrip::scale(int value) const {
    return MulDiv(value, dpi(), 96);
}

int TabStrip::tabWidth(const RECT& client) const {
    if (titles_.empty()) return 0;
    const int count = static_cast<int>(titles_.size());
    const int gap = scaledMetrics(dpi()).gap;
    const int available = client.right - client.left - scale(kNewButtonSize) - gap * (count + 2);
    return std::clamp(available / count, scale(kMinTabWidth), scale(kDefaultTabWidth));
}

RECT TabStrip::tabRect(size_t index, const RECT& client) const {
    const Metrics m = scaledMetrics(dpi());
    const int width = tabWidth(client);
    const int left = client.left + m.gap + static_cast<int>(index) * (width + m.gap);
    const int top = (client.top + client.bottom - m.tabHeight) / 2;
    return {left, top, left + width, top + m.tabHeight};
}

RECT TabStrip::closeRect(size_t index, const RECT& client) const {
    const RECT tab = tabRect(index, client);
    const int size = scale(kCloseSize);
    const int right = tab.right - scale(6);
    const int top = (tab.top + tab.bottom - size) / 2;
    return {right - size, top, right, top + size};
}

RECT TabStrip::newRect(const RECT& client) const {
    const int gap = scaledMetrics(dpi()).gap;
    const int size = scale(kNewButtonSize);
    const int after = client.left + gap + static_cast<int>(titles_.size()) * (tabWidth(client) + gap);
    // Stays on screen even when the tabs no longer fit.
    const int left = std::min(after, static_cast<int>(client.right) - size - gap);
    const int top = (client.top + client.bottom - size) / 2;
    return {left, top, left + size, top + size};
}

TabStrip::Hit TabStrip::hitTest(POINT pt) const {
    RECT client{};
    GetClientRect(hwnd_, &client);
    if (!PtInRect(&client, pt)) return {};
    const RECT plus = newRect(client);
    if (PtInRect(&plus, pt)) return {HitKind::New, 0};
    if (pt.x >= plus.left) return {};
    for (size_t i = 0; i < titles_.size(); ++i) {
        const RECT tab = tabRect(i, client);
        if (!PtInRect(&tab, pt)) continue;
        const RECT close = closeRect(i, client);
        return {PtInRect(&close, pt) ? HitKind::Close : HitKind::Tab, i};
    }
    return {};
}

void TabStrip::invalidateHit(const Hit& hit) {
    if (!hwnd_ || hit.kind == HitKind::None) return;
    RECT client{};
    GetClientRect(hwnd_, &client);
    const RECT rect = hit.kind == HitKind::New ? newRect(client) : tabRect(hit.index, client);
    InvalidateRect(hwnd_, &rect, FALSE);
}

void TabStrip::setHot(const Hit& hit) {
    if (hit == hot_) return;
    invalidateHit(hot_);
    hot_ = hit;
    invalidateHit(hot_);
}

void TabStrip::refreshHot() {
    POINT pt{};
    if (!GetCursorPos(&pt) || WindowFromPoint(pt) != hwnd_) {
        hot_ = {};
        return;
    }
    ScreenToClient(hwnd_, &pt);
    hot_ = hitTest(pt);
}

void TabStrip::updateDrag(POINT pt) {
    if (!dragging_) {
        if (std::abs(pt.x - downPt_.x) < GetSystemMetrics(SM_CXDRAG) &&
            std::abs(pt.y - downPt_.y) < GetSystemMetrics(SM_CYDRAG)) {
            return;
        }
        dragging_ = true;
    }
    RECT client{};
    GetClientRect(hwnd_, &client);
    const int slack = scale(kTearOffDistance);
    outside_ = pt.y < client.top - slack || pt.y > client.bottom + slack;

    size_t target = kNoTab;
    if (!outside_) {
        const int gap = scaledMetrics(dpi()).gap;
        const int slot = (pt.x - gap) / (tabWidth(client) + gap);
        target = static_cast<size_t>(std::clamp(slot, 0, static_cast<int>(titles_.size()) - 1));
        if (target == pressed_.index) target = kNoTab;
    }
    if (target != insert_) {
        insert_ = target;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void TabStrip::paintInsertion(HDC dc, const RECT& client) {
    const Metrics m = scaledMetrics(dpi());
    const RECT tab = tabRect(insert_, client);
    const int w = scale(2);
    // Right edge when moving right, left edge when moving left: where the tab will sit.
    const int x = insert_ > pressed_.index ? tab.right + m.gap / 2 : tab.left - m.gap / 2;
    fillRect(dc, {x - w / 2, tab.top, x - w / 2 + w, tab.bottom}, theme_.accent);
}

size_t TabStrip::tabAtScreenPoint(POINT screen) const
{
    POINT client = screen;
    ScreenToClient(hwnd_, &client);
    const Hit hit = hitTest(client);
    return (hit.kind == HitKind::Tab || hit.kind == HitKind::Close) ? hit.index : kNoTab;
}

void TabStrip::setDropTab(size_t index)
{
    if (index == dropTab_) return;
    if (dropTab_ != kNoTab) invalidateHit({HitKind::Tab, dropTab_});
    dropTab_ = index;
    if (dropTab_ != kNoTab) invalidateHit({HitKind::Tab, dropTab_});
}

void TabStrip::releaseDropTarget()
{
    if (dropTarget_ != nullptr) {
        dropTarget_->detach();
        dropTarget_->Release();
        dropTarget_ = nullptr;
    }
}

void TabStrip::ensureFonts() {
    if (fontDpi_ == dpi()) return;
    releaseFonts();
    fontDpi_ = dpi();
    uiFont_ = createUiFont(fontDpi_);
    iconFont_ = createIconFont(fontDpi_);
}

void TabStrip::releaseFonts() {
    if (uiFont_) DeleteObject(uiFont_);
    if (iconFont_) DeleteObject(iconFont_);
    uiFont_ = nullptr;
    iconFont_ = nullptr;
    fontDpi_ = 0;
}

void TabStrip::paintTab(HDC dc, size_t index, const RECT& client) {
    const Metrics m = scaledMetrics(dpi());
    const RECT body = tabRect(index, client);
    const bool active = index == active_;
    const bool hovered = (hot_.kind == HitKind::Tab || hot_.kind == HitKind::Close) && hot_.index == index;
    const bool pressed = pressed_.kind == HitKind::Tab && pressed_ == hot_ && pressed_.index == index;

    COLORREF fill = theme_.surface;
    if (active) fill = theme_.surfaceRaised;
    else if (pressed) fill = blend(theme_.hover, theme_.text, 8);
    else if (hovered) fill = theme_.hover;
    if (fill != theme_.surface) fillRound(dc, body, m.tabCornerRadius, fill);

    if (active) {
        const int saved = SaveDC(dc);
        IntersectClipRect(dc, body.left, body.bottom - m.tabLineHeight, body.right, body.bottom);
        fillRound(dc, body, m.tabCornerRadius, theme_.accent);
        RestoreDC(dc, saved);
    }

    const bool showClose = active || hovered;
    const RECT close = closeRect(index, client);
    RECT text = body;
    text.left += m.padding;
    text.right = showClose ? close.left - m.gap : body.right - m.padding;
    SetTextColor(dc, active ? theme_.text : theme_.textMuted);
    DrawTextW(dc, titles_[index].c_str(), static_cast<int>(titles_[index].size()), &text,
              DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    if (showClose) {
        const bool closeHot = hot_.kind == HitKind::Close && hot_.index == index;
        if (closeHot) {
            const int percent = pressed_ == hot_ ? 22 : 12;
            fillRound(dc, close, scale(kCloseSize) / 2, blend(fill, theme_.text, percent));
        }
        drawGlyph(dc, iconFont_, L'\xE711', close, closeHot ? theme_.text : theme_.textMuted);
    }

    const bool focused = GetFocus() == hwnd_ && focus_ == index;
    if (index == dropTab_ || focused) {
        outlineRound(dc, body, m.tabCornerRadius, m.focusRingWidth, theme_.accent);
    }
}

void TabStrip::paintNewButton(HDC dc, const RECT& client) {
    const Metrics m = scaledMetrics(dpi());
    const RECT plus = newRect(client);
    const bool hovered = hot_.kind == HitKind::New;
    if (hovered) {
        const bool pressed = pressed_ == hot_;
        fillRound(dc, plus, m.cornerRadius,
                  pressed ? blend(theme_.hover, theme_.text, 8) : theme_.hover);
    }
    drawGlyph(dc, iconFont_, L'\xE710', plus, hovered ? theme_.text : theme_.textMuted);
    if (GetFocus() == hwnd_ && focus_ == titles_.size()) {
        outlineRound(dc, plus, m.cornerRadius, m.focusRingWidth, theme_.accent);
    }
}

void TabStrip::paint() {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd_, &ps);
    RECT client{};
    GetClientRect(hwnd_, &client);

    if (client.right > 0 && client.bottom > 0) {
        ensureFonts();
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
        HGDIOBJ oldBitmap = SelectObject(mem, bitmap);
        HGDIOBJ oldFont = SelectObject(mem, uiFont_);

        if(theme_.glass) frostSurface(mem,client,theme_);
        else fillRect(mem, client, theme_.surface);
        SetBkMode(mem, TRANSPARENT);

        const int saved = SaveDC(mem);
        IntersectClipRect(mem, 0, 0, newRect(client).left, client.bottom);
        for (size_t i = 0; i < titles_.size(); ++i) {
            paintTab(mem, i, client);
        }
        if (insert_ != kNoTab && insert_ < titles_.size()) paintInsertion(mem, client);
        RestoreDC(mem, saved);
        paintNewButton(mem, client);

        BitBlt(dc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldFont);
        SelectObject(mem, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(mem);
    }
    EndPaint(hwnd_, &ps);
}

}  // namespace fc::ui
