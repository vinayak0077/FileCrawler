#include "ui/dialog.hpp"
#include "ui/dialog_layout.hpp"

#include <commctrl.h>
#include <dwmapi.h>
#include <limits>
#include <memory>
#include <type_traits>

#pragma comment(lib, "dwmapi.lib")

namespace fc::ui::detail {
namespace {

constexpr int bodyId = 100;
constexpr int inputId = 101;
constexpr int iconId = 102;
constexpr int failed = -2;

struct DeleteFont {
    void operator()(HFONT f) const { DeleteObject(f); }
};
using Font = std::unique_ptr<std::remove_pointer_t<HFONT>, DeleteFont>;

struct State {
    const wchar_t* title;
    const wchar_t* text;
    Theme theme;
    DialogKind kind;
    std::wstring* value;
    HWND body{}, input{}, icon{}, ok{}, cancel{}, hot{};
    Font font{}, symbol{};
    Metrics metrics{};

    bool confirm() const { return kind == DialogKind::Confirmation || kind == DialogKind::Destructive; }
    bool warning() const { return kind == DialogKind::Warning || kind == DialogKind::Destructive; }
};

// Keep native push-button semantics (including default changes, Space and MSAA).
void paintButton(HWND button, HDC dc, const State& s)
{
    const int saved = SaveDC(dc);
    if (!saved) return;
    RECT r{};
    GetClientRect(button, &r);
    const auto& t = s.theme;
    const bool danger = button == s.ok && s.kind == DialogKind::Destructive;
    const bool pressed = (SendMessageW(button, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0;
    const auto brush = reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, t.surface);
    FillRect(dc, &r, brush);
    SelectObject(dc, brush);
    SelectObject(dc, GetStockObject(NULL_PEN));
    const int diameter = 2 * s.metrics.cornerRadius;
    SetDCBrushColor(dc, GetFocus() == button ? t.accent : t.border);
    RoundRect(dc, 0, 0, r.right, r.bottom, diameter, diameter);
    const int inset = s.metrics.focusRingWidth;
    InflateRect(&r, -inset, -inset);
    SetDCBrushColor(dc, pressed ? t.selection : s.hot == button ? t.hover : t.bg);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, diameter, diameter);
    SelectObject(dc, s.font.get());
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, danger ? t.danger : t.text);
    wchar_t label[32]{};
    GetWindowTextW(button, label, 32);
    DrawTextW(dc, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RestoreDC(dc, saved);
}

LRESULT CALLBACK buttonProc(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
{
    auto& s = *reinterpret_cast<State*>(data);
    switch (msg) {
    case WM_MOUSEMOVE:
        if (s.hot != w) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, w, 0};
            if (TrackMouseEvent(&track)) s.hot = w;
            InvalidateRect(w, nullptr, FALSE);
        }
        break;
    case WM_MOUSELEAVE:
        if (s.hot == w) s.hot = nullptr;
        InvalidateRect(w, nullptr, FALSE);
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case BM_SETSTATE:
    case BM_SETSTYLE:
        InvalidateRect(w, nullptr, FALSE);
        break;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PRINTCLIENT:
        paintButton(w, reinterpret_cast<HDC>(wp), s);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(w, &ps);
        if (dc) paintButton(w, dc, s);
        EndPaint(w, &ps);
        return 0;
    }
    }
    return DefSubclassProc(w, msg, wp, lp);
}

LRESULT CALLBACK editProc(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_GETDLGCODE && lp && GetDlgCtrlID(w) == bodyId) {
        const auto& key = *reinterpret_cast<const MSG*>(lp);
        if (key.message == WM_KEYDOWN &&
            (key.wParam == VK_TAB || key.wParam == VK_RETURN || key.wParam == VK_ESCAPE)) {
            return DefSubclassProc(w, msg, wp, lp) & ~(DLGC_WANTALLKEYS | DLGC_WANTTAB);
        }
    }
    if (msg == WM_CHAR && wp == 1) { // Ctrl+A
        SendMessageW(w, EM_SETSEL, 0, -1);
        return 0;
    }
    if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS)
        InvalidateRect(GetParent(w), nullptr, FALSE);
    return DefSubclassProc(w, msg, wp, lp);
}

bool layout(HWND dlg, State& s, int dpi, const RECT* suggested)
{
    const HWND owner = GetWindow(dlg, GW_OWNER);
    MONITORINFO monitor{sizeof(MONITORINFO)};
    const auto screen = suggested ? MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST)
                                  : MonitorFromWindow(owner ? owner : dlg, MONITOR_DEFAULTTONEAREST);
    if (!GetMonitorInfoW(screen, &monitor)) return false;
    const RECT work = monitor.rcWork;
    RECT frame{};
    if (!AdjustWindowRectExForDpi(&frame, GetWindowLongW(dlg, GWL_STYLE), FALSE,
                                  GetWindowLongW(dlg, GWL_EXSTYLE), dpi)) return false;
    const int fw = frame.right - frame.left, fh = frame.bottom - frame.top;
    const auto m = scaledMetrics(dpi);
    auto box = dialogLayout(work.right - work.left - fw, work.bottom - work.top - fh,
                            m.padding, m.gap, m.buttonSize, s.input != nullptr);
    if (box.bodyWidth <= 0 || box.button <= 0) return false;

    Font font(createUiFont(dpi)), symbol(s.icon ? createIconFont(dpi) : nullptr);
    if (!font || (s.icon && !symbol)) return false;
    HDC dc = GetDC(dlg);
    if (!dc) return false;
    const auto old = SelectObject(dc, font.get());
    TEXTMETRICW tm{};
    const bool measured = old && GetTextMetricsW(dc, &tm);
    if (old) SelectObject(dc, old);
    ReleaseDC(dlg, dc);
    if (!measured || tm.tmHeight <= 0) return false;

    for (HWND child : {s.body, s.input, s.ok, s.cancel, s.icon}) {
        if (child) SendMessageW(child, WM_SETFONT,
            reinterpret_cast<WPARAM>(child == s.icon ? symbol.get() : font.get()), FALSE);
    }
    s.font.swap(font);
    s.symbol.swap(symbol);
    s.metrics = m;

    // Measure with the edit's own Unicode line breaking, including long unbroken paths.
    const int left = box.margin, right = box.width - left;
    const int x = right - box.bodyWidth;
    const auto move = [](HWND w, int a, int b, int width, int height) {
        return SetWindowPos(w, nullptr, a, b, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    };
    ShowScrollBar(s.body, SB_VERT, FALSE);
    if (!move(s.body, x, left, box.bodyWidth, box.maxBody)) return false;
    const int lines = static_cast<int>(SendMessageW(s.body, EM_GETLINECOUNT, 0, 0));
    const int body = box.bodyHeight(lines, tm.tmHeight);
    const bool scroll = lines > body / tm.tmHeight;
    if (!move(s.body, x, left, box.bodyWidth, body)) return false;
    ShowScrollBar(s.body, SB_VERT, scroll);
    if (s.icon && !move(s.icon, left, left, box.row - m.gap, body)) return false;
    if (s.input) {
        // Keep short labels out of the input tab sequence.
        LONG style = GetWindowLongW(s.body, GWL_STYLE);
        SetWindowLongW(s.body, GWL_STYLE, scroll ? style | WS_TABSTOP : style & ~WS_TABSTOP);
        const int inset = std::max(1, (box.row - static_cast<int>(tm.tmHeight)) / 2);
        if (!move(s.input, left + m.padding, left + body + m.padding + inset,
                  right - left - 2 * m.padding, box.row - 2 * inset)) return false;
    }
    const int height = box.fixedHeight + body;
    const int y = height - left - box.row;
    if (s.cancel && !move(s.cancel, right - box.button, y, box.button, box.row)) return false;
    if (!move(s.ok, right - box.button - (s.cancel ? box.button + m.padding : 0),
              y, box.button, box.row)) return false;

    RECT anchor = work;
    if (owner) GetWindowRect(owner, &anchor);
    const int w = box.width + fw, h = height + fh;
    const int ax = suggested ? suggested->left : (anchor.left + anchor.right - w) / 2;
    const int ay = suggested ? suggested->top : (anchor.top + anchor.bottom - h) / 2;
    if (!SetWindowPos(dlg, nullptr,
        std::clamp<int>(ax, work.left, std::max(work.left, work.right - w)),
        std::clamp<int>(ay, work.top, std::max(work.top, work.bottom - h)),
        w, h, SWP_NOZORDER | SWP_NOACTIVATE)) return false;
    RedrawWindow(dlg, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    return true;
}

bool initialize(HWND dlg, State& s)
{
    if (!SetWindowTextW(dlg, s.title)) return false;
    // This procedure owns both child layout and font replacement across monitors.
    // Older Windows 10 builds lack this optional dialog-manager API.
    using DpiBehavior = BOOL (WINAPI*)(HWND, DIALOG_DPI_CHANGE_BEHAVIORS, DIALOG_DPI_CHANGE_BEHAVIORS);
    const auto configure = reinterpret_cast<DpiBehavior>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetDialogDpiChangeBehavior"));
    if (configure) configure(dlg, DDC_DISABLE_ALL, DDC_DISABLE_ALL);
    const BOOL dark = s.theme.isDark;
    DwmSetWindowAttribute(dlg, 20, &dark, sizeof(dark));
    auto child = [dlg](LPCWSTR cls, LPCWSTR text, DWORD style, int id) {
        return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 1, 1,
            dlg, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    };
    const auto data = reinterpret_cast<DWORD_PTR>(&s);
    if (!s.value) {
        s.icon = child(L"STATIC", s.warning() ? L"\uE7BA" : L"\uE946", SS_CENTER, iconId);
        if (!s.icon) return false;
    }
    s.body = child(L"EDIT", L"", WS_TABSTOP | ES_READONLY | ES_MULTILINE | ES_AUTOVSCROLL |
                   WS_VSCROLL | ES_NOHIDESEL, bodyId);
    if (!s.body || !SetWindowSubclass(s.body, editProc, 1, data)) return false;
    SendMessageW(s.body, EM_SETLIMITTEXT, 0, 0);
    if (!SetWindowTextW(s.body, s.text)) return false;
    SendMessageW(s.body, EM_SETSEL, 0, 0);
    SendMessageW(s.body, EM_SCROLLCARET, 0, 0);
    if (s.value) {
        // A preceding static provides the accessible name for the native input.
        HWND label = child(L"STATIC", s.text, SS_NOPREFIX, -1);
        if (!label) return false;
        ShowWindow(label, SW_HIDE);
        s.input = child(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, inputId);
        if (!s.input || !SetWindowSubclass(s.input, editProc, 1, data)) return false;
        SendMessageW(s.input, EM_SETLIMITTEXT, 0, 0);
        if (!SetWindowTextW(s.input, s.value->c_str())) return false;
    }
    s.ok = child(L"BUTTON", s.confirm() ? L"Confirm" : L"OK",
                 WS_TABSTOP | (s.confirm() ? BS_PUSHBUTTON : BS_DEFPUSHBUTTON), IDOK);
    if (!s.ok || !SetWindowSubclass(s.ok, buttonProc, 1, data)) return false;
    if (s.confirm() || s.input) {
        s.cancel = child(L"BUTTON", L"Cancel",
                         WS_TABSTOP | (s.confirm() ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), IDCANCEL);
        if (!s.cancel || !SetWindowSubclass(s.cancel, buttonProc, 1, data)) return false;
    }
    if (!layout(dlg, s, GetDpiForWindow(dlg), nullptr)) return false;
    SendMessageW(dlg, DM_SETDEFID, s.confirm() ? IDCANCEL : IDOK, 0);
    SetFocus(s.input ? s.input : s.confirm() ? s.cancel : s.ok);
    if (s.input) {
        const auto dot = s.value->find_last_of(L'.');
        SendMessageW(s.input, EM_SETSEL, 0,
                     dot == std::wstring::npos || dot == 0 ? -1 : static_cast<LPARAM>(dot));
    }
    return true;
}

bool readInput(HWND input, std::wstring& value) noexcept
{
    SetLastError(ERROR_SUCCESS);
    const int n = GetWindowTextLengthW(input);
    if ((!n && GetLastError()) || n == std::numeric_limits<int>::max()) return false;
    try {
        std::wstring buffer(static_cast<size_t>(n) + 1, L'\0');
        SetLastError(ERROR_SUCCESS);
        const int copied = GetWindowTextW(input, buffer.data(), n + 1);
        if (copied != n || (!copied && GetLastError())) return false;
        buffer.resize(n);
        value.swap(buffer);
        return true;
    } catch (...) {
        return false; // never unwind through USER32
    }
}

INT_PTR CALLBACK dialogProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        if (!initialize(dlg, *reinterpret_cast<State*>(lp))) EndDialog(dlg, failed);
        return FALSE;
    }
    auto* s = reinterpret_cast<State*>(GetWindowLongPtrW(dlg, DWLP_USER));
    if (!s) return FALSE;
    const auto& t = s->theme;
    switch (msg) {
    case WM_DPICHANGED:
        if (s->font && !layout(dlg, *s, HIWORD(wp), reinterpret_cast<RECT*>(lp)))
            EndDialog(dlg, failed);
        return TRUE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HDC dc = reinterpret_cast<HDC>(wp);
        const auto control = reinterpret_cast<HWND>(lp);
        const bool icon = s->icon && control == s->icon;
        const auto bg = msg == WM_CTLCOLOREDIT ? t.bg : t.surface;
        SetTextColor(dc, icon ? (s->warning() ? t.danger : t.accent) : t.text);
        SetBkColor(dc, bg);
        SetDCBrushColor(dc, bg);
        return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
    case WM_PAINT:
        if (s->input && s->font) {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(dlg, &ps);
            RECT field{};
            GetWindowRect(s->input, &field);
            MapWindowPoints(nullptr, dlg, reinterpret_cast<POINT*>(&field), 2);
            const auto& m = s->metrics;
            InflateRect(&field, m.padding, (m.buttonSize - (field.bottom - field.top)) / 2);
            auto brush = reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH));
            SetDCBrushColor(dc, GetFocus() == s->input ? t.accent : t.border);
            FillRect(dc, &field, brush);
            InflateRect(&field, -m.focusRingWidth, -m.focusRingWidth);
            SetDCBrushColor(dc, t.bg);
            FillRect(dc, &field, brush);
            EndPaint(dlg, &ps);
            return TRUE;
        }
        break;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            EndDialog(dlg, s->input && !readInput(s->input, *s->value) ? failed : IDOK);
            return TRUE;
        }
        if (LOWORD(wp) != IDCANCEL) break;
        [[fallthrough]];
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

} // namespace

bool runDialog(HWND owner, const wchar_t* title, const wchar_t* text, const Theme& theme,
               DialogKind kind, std::wstring* value)
{
    State s{title ? title : L"FileCrawler", text ? text : L"", theme, kind, value};
    struct alignas(DWORD) EmptyDialog {
        DLGTEMPLATE header;
        WORD menu, windowClass, caption;
    } dialog{};
    dialog.header.style = DS_MODALFRAME | DS_CENTER | WS_CLIPCHILDREN | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    dialog.header.cx = dialog.header.cy = 10;
    const auto choice = DialogBoxIndirectParamW(GetModuleHandleW(nullptr), &dialog.header,
                                                owner, dialogProc, reinterpret_cast<LPARAM>(&s));
    if (choice == -1 || choice == failed) {
        MessageBoxW(owner, value ? L"FileCrawler could not open or read the input field." : s.text,
                    s.title, MB_OK | (value || s.warning() ? MB_ICONERROR : MB_ICONINFORMATION));
        return false;
    }
    return choice == IDOK;
}

} // namespace fc::ui::detail
