#include "ui/address_bar.hpp"

#include <commctrl.h>
#include <windowsx.h>
#include <shellapi.h>

#include <algorithm>
#include <utility>

namespace fc::ui {

namespace {

constexpr wchar_t kClassName[] = L"FcAddressBar";
constexpr wchar_t kEllipsis[] = L"...";

// "C:\a\b" gives {C:, C:\}, {a, C:\a}, {b, C:\a\b}. \\server\share stays one part.
std::vector<std::pair<std::wstring, Path>> splitPath(const Path& path)
{
    std::vector<std::pair<std::wstring, Path>> parts;
    size_t pos = 0;
    if (path.starts_with(L"\\\\")) {
        const size_t share = path.find_first_of(L"\\/", 2);
        pos = share == Path::npos ? path.size()
                                  : std::min(path.find_first_of(L"\\/", share + 1), path.size());
        parts.emplace_back(path.substr(0, pos), path.substr(0, pos));
    }
    while (pos < path.size()) {
        const size_t start = path.find_first_not_of(L"\\/", pos);
        if (start == Path::npos) {
            break;
        }
        const size_t end = std::min(path.find_first_of(L"\\/", start), path.size());
        const std::wstring label = path.substr(start, end - start);
        Path target = path.substr(0, end);
        if (start == 0 && label.size() == 2 && label[1] == L':') {
            target += L'\\'; // "C:" alone means the current folder on C:, not its root
        }
        parts.emplace_back(label, std::move(target));
        pos = end;
    }
    return parts;
}

void fill(HDC dc, const RECT& rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

int textWidth(HDC dc, const std::wstring& text)
{
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size);
    return static_cast<int>(size.cx);
}

constexpr wchar_t kSuggestClass[] = L"FcAddressSuggest";
constexpr UINT_PTR kSuggestTimer = 1;
constexpr UINT kDebounceMs = 150;
constexpr size_t kMaxSuggest = 8;
constexpr int kRowHeight = 26;

std::wstring expandEnv(const std::wstring& text)
{
    if (text.find(L'%') == std::wstring::npos) {
        return text;
    }
    const DWORD size = ExpandEnvironmentStringsW(text.c_str(), nullptr, 0); // includes the NUL
    if (size == 0) {
        return text;
    }
    std::wstring out(size, L'\0');
    ExpandEnvironmentStringsW(text.c_str(), out.data(), size);
    out.resize(size - 1);
    return out;
}

} // namespace

AddressBar::~AddressBar()
{
    if (brush_ != nullptr) {
        DeleteObject(brush_);
    }
    if (chevronFont_ != nullptr) {
        DeleteObject(chevronFont_);
    }
}

Result<void> AddressBar::create(HWND parent, HINSTANCE instance)
{
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &AddressBar::wndProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kClassName;
    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return Fail(ErrorCode::IoError, L"Registering the address bar class failed", GetLastError());
    }

    hwnd_ = CreateWindowExW(0, kClassName, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                            0, 0, 0, 0, parent, nullptr, instance, this);
    if (hwnd_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the address bar failed", GetLastError());
    }
    edit_ = CreateWindowExW(0, WC_EDITW, L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd_, nullptr,
                            instance, nullptr);
    if (edit_ == nullptr) {
        return Fail(ErrorCode::IoError, L"Creating the address bar text box failed", GetLastError());
    }
    SetWindowSubclass(edit_, &AddressBar::editProc, 1, reinterpret_cast<DWORD_PTR>(this));
    setTheme(theme_);
    return Ok();
}

void AddressBar::setBounds(const RECT& bounds)
{
    if (hwnd_ != nullptr) {
        MoveWindow(hwnd_, bounds.left, bounds.top, bounds.right - bounds.left,
                   bounds.bottom - bounds.top, TRUE);
    }
}

void AddressBar::setPath(const Path& path)
{
    if (path == path_) {
        return; // a background refresh must not interrupt typing
    }
    path_ = path;
    crumbs_.clear();
    if (isRecycleBin(path_)) {
        crumbs_.push_back({L"Recycle Bin", path_});
    } else {
        for (auto& [label, target] : splitPath(path_)) {
            crumbs_.push_back({std::move(label), std::move(target)});
        }
    }
    hot_ = kNone;
    pressed_ = kIdle;
    if (editing()) {
        leaveEdit();
    }
    layout();
}

void AddressBar::setTheme(const Theme& theme)
{
    theme_ = theme;
    if (brush_ != nullptr) {
        DeleteObject(brush_);
    }
    brush_ = CreateSolidBrush(theme_.background);
    if (hwnd_ != nullptr) {
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
}

HBRUSH AddressBar::ctlColor(HDC dc) const
{
    if (brush_ == nullptr) {
        return nullptr;
    }
    SetTextColor(dc, theme_.text);
    SetBkColor(dc, theme_.background);
    return brush_;
}

int AddressBar::scale(int value) const
{
    const UINT dpi = GetDpiForWindow(hwnd_);
    return MulDiv(value, dpi != 0 ? static_cast<int>(dpi) : 96, 96);
}

bool AddressBar::editing() const
{
    return edit_ != nullptr && (GetWindowLongPtrW(edit_, GWL_STYLE) & WS_VISIBLE) != 0;
}

void AddressBar::beginEdit()
{
    if (!editing()) {
        SetWindowTextW(edit_, path_.c_str());
        ShowWindow(edit_, SW_SHOW);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    SetFocus(edit_);
    SendMessageW(edit_, EM_SETSEL, 0, -1);
}

void AddressBar::leaveEdit()
{
    // The main window passes focus to the file list; WM_KILLFOCUS then hides the edit box.
    SetFocus(GetParent(hwnd_));
}

void AddressBar::submit()
{
    closeSuggest();
    const int length = GetWindowTextLengthW(edit_);
    std::wstring text(static_cast<size_t>(length), L'\0');
    GetWindowTextW(edit_, text.data(), length + 1);

    const size_t first = text.find_first_not_of(L" \t");
    if (first == std::wstring::npos) {
        leaveEdit();
        return;
    }
    const Path path = expandEnv(text.substr(first, text.find_last_not_of(L" \t") - first + 1));
    const auto fail = [&](const std::wstring& message) {
        if (onError) {
            reportingError_ = true;
            onError(message);
            reportingError_ = false;
            SetFocus(edit_); // let the user fix the typo
        }
    };
    if (_wcsicmp(path.c_str(), kRecycleBinPath) == 0 || _wcsicmp(path.c_str(), L"Recycle Bin") == 0) {
        leaveEdit();
        if (onNavigate) {
            onNavigate(Path(kRecycleBinPath));
        }
        return;
    }
    for (const wchar_t* shell : {L"cmd", L"powershell", L"wt"}) {
        if (_wcsicmp(path.c_str(), shell) == 0) {
            const bool real = !path_.empty() && !isRecycleBin(path_) && !isThisPc(path_);
            const auto result = reinterpret_cast<INT_PTR>(
                ShellExecuteW(hwnd_, L"open", shell, nullptr, real ? path_.c_str() : nullptr, SW_SHOWNORMAL));
            if (result <= 32) {
                fail(std::wstring(L"Could not start ") + shell);
                return;
            }
            leaveEdit();
            return;
        }
    }

    // shortcut: checked on the UI thread; a slow network path can stall here until reads move to a worker.
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        fail(L"Folder not found: " + path);
        return;
    }
    leaveEdit();
    if (onNavigate) {
        onNavigate(path);
    }
}

void AddressBar::scheduleSuggest()
{
    closeSuggest(); // a stale list must never be accepted
    SetTimer(hwnd_, kSuggestTimer, kDebounceMs, nullptr); // restarts the debounce
}

void AddressBar::closeSuggest()
{
    KillTimer(hwnd_, kSuggestTimer);
    if (suggest_ != nullptr) {
        ShowWindow(suggest_, SW_HIDE);
    }
    items_.clear();
    suggestSel_ = -1;
}

// Reads one directory: the typed parent, filtered by the typed prefix.
void AddressBar::showSuggest()
{
    if (!editing()) {
        return;
    }
    const int length = GetWindowTextLengthW(edit_);
    std::wstring text(static_cast<size_t>(length), L'\0');
    GetWindowTextW(edit_, text.data(), length + 1);
    const size_t cut = text.find_last_of(L"\\/");
    if (cut == std::wstring::npos) {
        return;
    }
    suggestParent_ = text.substr(0, cut + 1);
    const std::wstring parent = expandEnv(suggestParent_);
    // shortcut: no suggestions on network paths (the read could block), until it runs through the job pattern.
    if (parent.starts_with(L"\\\\") ||
        (parent.size() >= 2 && parent[1] == L':' &&
         GetDriveTypeW((parent.substr(0, 2) + L"\\").c_str()) == DRIVE_REMOTE)) {
        return;
    }

    WIN32_FIND_DATAW data{};
    const HANDLE find = FindFirstFileExW((parent + text.substr(cut + 1) + L"*").c_str(), FindExInfoBasic,
                                         &data, FindExSearchLimitToDirectories, nullptr, 0);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
            (data.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) == 0 && wcscmp(data.cFileName, L".") != 0 &&
            wcscmp(data.cFileName, L"..") != 0) {
            items_.emplace_back(data.cFileName);
        }
    } while (items_.size() < kMaxSuggest && FindNextFileW(find, &data));
    FindClose(find);
    if (items_.empty()) {
        return;
    }

    if (suggest_ == nullptr) {
        const auto instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(hwnd_, GWLP_HINSTANCE));
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &AddressBar::suggestProc;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.lpszClassName = kSuggestClass;
        RegisterClassExW(&windowClass); // fails harmlessly if it already exists
        CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kSuggestClass, L"", WS_POPUP, 0, 0, 0, 0,
                        GetAncestor(hwnd_, GA_ROOT), nullptr, instance, this); // suggest_ is set in WM_NCCREATE
        if (suggest_ == nullptr) {
            items_.clear();
            return;
        }
    }
    RECT client{};
    GetClientRect(hwnd_, &client);
    POINT corner{0, client.bottom};
    ClientToScreen(hwnd_, &corner);
    SetWindowPos(suggest_, HWND_TOP, corner.x, corner.y, client.right,
                 static_cast<int>(items_.size()) * scale(kRowHeight) + 2, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(suggest_, nullptr, FALSE);
}

void AddressBar::moveSuggest(int delta)
{
    const int count = static_cast<int>(items_.size());
    suggestSel_ = suggestSel_ < 0 ? (delta > 0 ? 0 : count - 1) : (suggestSel_ + delta + count) % count;
    InvalidateRect(suggest_, nullptr, FALSE);
}

// Completes the edit text with the selected (else first) folder; the change then lists its subfolders.
void AddressBar::acceptSuggest()
{
    const std::wstring text = suggestParent_ + items_[static_cast<size_t>(std::max(suggestSel_, 0))] + L'\\';
    SetWindowTextW(edit_, text.c_str());
    SendMessageW(edit_, EM_SETSEL, text.size(), text.size());
}

void AddressBar::paintSuggest()
{
    PAINTSTRUCT ps{};
    const HDC dc = BeginPaint(suggest_, &ps);
    RECT client{};
    GetClientRect(suggest_, &client);
    fill(dc, client, theme_.surfaceRaised);
    SelectObject(dc, font_ != nullptr ? font_ : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, theme_.text);
    const int row = scale(kRowHeight);
    for (size_t i = 0; i < items_.size(); ++i) {
        RECT rect{1, static_cast<LONG>(i) * row + 1, client.right - 1, static_cast<LONG>(i + 1) * row + 1};
        if (static_cast<int>(i) == suggestSel_) {
            fill(dc, rect, theme_.selection);
        }
        rect.left += scale(8);
        DrawTextW(dc, items_[i].c_str(), -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    SetDCBrushColor(dc, theme_.border);
    FrameRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    EndPaint(suggest_, &ps);
}

LRESULT CALLBACK AddressBar::suggestProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE) {
        auto* created = static_cast<AddressBar*>(reinterpret_cast<const CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(created));
        created->suggest_ = hwnd;
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    auto* self = reinterpret_cast<AddressBar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    switch (message) {
    case WM_PAINT:
        self->paintSuggest();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE; // the edit box keeps focus, so it does not hide itself
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN: {
        const int row = (GET_Y_LPARAM(lParam) - 1) / self->scale(kRowHeight);
        if (row >= 0 && row < static_cast<int>(self->items_.size())) {
            if (row != self->suggestSel_) {
                self->suggestSel_ = row;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (message == WM_LBUTTONDOWN) {
                self->acceptSuggest();
            }
        }
        return 0;
    }
    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->suggest_ = nullptr;
        break;
    default:
        break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void AddressBar::layout()
{
    if (hwnd_ == nullptr) {
        return;
    }
    RECT client{};
    GetClientRect(hwnd_, &client);

    const HDC dc = GetDC(hwnd_);
    const HGDIOBJ oldFont = SelectObject(dc, font_ != nullptr ? font_ : GetStockObject(DEFAULT_GUI_FONT));
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);

    const int inset = scale(4);
    const int padding = scale(8);
    const int separator = scale(16);
    const int emptySpace = scale(40); // always left free, so there is somewhere to click
    const int overflowWidth = textWidth(dc, kEllipsis) + 2 * padding;
    const int available = static_cast<int>(client.right) - 2 * inset - emptySpace;

    std::vector<int> widths;
    int total = 0;
    for (const Crumb& crumb : crumbs_) {
        widths.push_back(textWidth(dc, crumb.label) + 2 * padding);
        total += widths.back() + (widths.size() > 1 ? separator : 0);
    }
    SelectObject(dc, oldFont);
    ReleaseDC(hwnd_, dc);

    firstVisible_ = 0;
    int needed = total;
    while (firstVisible_ + 1 < crumbs_.size() && needed > available) {
        total -= widths[firstVisible_] + separator;
        ++firstVisible_;
        needed = total + overflowWidth + separator;
    }

    const LONG top = inset;
    const LONG bottom = client.bottom - inset;
    int x = inset;
    overflowRect_ = {};
    if (firstVisible_ > 0) {
        overflowRect_ = {x, top, x + overflowWidth, bottom};
        x += overflowWidth + separator;
    }
    for (size_t i = 0; i < crumbs_.size(); ++i) {
        crumbs_[i].rect = {};
        if (i < firstVisible_) {
            continue;
        }
        // Only a single very long name can be wider than the room left; it gets an ellipsis.
        const int room = std::max(static_cast<int>(client.right) - inset - emptySpace - x, 0);
        const int width = std::min(widths[i], room);
        crumbs_[i].rect = {x, top, x + width, bottom};
        x += width + separator;
    }

    const int editHeight = std::min(static_cast<int>(metrics.tmHeight), static_cast<int>(client.bottom));
    MoveWindow(edit_, padding, (client.bottom - editHeight) / 2,
               std::max(static_cast<int>(client.right) - 2 * padding, 0), editHeight, TRUE);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void AddressBar::paint()
{
    PAINTSTRUCT ps{};
    const HDC screen = BeginPaint(hwnd_, &ps);
    RECT client{};
    GetClientRect(hwnd_, &client);
    const HDC dc = CreateCompatibleDC(screen);
    const HBITMAP bitmap = CreateCompatibleBitmap(screen, client.right, client.bottom);
    const int saved = SaveDC(dc);
    SelectObject(dc, bitmap);
    SetBkMode(dc, TRANSPARENT);
    fill(dc, client, theme_.background);

    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    if (dpi != chevronDpi_) {
        if (chevronFont_ != nullptr) {
            DeleteObject(chevronFont_);
        }
        chevronFont_ = createIconFont(MulDiv(dpi, 5, 8)); // small chevrons
        chevronDpi_ = dpi;
    }

    if (!editing()) {
        const HFONT textFont = font_ != nullptr ? font_
            : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        const auto drawButton = [&](int id, RECT rect, const wchar_t* label) {
            if (id == hot_) {
                SelectObject(dc, GetStockObject(DC_BRUSH));
                SelectObject(dc, GetStockObject(DC_PEN));
                const COLORREF color = pressed_ == id ? blend(theme_.hover, theme_.text, 8) : theme_.hover;
                SetDCBrushColor(dc, color);
                SetDCPenColor(dc, color);
                RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, scale(8), scale(8));
            }
            SelectObject(dc, textFont);
            SetTextColor(dc, theme_.text);
            InflateRect(&rect, -scale(8), 0);
            DrawTextW(dc, label, -1, &rect,
                      DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        };
        const auto drawChevron = [&](const RECT& before) {
            RECT rect{before.right, before.top, before.right + scale(16), before.bottom};
            SelectObject(dc, chevronFont_);
            SetTextColor(dc, theme_.textMuted);
            DrawTextW(dc, L"\xE76C", 1, &rect, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        };
        if (firstVisible_ > 0) {
            drawButton(kOverflow, overflowRect_, kEllipsis);
            drawChevron(overflowRect_);
        }
        for (size_t i = firstVisible_; i < crumbs_.size(); ++i) {
            drawButton(static_cast<int>(i), crumbs_[i].rect, crumbs_[i].label.c_str());
            if (i + 1 < crumbs_.size()) {
                drawChevron(crumbs_[i].rect);
            }
        }
    }

    SetDCBrushColor(dc, editing() ? theme_.accent : theme_.border);
    FrameRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));

    BitBlt(screen, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
    RestoreDC(dc, saved);
    DeleteObject(bitmap);
    DeleteDC(dc);
    EndPaint(hwnd_, &ps);
}

int AddressBar::hitTest(POINT point) const
{
    if (PtInRect(&overflowRect_, point)) {
        return kOverflow;
    }
    for (size_t i = firstVisible_; i < crumbs_.size(); ++i) {
        if (PtInRect(&crumbs_[i].rect, point)) {
            return static_cast<int>(i);
        }
    }
    return kNone;
}

void AddressBar::setHot(int hot)
{
    if (hot != hot_) {
        hot_ = hot;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// The menu is drawn by us (WM_MEASUREITEM / WM_DRAWITEM) so it follows the theme.
void AddressBar::showOverflowMenu()
{
    // A copy: the path can change while the menu is open.
    const std::vector<Crumb> hidden(crumbs_.begin(),
                                    crumbs_.begin() + static_cast<std::ptrdiff_t>(firstVisible_));
    const HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }
    for (size_t i = hidden.size(); i-- > 0;) { // nearest parent first, as in Explorer
        AppendMenuW(menu, MF_OWNERDRAW, i + 1, reinterpret_cast<LPCWSTR>(&hidden[i].label));
    }
    const HBRUSH background = CreateSolidBrush(theme_.surfaceRaised);
    MENUINFO info{};
    info.cbSize = sizeof(info);
    info.fMask = MIM_BACKGROUND;
    info.hbrBack = background;
    SetMenuInfo(menu, &info);

    POINT corner{overflowRect_.left, overflowRect_.bottom};
    ClientToScreen(hwnd_, &corner);
    const int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                      corner.x, corner.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
    DeleteObject(background);
    setHot(kNone);
    if (choice > 0 && onNavigate) {
        onNavigate(hidden[static_cast<size_t>(choice - 1)].path);
    }
}

LRESULT CALLBACK AddressBar::wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    AddressBar* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<AddressBar*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<AddressBar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    return self->onMessage(message, wParam, lParam);
}

LRESULT AddressBar::onMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT:
        paint();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        layout();
        return 0;
    case WM_SETFONT:
        font_ = reinterpret_cast<HFONT>(wParam);
        SendMessageW(edit_, WM_SETFONT, wParam, lParam);
        layout();
        return 0;
    case WM_CTLCOLOREDIT:
        if (const HBRUSH brush = ctlColor(reinterpret_cast<HDC>(wParam))) {
            return reinterpret_cast<LRESULT>(brush);
        }
        break;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&track);
        setHot(hitTest({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)}));
        return 0;
    }
    case WM_MOUSELEAVE:
        setHot(kNone);
        return 0;
    case WM_LBUTTONDOWN:
        pressed_ = hitTest({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        const int pressed = std::exchange(pressed_, kIdle);
        InvalidateRect(hwnd_, nullptr, FALSE);
        if (pressed != hitTest({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)})) {
            return 0;
        }
        if (pressed == kNone) {
            beginEdit();
        } else if (pressed == kOverflow) {
            showOverflowMenu();
        } else if (onNavigate) {
            const Path target = crumbs_[static_cast<size_t>(pressed)].path; // crumbs may be replaced
            onNavigate(target);
        }
        return 0;
    }
    case WM_COMMAND:
        // editing() is false while beginEdit() fills the text, so opening the bar reads nothing.
        if (HIWORD(wParam) == EN_CHANGE && reinterpret_cast<HWND>(lParam) == edit_ && editing()) {
            scheduleSuggest();
        }
        return 0;
    case WM_TIMER:
        if (wParam == kSuggestTimer) {
            KillTimer(hwnd_, kSuggestTimer);
            showSuggest();
        }
        return 0;
    case WM_MEASUREITEM: {
        auto* item = reinterpret_cast<MEASUREITEMSTRUCT*>(lParam);
        if (item->CtlType != ODT_MENU) {
            break;
        }
        const HDC dc = GetDC(hwnd_);
        const HGDIOBJ old = SelectObject(dc, font_ != nullptr ? font_ : GetStockObject(DEFAULT_GUI_FONT));
        const auto& label = *reinterpret_cast<const std::wstring*>(item->itemData);
        item->itemWidth = static_cast<UINT>(textWidth(dc, label) + scale(32));
        item->itemHeight = static_cast<UINT>(scale(30));
        SelectObject(dc, old);
        ReleaseDC(hwnd_, dc);
        return TRUE;
    }
    case WM_DRAWITEM: {
        const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        if (item->CtlType != ODT_MENU) {
            break;
        }
        const int saved = SaveDC(item->hDC);
        fill(item->hDC, item->rcItem,
             (item->itemState & ODS_SELECTED) != 0 ? theme_.selection : theme_.surfaceRaised);
        SelectObject(item->hDC, font_ != nullptr ? font_ : GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(item->hDC, TRANSPARENT);
        SetTextColor(item->hDC, theme_.text);
        RECT text = item->rcItem;
        text.left += scale(16);
        const auto& label = *reinterpret_cast<const std::wstring*>(item->itemData);
        DrawTextW(item->hDC, label.c_str(), -1, &text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        RestoreDC(item->hDC, saved);
        return TRUE;
    }
    default:
        break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

LRESULT CALLBACK AddressBar::editProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                      UINT_PTR subclassId, DWORD_PTR refData)
{
    auto* self = reinterpret_cast<AddressBar*>(refData);
    switch (message) {
    case WM_KEYDOWN:
        if (wParam == VK_RETURN) {
            if (self->suggestOpen() && self->suggestSel_ >= 0) {
                self->acceptSuggest();
            }
            self->submit();
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            if (self->suggestOpen()) {
                self->closeSuggest();
            } else {
                self->leaveEdit();
            }
            return 0;
        }
        if (self->suggestOpen()) {
            if (wParam == VK_DOWN || wParam == VK_UP) {
                self->moveSuggest(wParam == VK_DOWN ? 1 : -1);
                return 0;
            }
            if (wParam == VK_TAB) {
                self->acceptSuggest();
                return 0;
            }
        }
        break;
    case WM_SYSKEYUP:
        if (wParam == VK_MENU) {
            return 0; // releasing Alt after Alt+D must not start menu mode
        }
        break;
    case WM_CHAR:
        if (wParam == L'\r' || wParam == VK_ESCAPE || (wParam == L'\t' && self->suggestOpen())) {
            return 0; // no beep
        }
        break;
    case WM_KILLFOCUS: {
        const LRESULT result = DefSubclassProc(hwnd, message, wParam, lParam);
        self->closeSuggest();
        if (!self->reportingError_) {
            ShowWindow(hwnd, SW_HIDE);
            InvalidateRect(self->hwnd_, nullptr, FALSE);
        }
        return result;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, &AddressBar::editProc, subclassId);
        self->edit_ = nullptr;
        break;
    default:
        break;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

} // namespace fc::ui
