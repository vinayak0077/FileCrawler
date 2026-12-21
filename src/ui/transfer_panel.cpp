#include "ui/transfer_panel.hpp"
#include <algorithm>

namespace fc::ui {
namespace {
constexpr UINT_PTR timer = 42;
void label(HDC dc, RECT r, const std::wstring& text, COLORREF color, UINT align = DT_LEFT)
{
    SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS | align);
}
}

TransferPanel::~TransferPanel()
{
    if (panel_) DestroyWindow(panel_);
    if (font_) DeleteObject(font_);
}

bool TransferPanel::create(HWND host, HWND bar)
{
    host_ = host;
    bar_ = bar;
    panel_ = CreateWindowExW(WS_EX_CONTROLPARENT, L"STATIC", L"Transfers",
        WS_CHILD | WS_CLIPCHILDREN | SS_NOTIFY, 0, 0, 0, 0, host, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!panel_ || !SetWindowSubclass(panel_, proc, 1, reinterpret_cast<DWORD_PTR>(this))) return false;
    auto child = [&](LPCWSTR cls, LPCWSTR text, DWORD style, INT_PTR id) {
        return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
            0, 0, 0, 0, panel_, reinterpret_cast<HMENU>(id), GetModuleHandleW(nullptr), nullptr);
    };
    list_ = child(L"LISTBOX", L"Transfers", WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 1);
    cancel_ = child(L"BUTTON", L"Cancel", BS_OWNERDRAW, 2);
    pause_ = child(L"BUTTON", L"Pause", BS_OWNERDRAW, 3);
    return list_ && cancel_ && pause_;
}

void TransferPanel::layout(RECT bar, const Theme& theme)
{
    if (!panel_) return;
    bounds_ = bar;
    theme_ = theme;
    const int dpi = static_cast<int>(GetDpiForWindow(host_));
    if (dpi_ != dpi) {
        dpi_ = dpi;
        HFONT next = createUiFont(dpi);
        if (next) {
            for (HWND child : {list_, cancel_, pause_})
                SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(next), TRUE);
            if (font_) DeleteObject(font_);
            font_ = next;
        }
    }
    const auto px = [dpi](int x) { return MulDiv(x, dpi, 96); };
    width_ = std::max(0, std::min<int>(px(255), (bar.right - bar.left) / 2));
    const int w = std::min<int>(bar.right, px(420)), h = std::min<int>(bar.top, px(256));
    const int pad = px(10), button = std::max(1, std::min(px(100), (w - 3 * pad) / 2));
    if (w < px(120) || h < px(150)) { dismiss(); return; }
    SetWindowPos(panel_, HWND_TOP, bar.right - w, bar.top - h, w, h, SWP_NOACTIVATE);
    MoveWindow(list_, pad, px(76), w - pad * 2, h - px(124), TRUE);
    MoveWindow(cancel_, w - pad - button, h - px(39), button, px(30), TRUE);
    MoveWindow(pause_, w - 2 * (pad + button), h - px(39), button, px(30), TRUE);
    InvalidateRect(panel_, nullptr, TRUE);
}

void TransferPanel::begin(OpJob& job, std::wstring title, bool pausable)
{
    job_ = &job;
    title_ = std::move(title);
    pausable_ = pausable;
    SetWindowTextW(pause_, L"Pause");
    start_ = GetTickCount64();
    visible_ = expanded_;
    summary_.clear();
    item_.clear();
    percent_ = -1;
    if (expanded_) refresh();
    if (!SetTimer(panel_, timer, Transfers::interval, nullptr)) {
        visible_ = true;
        tick();
    }
}

void TransferPanel::tick()
{
    if (!job_) return;
    if (!visible_ && GetTickCount64() - start_ < Transfers::delay) return;
    const bool first = !visible_;
    visible_ = true;
    const int amount = job_->known ? static_cast<int>(job_->percent.load()) : -1;
    auto summary = job_->cancel ? std::wstring(L"Cancelling...") :
        job_->paused ? std::wstring(L"Paused") : title_;
    if (amount >= 0) summary += L" " + std::to_wstring(amount) + L"%";
    if (!queue.waiting.empty()) summary += L" +" + std::to_wstring(queue.waiting.size());
    std::wstring item;
    {
        std::lock_guard guard(job_->lock);
        item = job_->current;
        if (job_->total) item = std::to_wstring(job_->bytes) + L" / " +
            std::to_wstring(job_->total) + L" B   " + item;
    }
    if (first || summary_ != summary || item != item_ || amount != percent_) {
        summary_ = std::move(summary);
        item_ = std::move(item);
        percent_ = amount;
        InvalidateRect(bar_, nullptr, FALSE);
        if (expanded_) {
            SetWindowTextW(panel_, (summary_ + L" " + item_).c_str());
            InvalidateRect(panel_, nullptr, FALSE);
        }
    }
    if (expanded_) controls();
}

void TransferPanel::finish(std::wstring outcome)
{
    if (panel_) KillTimer(panel_, timer);
    job_ = nullptr;
    queue.record(std::move(outcome));
    summary_ = L"Transfers";
    item_ = queue.history.front();
    if (panel_) SetWindowTextW(panel_, item_.c_str());
    percent_ = -1;
    visible_ = expanded_;
    refresh();
}

void TransferPanel::refresh()
{
    if (!panel_) return;
    if (expanded_) {
        SendMessageW(list_, WM_SETREDRAW, FALSE, 0);
        SendMessageW(list_, LB_RESETCONTENT, 0, 0);
        auto row = [&](const std::wstring& text) {
            SendMessageW(list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
        };
        if (job_) row(L"Active    " + title_);
        for (const auto& entry : queue.waiting) row(L"Waiting    " + entry.label);
        for (const auto& entry : queue.history) row(entry);
        SendMessageW(list_, LB_SETCURSEL, 0, 0);
        SendMessageW(list_, WM_SETREDRAW, TRUE, 0);
        controls();
        InvalidateRect(panel_, nullptr, FALSE);
        InvalidateRect(list_, nullptr, TRUE);
    }
    if (job_ && expanded_) tick();
    InvalidateRect(bar_, nullptr, FALSE);
}

void TransferPanel::controls()
{
    const int i = static_cast<int>(SendMessageW(list_, LB_GETCURSEL, 0, 0));
    const int q = i - (job_ ? 1 : 0);
    const bool active = job_ && i == 0 && !job_->cancel;
    EnableWindow(cancel_, (active && job_->cancellable) || (q >= 0 && static_cast<size_t>(q) < queue.waiting.size()));
    const bool show = active && pausable_;
    if (show != ((GetWindowLongW(pause_, GWL_STYLE) & WS_VISIBLE) != 0))
        ShowWindow(pause_, show ? SW_SHOWNA : SW_HIDE);
}

void TransferPanel::action()
{
    const int i = static_cast<int>(SendMessageW(list_, LB_GETCURSEL, 0, 0));
    if (i < 0) return;
    if (job_ && i == 0) {
        if (job_->cancellable) job_->stop();
    } else queue.cancel(static_cast<size_t>(i - (job_ ? 1 : 0)));
    refresh();
    SetFocus(list_);
}

void TransferPanel::toggle()
{
    if (expanded_) { dismiss(); return; }
    if (!panel_) return;
    expanded_ = visible_ = true;
    layout(bounds_, theme_);
    if (!expanded_) return;
    if (!job_) summary_ = queue.history.empty() ? L"No recent transfers" : L"Transfers";
    refresh();
    ShowWindow(panel_, SW_SHOWNA);
    SetFocus(list_);
}

void TransferPanel::dismiss()
{
    if (!expanded_) return;
    expanded_ = false;
    visible_ = job_ != nullptr;
    const bool focused = IsChild(panel_, GetFocus()) != FALSE;
    ShowWindow(panel_, SW_HIDE);
    if (focused) SetFocus(host_);
    InvalidateRect(bar_, nullptr, FALSE);
}

bool TransferPanel::key(const MSG& msg)
{
    if (msg.message != WM_KEYDOWN || !expanded_ || !IsChild(panel_, msg.hwnd)) return false;
    if (msg.wParam == VK_ESCAPE) dismiss();
    else if (msg.wParam == VK_DELETE) action();
    else if (msg.wParam == VK_TAB) SetFocus(GetNextDlgTabItem(panel_, msg.hwnd, GetKeyState(VK_SHIFT) < 0));
    else if (msg.wParam == VK_RETURN && msg.hwnd != list_) SendMessageW(msg.hwnd, BM_CLICK, 0, 0);
    else return false;
    return true;
}

void TransferPanel::paint(HDC dc, RECT area, HFONT) const
{
    if (!visible_) return;
    area.left = area.right - width_;
    area.right -= MulDiv(8, dpi_, 96);
    label(dc, area, (expanded_ ? L"\u2304  " : L"\u2303  ") + summary_, theme_.accent, DT_RIGHT);
}

void TransferPanel::draw(HDC dc)
{
    RECT r{};
    GetClientRect(panel_, &r);
    auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, theme_.surfaceRaised);
    FillRect(dc, &r, brush);
    SetDCBrushColor(dc, theme_.border);
    FrameRect(dc, &r, brush);
    const auto px = [this](int x) { return MulDiv(x, dpi_, 96); };
    const auto old = SelectObject(dc, font_);
    SetBkMode(dc, TRANSPARENT);
    label(dc, {px(10), px(4), r.right - px(10), px(32)}, summary_, theme_.text);
    label(dc, {px(10), px(32), r.right - px(10), px(56)}, item_, theme_.textMuted);
    if (percent_ >= 0) {
        RECT line{px(10), px(61), r.right - px(10), px(65)};
        FillRect(dc, &line, brush);
        line.right = line.left + MulDiv(line.right - line.left, percent_, 100);
        SetDCBrushColor(dc, theme_.accent);
        FillRect(dc, &line, brush);
    }
    SelectObject(dc, old);
}

LRESULT CALLBACK TransferPanel::proc(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
    auto& self = *reinterpret_cast<TransferPanel*>(data);
    switch (m) {
    case WM_TIMER: if (wp == timer) self.tick(); return 0;
    case WM_COMMAND:
        if (reinterpret_cast<HWND>(lp) == self.list_) self.controls();
        else if (LOWORD(wp) == 2 && HIWORD(wp) == BN_CLICKED) self.action();
        else if (LOWORD(wp) == 3 && HIWORD(wp) == BN_CLICKED && self.job_) {
            self.job_->togglePause();
            SetWindowTextW(self.pause_, self.job_->paused ? L"Resume" : L"Pause");
            self.tick();
        }
        return 0;
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wp);
        SetTextColor(dc, self.theme_.text);
        SetBkColor(dc, self.theme_.surface);
        SetDCBrushColor(dc, self.theme_.surface);
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    case WM_DRAWITEM: {
        const auto& d = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        wchar_t name[32]{};
        GetWindowTextW(d.hwndItem, name, 32);
        SetDCBrushColor(d.hDC, (d.itemState & ODS_SELECTED) ? self.theme_.selection : self.theme_.bg);
        FillRect(d.hDC, &d.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SetBkMode(d.hDC, TRANSPARENT);
        const auto old = SelectObject(d.hDC, self.font_);
        label(d.hDC, d.rcItem, name, (d.itemState & ODS_DISABLED) ? self.theme_.textMuted : self.theme_.text, DT_CENTER);
        SelectObject(d.hDC, old);
        if (d.itemState & ODS_FOCUS) DrawFocusRect(d.hDC, &d.rcItem);
        return TRUE;
    }
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        self.draw(BeginPaint(w, &ps));
        EndPaint(w, &ps);
        return 0;
    }
    case WM_NCDESTROY:
        KillTimer(w, timer);
        RemoveWindowSubclass(w, proc, id);
        self.panel_ = nullptr;
        self.job_ = nullptr;
        break;
    }
    return DefSubclassProc(w, m, wp, lp);
}
} // namespace fc::ui
