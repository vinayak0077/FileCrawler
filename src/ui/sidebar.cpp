#include "ui/sidebar.hpp"

#include "ui/icon_pack.hpp"

#include <commctrl.h>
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

// After a toggle at `row` changed the row count by `delta`, keeps an index pointing at the same row.
void shiftAfterToggle(int& idx, int row, int delta, int removedFallback)
{
    if (idx <= row) return;
    if (delta >= 0) idx += delta;
    else idx = idx <= row - delta ? removedFallback : idx + delta;
}

} // namespace

Sidebar::~Sidebar()
{
    if (hwnd_ && IsWindow(hwnd_)) {
        DestroyWindow(hwnd_);
    }
    destroyIcons(0);
    destroyDriveIcons();
    if (folderIcon_) DestroyIcon(folderIcon_);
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
        return Fail(ErrorCode::IoError, L"Sidebar window creation failed", GetLastError());
    }
    tip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, hwnd_, nullptr, instance, nullptr);
    if (tip_) {
        TOOLINFOW tool{sizeof(tool)};
        tool.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
        tool.hwnd = hwnd_;
        tool.uId = reinterpret_cast<UINT_PTR>(hwnd_);
        tool.lpszText = tipText_.data();
        SendMessageW(tip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
        // Use the app palette even with visual styles enabled.
        SendMessageW(tip_, TTM_SETWINDOWTHEME, 0, reinterpret_cast<LPARAM>(L""));
        setTheme(theme_);
    }
    return Ok();
}

void Sidebar::updateTip()
{
    if (!tip_) return;
    TOOLINFOW tool{sizeof(tool)};
    tool.hwnd = hwnd_;
    tool.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
    tool.uId = reinterpret_cast<UINT_PTR>(hwnd_);
    SendMessageW(tip_, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&tool));
    tipText_.clear();
    if (compact_ && hot_ >= 0 && hot_ < rowCount() && !isHeaderRow(hot_)) {
        if (hot_ < static_cast<int>(knownCount_)) tipText_ = items_[hot_].label;
        else if (hot_ < static_cast<int>(items_.size())) tipText_ = pathOfRow(hot_);
        else tipText_ = drives_[hot_ - items_.size()].label;
    }
    if (tipText_.empty()) return;
    tool.lpszText = tipText_.data();
    SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&tool));
    SendMessageW(tip_, TTM_SETMAXTIPWIDTH, 0, MulDiv(440, dpi_, 96));
    TRACKMOUSEEVENT hover{sizeof(hover), TME_HOVER, hwnd_, 250};
    TrackMouseEvent(&hover);
}

void Sidebar::updateShape()
{
    if (!hwnd_) return;
    RECT c{};
    GetClientRect(hwnd_, &c);
    if (shapeWidth_ == c.right && shapeHeight_ == c.bottom && shapeDpi_ == dpi_) return;
    shapeWidth_ = c.right;
    shapeHeight_ = c.bottom;
    shapeDpi_ = dpi_;
    const int d = MulDiv(28, dpi_, 96);
    HRGN shape = compact_ ? CreateRoundRectRgn(0, 0, c.right + 1, c.bottom + 1, d, d) : nullptr;
    if (!SetWindowRgn(hwnd_, shape, TRUE) && shape) DeleteObject(shape);
}

void Sidebar::setCompact(bool compact)
{
    if (compact_ == compact) return;
    compact_ = compact;
    shapeWidth_ = -1;
    updateShape();
    updateSelection();
    focus_ = selected_ >= 0 ? selected_ : (rowCount() > 1 ? 1 : -1);
    hot_ = pressed_ = -1;
    updateTip();
    setScroll(scrollY_);
    if (selected_ >= 0) ensureVisible(selected_);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Sidebar::setBounds(const RECT& b)
{
    if (hwnd_) MoveWindow(hwnd_, b.left, b.top, b.right - b.left, b.bottom - b.top, TRUE);
}

void Sidebar::setTheme(const Theme& theme)
{
    theme_ = theme;
    if (tip_) {
        SendMessageW(tip_, TTM_SETTIPBKCOLOR, theme_.surfaceRaised, 0);
        SendMessageW(tip_, TTM_SETTIPTEXTCOLOR, theme_.text, 0);
    }
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void Sidebar::setDpi(int dpi)
{
    dpi_ = dpi > 0 ? dpi : 96;
    metrics_ = scaledMetrics(dpi_);
    updateFonts();
    reloadIcons();
    updateShape();
    setScroll(scrollY_);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void Sidebar::setCurrentPath(const fc::Path& path)
{
    currentPath_ = path;
    updateSelection();
    if (selected_ >= 0) focus_ = selected_;
    if (focus_ >= rowCount()) focus_ = rowCount() > 1 ? 1 : -1;
    if (hwnd_) {
        setScroll(scrollY_);
        if (selected_ >= 0) ensureVisible(selected_);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void Sidebar::refreshDrives()
{
    destroyIcons(quickCount_);
    items_.resize(quickCount_);
    appendDrives(); // rebuilds the tree roots, so expanded folders collapse
    hot_ = pressed_ = -1;
    updateTip();
    if (focus_ >= rowCount()) focus_ = rowCount() > 1 ? 1 : -1;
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
    items_.push_back({true, L"DRIVES", {}, nullptr}); // drives and their tree stay as they are
    hot_ = pressed_ = -1;
    updateTip();
    focus_ = items_.size() > 1 ? 1 : -1;
    updateSelection();
    setScroll(scrollY_);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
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
    headerFont_ = CreateFontW(-MulDiv(13, dpi_, 96), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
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
    HICON pc = IconPack::load(L"drive", metrics_.iconPixelSize);
    if (!pc) pc = folderIcon(L"C:\\");
    items_.push_back({false, L"This PC", fc::Path(fc::kThisPcPath), pc, L"drive"});
    HICON bin = IconPack::load(L"recycle_bin", metrics_.iconPixelSize);
    if (!bin) bin = folderIcon(L"C:\\");
    items_.push_back({false, L"Recycle Bin", fc::Path(fc::kRecycleBinPath), bin, L"recycle_bin"});
    knownCount_ = quickCount_ = items_.size();
    focus_ = items_.size() > 1 ? 1 : -1;
}

void Sidebar::appendDrives()
{
    items_.push_back({true, L"DRIVES", {}, nullptr});
    destroyDriveIcons();
    if (!folderIcon_) {
        folderIcon_ = IconPack::load(L"folder_a", metrics_.iconPixelSize);
        if (!folderIcon_) {
            SHSTOCKICONINFO si{};
            si.cbSize = sizeof(si);
            if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_SMALLICON, &si))) folderIcon_ = si.hIcon;
        }
    }
    std::vector<fc::Path> roots;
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
        drives_.push_back({letter, std::wstring(name) + L" (" + std::wstring(1, letter) + L":)", icon, iconName});
        roots.push_back(root);
    }
    tree_.setRoots(roots);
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
    for (Drive& d : drives_) {
        if (HICON icon = IconPack::load(d.iconName, metrics_.iconPixelSize)) {
            if (d.icon) DestroyIcon(d.icon);
            d.icon = icon;
        }
    }
    if (HICON icon = IconPack::load(L"folder_a", metrics_.iconPixelSize)) {
        if (folderIcon_) DestroyIcon(folderIcon_);
        folderIcon_ = icon;
    }
}

void Sidebar::updateSelection()
{
    selected_ = -1;
    const auto matchItems = [this] {
        for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
            if (!items_[i].isHeader && samePath(items_[i].path, currentPath_)) {
                selected_ = i;
                return true;
            }
        }
        return false;
    };
    if (!navFromTree_ && matchItems()) return;
    if (compact_) {
        // Prefer exact pins and known folders, then mark the containing drive.
        if (currentPath_.size() >= 2 && currentPath_[1] == L':') {
            for (size_t i = 0; i < drives_.size(); ++i) {
                if (CompareStringOrdinal(&drives_[i].letter, 1, currentPath_.c_str(), 1, TRUE) == CSTR_EQUAL) {
                    selected_ = static_cast<int>(items_.size() + i);
                    return;
                }
            }
        }
        if (navFromTree_) matchItems();
        return;
    }
    if (!currentPath_.empty()) {
        // Select the row only if it is already visible. The tree no longer expands itself to follow the
        // current folder; the user opens branches with the chevron or the arrow keys.
        const int count = static_cast<int>(tree_.rows().size());
        for (int row = 0; row < count; ++row) {
            if (samePath(tree_.pathOf(row), currentPath_)) {
                selected_ = static_cast<int>(items_.size()) + row;
                return;
            }
        }
    }
    if (navFromTree_) matchItems();
}

RECT Sidebar::rowRect(int index) const
{
    RECT c{};
    GetClientRect(hwnd_, &c);
    const int top = topPadding() + index * metrics_.sidebarItemHeight - scrollY_;
    return {0, top, c.right, top + metrics_.sidebarItemHeight};
}

int Sidebar::hitTest(int, int y) const
{
    const int rel = y + scrollY_ - topPadding();
    if (rel < 0) return -1;
    const int i = rel / metrics_.sidebarItemHeight;
    return (i < rowCount() && !isHeaderRow(i)) ? i : -1;
}

int Sidebar::maxScroll() const
{
    RECT c{};
    GetClientRect(hwnd_, &c);
    const int content = metrics_.padding + topPadding() + rowCount() * metrics_.sidebarItemHeight;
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
    updateTip();
    invalidateItem(old);
    invalidateItem(index);
}

void Sidebar::moveFocus(int dir)
{
    int i = focus_ + dir;
    while (i >= 0 && i < rowCount() && isHeaderRow(i)) i += dir;
    if (i < 0 || i >= rowCount()) return;
    focusRow(i);
}

void Sidebar::focusRow(int index)
{
    const int old = focus_;
    focus_ = index;
    invalidateItem(old);
    invalidateItem(index);
    ensureVisible(index);
}

// Right: expand, or step into the first child. Left: collapse, or step to the parent.
void Sidebar::moveHorizontal(int dir)
{
    if (compact_) return;
    const int base = static_cast<int>(items_.size());
    const std::vector<FolderNode>& rows = tree_.rows();
    const int t = focus_ - base;
    if (t < 0 || t >= static_cast<int>(rows.size())) return;
    const FolderNode& n = rows[t];
    if (dir > 0) {
        if (!n.hasChildren) return;
        if (!n.expanded) toggleRow(focus_);
        else if (t + 1 < static_cast<int>(rows.size()) && rows[t + 1].depth > n.depth) focusRow(focus_ + 1);
    } else {
        if (n.expanded) toggleRow(focus_);
        else if (n.parent >= 0) focusRow(base + n.parent);
    }
}

void Sidebar::toggleRow(int index)
{
    const int t = index - static_cast<int>(items_.size());
    const int before = static_cast<int>(tree_.rows().size());
    if (t < 0 || t >= before) return;
    tree_.toggle(t); // one directory read on first expand; collapse frees the subtree
    const int delta = static_cast<int>(tree_.rows().size()) - before;
    if (delta != 0) {
        shiftAfterToggle(selected_, index, delta, -1);
        shiftAfterToggle(focus_, index, delta, index);
        hot_ = pressed_ = -1;
        updateTip();
        setScroll(scrollY_);
    }
    RECT r = rowRect(index), c{};
    GetClientRect(hwnd_, &c);
    r.bottom = c.bottom;
    InvalidateRect(hwnd_, &r, FALSE);
}

bool Sidebar::onChevron(int index, int x) const
{
    if (compact_) return false;
    const int t = index - static_cast<int>(items_.size());
    if (t < 0 || t >= static_cast<int>(tree_.rows().size())) return false;
    const FolderNode& n = tree_.rows()[t];
    if (!n.hasChildren) return false;
    const int left = metrics_.gap + metrics_.accentBarWidth + metrics_.padding + n.depth * metrics_.iconPixelSize;
    return x >= left && x < left + metrics_.iconPixelSize;
}

fc::Path Sidebar::pathOfRow(int index) const
{
    const int base = static_cast<int>(items_.size());
    if (index < base) return items_[index].path;
    if (compact_) return fc::Path{drives_[index - base].letter, L':', L'\\'};
    return tree_.pathOf(index - base);
}

const Sidebar::Drive* Sidebar::driveFor(const std::wstring& root) const
{
    if (root.empty()) return nullptr;
    for (const Drive& d : drives_)
        if (d.letter == root[0]) return &d;
    return nullptr;
}

void Sidebar::destroyDriveIcons()
{
    for (Drive& d : drives_)
        if (d.icon) DestroyIcon(d.icon);
    drives_.clear();
}

// Folder names only. Hidden/system folders ($RECYCLE.BIN, System Volume Information, AppData) are skipped,
// like Explorer's default. One enumeration per expand; names are sorted once here.
bool Sidebar::loadFolders(const fc::Path& folder, std::vector<std::wstring>& names)
{
    fc::Path pattern = folder;
    if (!pattern.empty() && pattern.back() != L'\\') pattern += L'\\';
    pattern += L'*';
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd, FindExSearchLimitToDirectories, nullptr,
                                FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
        if (fd.cFileName[0] == L'.' && (!fd.cFileName[1] || (fd.cFileName[1] == L'.' && !fd.cFileName[2]))) continue;
        names.emplace_back(fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(names.begin(), names.end(), [](const std::wstring& a, const std::wstring& b) {
        return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    });
    return true;
}

void Sidebar::navigateTo(int index)
{
    if (index < 0 || index >= rowCount() || isHeaderRow(index) || !onNavigate) return;
    navFromTree_ = index >= static_cast<int>(items_.size());
    const fc::Path target = pathOfRow(index); // copy: the callback can reach setCurrentPath() and move rows
    onNavigate(target);
    navFromTree_ = false;
}

void Sidebar::paint(HDC dc, const RECT& clip)
{
    RECT client{};
    GetClientRect(hwnd_, &client);
    if(theme_.glass) frostSurface(dc,client,theme_);
    else fillRect(dc, client, theme_.surface);
    SetBkMode(dc, TRANSPARENT);
    const bool focused = GetFocus() == hwnd_;
    const Metrics& m = metrics_;
    const int base = static_cast<int>(items_.size());
    const std::vector<FolderNode>& nodes = tree_.rows();
    // Only rows that intersect the dirty rect.
    const int first = (std::max<int>)(0, (clip.top + scrollY_ - topPadding()) / m.sidebarItemHeight);
    const int last = (std::min<int>)(rowCount() - 1, (clip.bottom + scrollY_ - topPadding()) / m.sidebarItemHeight);
    HPEN chevronPen = CreatePen(PS_SOLID, (std::max)(1, dpi_ / 96), theme_.textMuted);
    HGDIOBJ oldPen = SelectObject(dc, chevronPen);
    for (int i = first; i <= last; ++i) {
        const RECT row = rowRect(i);
        const FolderNode* node = !compact_ && i >= base ? &nodes[i - base] : nullptr;
        const Item* it = i < base ? &items_[i] : nullptr;
        RECT pill{row.left + m.gap, row.top + m.gap / 2, row.right - m.gap, row.bottom - m.gap / 2};
        if (compact_) {
            const LONG inset = (row.right - m.sidebarItemHeight) / 2;
            pill.left = inset;
            pill.right = row.right - inset;
        }
        RECT tr{pill.left + m.accentBarWidth + m.padding, row.top, pill.right - m.padding, row.bottom};
        const UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
        if (it && it->isHeader) {
            if (compact_) {
                const LONG mid = (row.top + row.bottom) / 2;
                if (i != 0) fillRect(dc, {m.padding, mid, row.right - m.padding, mid + 1}, theme_.border);
                continue;
            }
            SelectObject(dc, headerFont_);
            SetTextColor(dc, theme_.textMuted);
            DrawTextW(dc, it->label.c_str(), -1, &tr, flags);
            continue;
        }
        const bool active = i == selected_;
        const LONG cy = (row.top + row.bottom) / 2;
        if (active) {
            fillPill(dc, pill, blend(theme_.surface, theme_.text, theme_.isDark ? 8 : 10), m.cornerRadius);
            // A small locator sits outside the compact tile, away from the drive glyph.
            const LONG x = compact_ ? pill.left / 2 : pill.left + m.gap;
            const LONG half = m.gap;
            fillPill(dc, {x, cy - half, x + MulDiv(2, dpi_, 96), cy + half},
                     theme_.accent, m.focusRingWidth);
        } else if (i == pressed_) {
            fillPill(dc, pill, blend(theme_.hover, theme_.border, 60), m.cornerRadius);
        } else if (i == hot_) {
            fillPill(dc, pill, theme_.hover, m.cornerRadius);
        }
        if (focused && keyboardFocus_ && i == focus_) {
            outlinePill(dc, pill, theme_.textMuted, m.focusRingWidth, m.cornerRadius);
        }
        if (compact_ && i >= base) {
            // Plain type on the same centre line as the quick-access icons.
            SelectObject(dc, headerFont_);
            SetTextColor(dc, active || i == hot_ ? theme_.text : blend(theme_.textMuted, theme_.text, 56));
            const wchar_t letter = drives_[i - base].letter;
            RECT bounds = row;
            DrawTextW(dc, &letter, 1, &bounds, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
            continue;
        }
        HICON icon = nullptr;
        const std::wstring* label = nullptr;
        if (node) {
            if (!compact_) tr.left += node->depth * m.iconPixelSize;
            if (node->hasChildren) {
                const LONG cx = tr.left + m.iconPixelSize / 2;
                const int s = (std::max)(2, m.iconPixelSize / 4);
                const POINT right[3] = {{cx - s / 2, cy - s}, {cx + s / 2, cy}, {cx - s / 2, cy + s}};
                const POINT down[3] = {{cx - s, cy - s / 2}, {cx, cy + s / 2}, {cx + s, cy - s / 2}};
                Polyline(dc, node->expanded ? down : right, 3);
            }
            tr.left += m.iconPixelSize; // chevron column
            const Drive* d = node->depth == 0 ? driveFor(node->name) : nullptr;
            icon = d ? d->icon : folderIcon_;
            label = d ? &d->label : &node->name;
        } else {
            icon = it->icon;
            label = &it->label;
        }
        if (compact_) tr.left = (row.right - m.iconPixelSize) / 2;
        if (icon) {
            DrawIconEx(dc, tr.left, row.top + (m.sidebarItemHeight - m.iconPixelSize) / 2, icon,
                       m.iconPixelSize, m.iconPixelSize, 0, nullptr, DI_NORMAL);
        }
        if (compact_) {
            if (!icon && !label->empty()) {
                SelectObject(dc, uiFont_);
                SetTextColor(dc, theme_.text);
                DrawTextW(dc, label->c_str(), 1, &pill, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
            }
            continue;
        }
        tr.left += m.iconPixelSize + m.padding;
        SelectObject(dc, uiFont_);
        SetTextColor(dc, theme_.text);
        DrawTextW(dc, label->c_str(), -1, &tr, flags);
    }
    SelectObject(dc, oldPen);
    DeleteObject(chevronPen);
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
    case WM_DESTROY:
        if (tip_ && IsWindow(tip_)) DestroyWindow(tip_);
        tip_ = nullptr;
        return 0;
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
        setHot(-1);
        updateShape();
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
    case WM_MOUSEHOVER:
        if (tip_ && compact_ && hot_ >= 0 && hot_ < rowCount() && !tipText_.empty() && pressed_ < 0) {
            const RECT row = rowRect(hot_);
            POINT point{row.right + metrics_.padding, row.top};
            ClientToScreen(hwnd_, &point);
            TOOLINFOW tool{sizeof(tool)};
            tool.hwnd = hwnd_;
            tool.uId = reinterpret_cast<UINT_PTR>(hwnd_);
            tool.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
            SendMessageW(tip_, TTM_TRACKPOSITION, 0, MAKELPARAM(point.x, point.y));
            SendMessageW(tip_, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&tool));
        }
        return 0;
    case WM_MOUSELEAVE:
        tracking_ = false;
        setHot(-1);
        return 0;
    case WM_LBUTTONDOWN: {
        keyboardFocus_ = false;
        invalidateItem(focus_);
        setHot(-1);
        SetFocus(hwnd_);
        const int x = static_cast<short>(LOWORD(lParam));
        pressed_ = hitTest(x, static_cast<short>(HIWORD(lParam)));
        if (pressed_ >= 0 && onChevron(pressed_, x)) {
            const int row = pressed_;
            pressed_ = -1;
            focusRow(row);
            toggleRow(row);
            return 0;
        }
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
        if (!keyboardFocus_) {
            keyboardFocus_ = true;
            invalidateItem(focus_);
        }
        if (wParam == VK_UP) { moveFocus(-1); return 0; }
        if (wParam == VK_DOWN) { moveFocus(1); return 0; }
        if (wParam == VK_RETURN) { navigateTo(focus_); return 0; }
        if (wParam == VK_RIGHT) { moveHorizontal(1); return 0; }
        if (wParam == VK_LEFT) { moveHorizontal(-1); return 0; }
        break;
    case WM_SETFOCUS:
        keyboardFocus_ = (GetKeyState(VK_LBUTTON) & 0x8000) == 0;
        [[fallthrough]];
    case WM_KILLFOCUS:
        invalidateItem(focus_);
        invalidateItem(selected_);
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}

} // namespace fc::ui
