#include "ui/sidebar.hpp"

#include "ui/icon_pack.hpp"

#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>

namespace fc::ui {
namespace {

constexpr wchar_t kClassName[] = L"FcSidebar";

void fillRect(HDC dc, const RECT& r, COLORREF c)
{
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

void fillPill(HDC dc, const RECT& r, COLORREF c, int radius)
{
    HBRUSH b = CreateSolidBrush(c);
    HGDIOBJ ob = SelectObject(dc, b);
    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, r.left, r.top, r.right + 1, r.bottom + 1, radius * 2, radius * 2);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(b);
}

void outlinePill(HDC dc, const RECT& r, COLORREF c, int width, int radius)
{
    HPEN p = CreatePen(PS_INSIDEFRAME, width, c);
    HGDIOBJ op = SelectObject(dc, p);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius * 2, radius * 2);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(p);
}

fc::Path trimmed(fc::Path p)
{
    while (!p.empty() && (p.back() == L'\\' || p.back() == L'/')) {
        p.pop_back();
    }
    return p;
}

bool samePath(const fc::Path& a, const fc::Path& b)
{
    const fc::Path x = trimmed(a), y = trimmed(b);
    return CompareStringOrdinal(x.c_str(), static_cast<int>(x.size()), y.c_str(),
                                static_cast<int>(y.size()), TRUE) == CSTR_EQUAL;
}

HICON folderIcon(const fc::Path& path)
{
    SHFILEINFOW sfi{};
    SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON);
    return sfi.hIcon;
}

// Stock icons: no disk access, so removable or network drives cannot block the UI thread.
HICON driveIcon(UINT type)
{
    SHSTOCKICONID id = SIID_DRIVEFIXED;
    if (type == DRIVE_REMOVABLE) id = SIID_DRIVEREMOVE;
    else if (type == DRIVE_REMOTE) id = SIID_DRIVENET;
    else if (type == DRIVE_CDROM) id = SIID_DRIVECD;
    else if (type == DRIVE_RAMDISK) id = SIID_DRIVERAM;
    SHSTOCKICONINFO si{};
    si.cbSize = sizeof(si);
    return SUCCEEDED(SHGetStockIconInfo(id, SHGSI_ICON | SHGSI_SMALLICON, &si)) ? si.hIcon : nullptr;
}

const wchar_t* driveIconName(UINT type)
{
    switch (type) {
    case DRIVE_REMOVABLE: return L"usb";
    case DRIVE_REMOTE: return L"cloud";
    case DRIVE_RAMDISK: return L"database";
    default: return L"drive";
    }
}

} // namespace

Sidebar::~Sidebar()
{
    if (hwnd_ && IsWindow(hwnd_)) {
        DestroyWindow(hwnd_);
    }
    destroyIcons(0);
    if (uiFont_) DeleteObject(uiFont_);
    if (headerFont_) DeleteObject(headerFont_);
}

Result<void> Sidebar::create(HWND parent, HINSTANCE instance)
{
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    if (!GetClassInfoExW(instance, kClassName, &wc)) {
        wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &Sidebar::wndProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClassName;
        RegisterClassExW(&wc);
    }
    updateFonts();
    buildQuickAccess();
    appendDrives();
    updateSelection();
    hwnd_ = CreateWindowExW(0, kClassName, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS,
                            0, 0, 0, 0, parent, nullptr, instance, this);
    if (!hwnd_) {
        // TODO: swap ErrorCode{} for the real enumerator from core/error.hpp.
        return Fail(ErrorCode{}, L"Sidebar window creation failed", GetLastError());
    }
    return Ok();
}

void Sidebar::setBounds(const RECT& b)
{
    if (hwnd_) MoveWindow(hwnd_, b.left, b.top, b.right - b.left, b.bottom - b.top, TRUE);
}

void Sidebar::setTheme(const Theme& theme)
{
    theme_ = theme;
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void Sidebar::setDpi(int dpi)
{
    dpi_ = dpi > 0 ? dpi : 96;
    metrics_ = scaledMetrics(dpi_);
    updateFonts();
    reloadIcons();
    setScroll(scrollY_);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void Sidebar::setCurrentPath(const fc::Path& path)
{
    currentPath_ = path;
    updateSelection();
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void Sidebar::refreshDrives()
{
    destroyIcons(quickCount_);
    items_.resize(quickCount_);
    appendDrives();
    if (focus_ >= static_cast<int>(items_.size())) focus_ = items_.size() > 1 ? 1 : -1;
    updateSelection();
    setScroll(scrollY_);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void Sidebar::setPins(const std::wstring& joined)
{
    pins_.clear();
    for (size_t start = 0; start < joined.size();) {
        size_t end = joined.find(L'|', start); // '|' can't occur in a Windows path
        if (end == std::wstring::npos) end = joined.size();
        addPin(joined.substr(start, end - start));
        start = end + 1;
    }
    rebuildPins();
}

void Sidebar::pin(const fc::Path& path)
{
    if (!addPin(path)) return;
    rebuildPins();
    savePins();
}

bool Sidebar::addPin(const fc::Path& path)
{
    if (path.empty()) return false;
    for (const fc::Path& p : pins_)
        if (samePath(p, path)) return false;
    for (size_t i = 0; i < knownCount_; ++i)
        if (!items_[i].isHeader && samePath(items_[i].path, path)) return false;
    pins_.push_back(path);
    return true;
}

// No disk access here, so a missing or offline folder can't block.
void Sidebar::rebuildPins()
{
    destroyIcons(knownCount_);
    items_.resize(knownCount_);
    for (const fc::Path& p : pins_) {
        HICON icon = IconPack::load(L"folder_a", metrics_.iconPixelSize);
        if (!icon) {
            SHSTOCKICONINFO si{};
            si.cbSize = sizeof(si);
            if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_SMALLICON, &si))) icon = si.hIcon;
        }
        const fc::Path t = trimmed(p);
        const size_t slash = t.find_last_of(L"\\/");
        items_.push_back({false, slash == std::wstring::npos ? p : t.substr(slash + 1), p, icon, L"folder_a"});
    }
    quickCount_ = items_.size();
    hot_ = pressed_ = -1;
    focus_ = items_.size() > 1 ? 1 : -1;
    refreshDrives();
}

void Sidebar::savePins()
{
    std::wstring joined;
    for (const fc::Path& p : pins_) {
        if (!joined.empty()) joined += L'|';
        joined += p;
    }
    if (onPinsChanged) onPinsChanged(joined);
}

void Sidebar::unpinMenu(LPARAM lParam)
{
    POINT pt{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
    int index = focus_;
    if (lParam == -1) { // Shift+F10 or Menu key
        if (index < 0) return;
        const RECT r = rowRect(index);
        pt = {r.left + metrics_.padding, r.bottom};
        ClientToScreen(hwnd_, &pt);
    } else {
        POINT client = pt;
        ScreenToClient(hwnd_, &client);
        index = hitTest(client.x, client.y);
    }
    const int pinIndex = index - static_cast<int>(knownCount_);
    if (index < 0 || pinIndex < 0 || pinIndex >= static_cast<int>(pins_.size())) return;

    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, 1, L"Unpin from Quick access");
    const int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
    if (cmd != 1) return;
    pins_.erase(pins_.begin() + pinIndex);
    rebuildPins();
    savePins();
}

void Sidebar::updateFonts()
{
    if (uiFont_) DeleteObject(uiFont_);
    if (headerFont_) DeleteObject(headerFont_);
    uiFont_ = createUiFont(dpi_);
    headerFont_ = CreateFontW(-MulDiv(12, dpi_, 96), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
}

void Sidebar::buildQuickAccess()
{
    items_.push_back({true, L"QUICK ACCESS", {}, nullptr});
    struct Known { const KNOWNFOLDERID* id; const wchar_t* label; const wchar_t* icon; };
    const Known known[] = {
        {&FOLDERID_Profile, L"Home", L"folder_a"},       {&FOLDERID_Desktop, L"Desktop", L"computer"},
        {&FOLDERID_Downloads, L"Downloads", L"downloads"}, {&FOLDERID_Documents, L"Documents", L"document"},
        {&FOLDERID_Pictures, L"Pictures", L"image"},     {&FOLDERID_Music, L"Music", L"audio"},
        {&FOLDERID_Videos, L"Videos", L"video"},
    };
    for (const Known& k : known) {
        PWSTR p = nullptr;
        fc::Path path;
        if (SUCCEEDED(SHGetKnownFolderPath(*k.id, 0, nullptr, &p)) && p) path = p;
        CoTaskMemFree(p);
        if (path.empty()) continue;
        HICON icon = IconPack::load(k.icon, metrics_.iconPixelSize);
        if (!icon) icon = folderIcon(path);
        items_.push_back({false, k.label, path, icon, k.icon});
    }
    knownCount_ = quickCount_ = items_.size();
    focus_ = items_.size() > 1 ? 1 : -1;
}

void Sidebar::appendDrives()
{
    items_.push_back({true, L"DRIVES", {}, nullptr});
    const DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        if (!(mask & (1u << i))) continue;
        const wchar_t letter = static_cast<wchar_t>(L'A' + i);
        const fc::Path root{letter, L':', L'\\'};
        const UINT type = GetDriveTypeW(root.c_str());
        if (type == DRIVE_NO_ROOT_DIR) continue;
        const wchar_t* name = L"Drive";
        if (type == DRIVE_FIXED) name = L"Local Disk";
        else if (type == DRIVE_REMOVABLE) name = L"Removable";
        else if (type == DRIVE_REMOTE) name = L"Network Drive";
        else if (type == DRIVE_CDROM) name = L"CD Drive";
        else if (type == DRIVE_RAMDISK) name = L"RAM Disk";
        const wchar_t* iconName = driveIconName(type);
        HICON icon = IconPack::load(iconName, metrics_.iconPixelSize);
        if (!icon) icon = driveIcon(type);
        items_.push_back({false, std::wstring(name) + L" (" + std::wstring(1, letter) + L":)", root, icon,
                          iconName});
    }
}

void Sidebar::destroyIcons(size_t from)
{
    for (size_t i = from; i < items_.size(); ++i) {
        if (items_[i].icon) {
            DestroyIcon(items_[i].icon);
            items_[i].icon = nullptr;
        }
    }
}

void Sidebar::reloadIcons()
{
    for (Item& it : items_) {
        if (it.isHeader || !it.iconName) continue;
        if (HICON icon = IconPack::load(it.iconName, metrics_.iconPixelSize)) {
            if (it.icon) DestroyIcon(it.icon);
            it.icon = icon;
        }
    }
}

void Sidebar::updateSelection()
{
    selected_ = -1;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        if (!items_[i].isHeader && samePath(items_[i].path, currentPath_)) {
            selected_ = i;
            break;
        }
    }
}

RECT Sidebar::rowRect(int index) const
{
    RECT c{};
    GetClientRect(hwnd_, &c);
    const int top = metrics_.padding + index * metrics_.sidebarItemHeight - scrollY_;
    return {0, top, c.right, top + metrics_.sidebarItemHeight};
}

int Sidebar::hitTest(int, int y) const
{
    const int rel = y + scrollY_ - metrics_.padding;
    if (rel < 0) return -1;
    const int i = rel / metrics_.sidebarItemHeight;
    return (i < static_cast<int>(items_.size()) && !items_[i].isHeader) ? i : -1;
}

int Sidebar::maxScroll() const
{
    RECT c{};
    GetClientRect(hwnd_, &c);
    const int content = metrics_.padding * 2 + static_cast<int>(items_.size()) * metrics_.sidebarItemHeight;
    return (std::max)(0, content - static_cast<int>(c.bottom));
}

void Sidebar::setScroll(int value)
{
    if (!hwnd_) return;
    const int v = std::clamp(value, 0, maxScroll());
    if (v != scrollY_) {
        scrollY_ = v;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void Sidebar::ensureVisible(int index)
{
    RECT c{};
    GetClientRect(hwnd_, &c);
    const RECT r = rowRect(index);
    if (r.top < 0) setScroll(scrollY_ + r.top - metrics_.padding);
    else if (r.bottom > c.bottom) setScroll(scrollY_ + r.bottom - c.bottom + metrics_.padding);
}

void Sidebar::invalidateItem(int index)
{
    if (index < 0 || !hwnd_) return;
    const RECT r = rowRect(index);
    InvalidateRect(hwnd_, &r, FALSE);
}

void Sidebar::setHot(int index)
{
    if (index == hot_) return;
    const int old = hot_;
    hot_ = index;
    invalidateItem(old);
    invalidateItem(index);
}

void Sidebar::moveFocus(int dir)
{
    int i = focus_ + dir;
    while (i >= 0 && i < static_cast<int>(items_.size()) && items_[i].isHeader) i += dir;
    if (i < 0 || i >= static_cast<int>(items_.size())) return;
    const int old = focus_;
    focus_ = i;
    invalidateItem(old);
    invalidateItem(i);
    ensureVisible(i);
}

void Sidebar::navigateTo(int index)
{
    if (index >= 0 && index < static_cast<int>(items_.size()) && !items_[index].isHeader && onNavigate) {
        onNavigate(items_[index].path);
    }
}

void Sidebar::paint(HDC dc, const RECT& clip)
{
    RECT client{};
    GetClientRect(hwnd_, &client);
    fillRect(dc, client, theme_.surface);
    SetBkMode(dc, TRANSPARENT);
    const bool focused = GetFocus() == hwnd_;
    const Metrics& m = metrics_;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const RECT row = rowRect(i);
        if (row.bottom < clip.top || row.top > clip.bottom) continue;
        const Item& it = items_[i];
        RECT pill{row.left + m.gap, row.top + m.gap / 2, row.right - m.gap, row.bottom - m.gap / 2};
        RECT tr{pill.left + m.accentBarWidth + m.padding, row.top, pill.right - m.padding, row.bottom};
        const UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
        if (it.isHeader) {
            SelectObject(dc, headerFont_);
            SetTextColor(dc, theme_.textMuted);
            DrawTextW(dc, it.label.c_str(), -1, &tr, flags);
            continue;
        }
        if (i == selected_) {
            fillPill(dc, pill, focused ? theme_.selection : theme_.selectionInactive, m.cornerRadius);
            const int inset = (pill.bottom - pill.top) / 4;
            fillRect(dc, {pill.left, pill.top + inset, pill.left + m.accentBarWidth, pill.bottom - inset},
                     theme_.accent);
        } else if (i == pressed_) {
            fillPill(dc, pill, blend(theme_.hover, theme_.border, 60), m.cornerRadius);
        } else if (i == hot_) {
            fillPill(dc, pill, theme_.hover, m.cornerRadius);
        }
        if (focused && i == focus_) {
            outlinePill(dc, pill, theme_.accent, m.focusRingWidth, m.cornerRadius);
        }
        if (it.icon) {
            DrawIconEx(dc, tr.left, row.top + (m.sidebarItemHeight - m.iconPixelSize) / 2, it.icon,
                       m.iconPixelSize, m.iconPixelSize, 0, nullptr, DI_NORMAL);
        }
        tr.left += m.iconPixelSize + m.padding;
        SelectObject(dc, uiFont_);
        SetTextColor(dc, theme_.text);
        DrawTextW(dc, it.label.c_str(), -1, &tr, flags);
    }
}

LRESULT CALLBACK Sidebar::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    Sidebar* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<Sidebar*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Sidebar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->handleMessage(msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT Sidebar::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd_, &ps);
        const RECT& c = ps.rcPaint;
        const int w = c.right - c.left, h = c.bottom - c.top;
        if (w > 0 && h > 0) {
            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
            HGDIOBJ old = SelectObject(mem, bmp);
            SetViewportOrgEx(mem, -c.left, -c.top, nullptr);
            paint(mem, c);
            BitBlt(hdc, c.left, c.top, w, h, mem, c.left, c.top, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_SIZE:
        setScroll(scrollY_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE:
        if (!tracking_) {
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, hwnd_, 0};
            tracking_ = TrackMouseEvent(&t) != FALSE;
        }
        setHot(hitTest(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))));
        return 0;
    case WM_MOUSELEAVE:
        tracking_ = false;
        setHot(-1);
        return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd_);
        pressed_ = hitTest(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
        if (pressed_ >= 0) {
            SetCapture(hwnd_);
            const int old = focus_;
            focus_ = pressed_;
            invalidateItem(old);
            invalidateItem(pressed_);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        const int down = pressed_;
        pressed_ = -1;
        if (GetCapture() == hwnd_) ReleaseCapture();
        invalidateItem(down);
        if (down >= 0 && down == hitTest(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)))) {
            navigateTo(down);
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        setScroll(scrollY_ - GET_WHEEL_DELTA_WPARAM(wParam) * metrics_.sidebarItemHeight * 3 / WHEEL_DELTA);
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(hwnd_, &pt);
        setHot(hitTest(pt.x, pt.y));
        return 0;
    }
    case WM_CONTEXTMENU:
        unpinMenu(lParam);
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_KEYDOWN:
        if (wParam == VK_UP) { moveFocus(-1); return 0; }
        if (wParam == VK_DOWN) { moveFocus(1); return 0; }
        if (wParam == VK_RETURN) { navigateTo(focus_); return 0; }
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        invalidateItem(focus_);
        invalidateItem(selected_);
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

} // namespace fc::ui
