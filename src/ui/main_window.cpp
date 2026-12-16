#include "ui/main_window.hpp"
#include "ui/icon_pack.hpp"
#include "core/log.hpp"

#include <commctrl.h>
#include <dbt.h>
#include <shlobj.h>
#include <dwmapi.h>

#include <algorithm>

#include "platform/messages.hpp"
#include "platform/search_messages.hpp"

namespace fc::ui {

namespace {

constexpr wchar_t kClassName[] = L"FileCrawler.MainWindow";
constexpr int kDefaultWidth = 1100;
constexpr int kDefaultHeight = 700;
constexpr DWORD kDwmImmersiveDarkMode = 20; // DWMWA_USE_IMMERSIVE_DARK_MODE
constexpr DWORD kDwmSystemBackdropType = 38; // DWMWA_SYSTEMBACKDROP_TYPE
constexpr int kBackdropMica = 2;
constexpr DWORD kMicaMinBuild = 22621;

DWORD osBuildNumber()
{
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const auto getVersion = ntdll != nullptr
        ? reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"))
        : nullptr;
    OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    return getVersion != nullptr && getVersion(&info) == 0 ? info.dwBuildNumber : 0;
}

} // namespace

MainWindow::~MainWindow()
{
    if (hwnd_ != nullptr) {
        DestroyWindow(hwnd_);
    }
    if (font_ != nullptr) {
        DeleteObject(font_);
    }
}

Result<void> MainWindow::create(HINSTANCE instance)
{
    static const ATOM classAtom = [instance] {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = &MainWindow::windowProc;
        windowClass.hInstance = instance;
        windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1)); // assets/app.rc
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_WINDOW + 1));
        windowClass.lpszClassName = kClassName;
        return RegisterClassExW(&windowClass);
    }();
    if (classAtom == 0) {
        return Fail(ErrorCode::IoError, L"RegisterClassExW failed", GetLastError());
    }

    const int dpi = static_cast<int>(GetDpiForSystem());
    CreateWindowExW(0, kClassName, L"FileCrawler", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                    CW_USEDEFAULT, CW_USEDEFAULT,
                    MulDiv(kDefaultWidth, dpi, kBaseDpi), MulDiv(kDefaultHeight, dpi, kBaseDpi),
                    nullptr, nullptr, instance, this);
    if (hwnd_ == nullptr) {
        return Fail(ErrorCode::IoError, L"CreateWindowExW failed", GetLastError());
    }
    if (auto created = backButton_.create(hwnd_, instance, kCommandBack, L'\xE72B', L"Back"); !created.ok()) {
        return created.error();
    }
    if (auto created = forwardButton_.create(hwnd_, instance, kCommandForward, L'\xE72A', L"Forward");
        !created.ok()) {
        return created.error();
    }
    if (auto created = upButton_.create(hwnd_, instance, kCommandUp, L'\xE74A', L"Up"); !created.ok()) {
        return created.error();
    }
    if (auto created = settingsButton_.create(hwnd_, instance, kCommandSettings, L'\xE713', L"Settings");
        !created.ok()) {
        return created.error();
    }
    toolButton_ = CreateWindowExW(0, L"BUTTON", L"ProjectCrawler", WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0,
                                  hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCommandCrawlerSettings)),
                                  instance, nullptr);
    if (toolButton_ == nullptr) {
        return Fail(ErrorCode::IoError, L"CreateWindowExW failed for the tool button", GetLastError());
    }
    const auto makeOption = [this, instance](int id, const wchar_t* text) {
        return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 0, 0, hwnd_,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
    };
    copyOnlyButton_ = makeOption(kCommandCrawlerCopyOnly, L"Copy the map only");
    keepFileButton_ = makeOption(kCommandCrawlerKeepFile, L"Copy the map and save it in the project");
    if (copyOnlyButton_ == nullptr || keepFileButton_ == nullptr) {
        return Fail(ErrorCode::IoError, L"CreateWindowExW failed for the crawler options", GetLastError());
    }
    if (auto created = tabStrip_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    if (auto created = addressBar_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    if (auto created = searchBox_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    if (auto created = fileList_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    if (auto created = previewPane_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    if (auto created = commandBar_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    if (auto created = sidebar_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    if (auto created = statusBar_.create(hwnd_, instance); !created.ok()) {
        return created.error();
    }
    fileList_.onSelectionChanged = [this](const FileEntry* entry) {
        previewPane_.setSelection(entry);
        if (onSelectionChanged) {
            onSelectionChanged();
        }
    };
    fileList_.onTogglePreview = [this] { togglePreview(); };

    applyWindowChrome(Theme::dark());
    applyDpi();
    updateLayout();
    return Ok();
}

void MainWindow::show(int showCommand)
{
    ShowWindow(hwnd_, showCommand);
    UpdateWindow(hwnd_);
}

void MainWindow::setNavigationState(bool canBack, bool canForward, bool canUp)
{
    EnableWindow(backButton_.handle(), canBack);
    EnableWindow(forwardButton_.handle(), canForward);
    EnableWindow(upButton_.handle(), canUp);
}

void MainWindow::togglePreview()
{
    previewVisible_ = !previewVisible_;
    updateLayout();
    previewPane_.setVisible(previewVisible_);
}

void MainWindow::setSettingsVisible(bool visible)
{
    if (visible == settingsVisible_) {
        return;
    }
    settingsVisible_ = visible;
    styleSettingsButton();
    showCrawlerPage(false); // Settings always opens on the Tools list
    ShowWindow(toolButton_, visible ? SW_SHOW : SW_HIDE);
    const HWND list = fileList_.handle();
    if (visible) {
        // A disabled list cannot take focus, so Delete, F2 or Enter never act on unseen files.
        ShowWindow(list, SW_HIDE);
        EnableWindow(list, FALSE);
        SetFocus(hwnd_); // after disabling, or WM_SETFOCUS hands focus back to the list
        previewPane_.setVisible(false);
    } else {
        EnableWindow(list, TRUE);
        ShowWindow(list, SW_SHOW);
        previewPane_.setVisible(previewVisible_);
        if (GetFocus() == hwnd_) { // leave the search box and address bar alone
            SetFocus(list);
        }
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void MainWindow::showTools()
{
    setSettingsVisible(true);
    showCrawlerPage(false);
}

void MainWindow::showCrawlerPage(bool open)
{
    crawlerPage_ = open;
    SetWindowTextW(toolButton_, open ? L"Back to tools" : L"ProjectCrawler"); // also what screen readers say
    InvalidateRect(toolButton_, nullptr, TRUE);
    for (const HWND option : {copyOnlyButton_, keepFileButton_}) {
        ShowWindow(option, open ? SW_SHOW : SW_HIDE);
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void MainWindow::paintSettings(HDC dc, const RECT& page) const
{
    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    const int pad = MulDiv(kPadding * 2, dpi, kBaseDpi);
    SetDCBrushColor(dc, theme_.bg);
    FillRect(dc, &page, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    const HGDIOBJ oldFont = SelectObject(dc, font_ != nullptr ? font_ : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, theme_.text);
    RECT title{page.left + pad, page.top + pad, page.right - pad, page.bottom};
    DrawTextW(dc, crawlerPage_ ? L"Settings  >  ProjectCrawler" : L"Settings", -1, &title,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    SetTextColor(dc, theme_.textMuted);
    RECT section{title.left, page.top + MulDiv(56, dpi, kBaseDpi), title.right, page.bottom};
    DrawTextW(dc, crawlerPage_ ? L"WHEN THE SPIDER ICON IS CLICKED" : L"TOOLS", -1, &section,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

void MainWindow::drawToolButton(const DRAWITEMSTRUCT& item) const
{
    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    const auto scale = [dpi](int value) { return MulDiv(value, dpi, kBaseDpi); };
    const HDC dc = item.hDC;
    RECT r = item.rcItem;
    SetDCBrushColor(dc, (item.itemState & ODS_SELECTED) != 0 ? theme_.hover : theme_.surface);
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetDCBrushColor(dc, (item.itemState & ODS_FOCUS) != 0 ? theme_.accent : theme_.border);
    FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    r.left += scale(12);
    if (!crawlerPage_) {
        const int size = scale(32);
        if (const HICON icon = IconPack::load(L"project_crawler", size)) {
            DrawIconEx(dc, r.left, (r.top + r.bottom - size) / 2, icon, size, size, 0, nullptr, DI_NORMAL);
            DestroyIcon(icon);
        }
        r.left += size + scale(12);
    }
    const HGDIOBJ oldFont = SelectObject(dc, font_ != nullptr ? font_ : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, theme_.text);
    DrawTextW(dc, crawlerPage_ ? L"Back to tools" : L"ProjectCrawler", -1, &r,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

// A radio-button row: the chosen option has a filled dot.
void MainWindow::drawCrawlerOption(const DRAWITEMSTRUCT& item) const
{
    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    const auto scale = [dpi](int value) { return MulDiv(value, dpi, kBaseDpi); };
    const HDC dc = item.hDC;
    RECT r = item.rcItem;
    const bool chosen = (item.hwndItem == keepFileButton_) == crawlerKeepsFile_;
    SetDCBrushColor(dc, (item.itemState & ODS_SELECTED) != 0 ? theme_.hover : theme_.surface);
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetDCBrushColor(dc, (item.itemState & ODS_FOCUS) != 0 ? theme_.accent : theme_.border);
    FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));

    const int size = scale(14);
    const int left = r.left + scale(12);
    const int top = (r.top + r.bottom - size) / 2;
    const HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));
    const HGDIOBJ oldPen = SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, chosen ? theme_.accent : theme_.textMuted);
    SetDCBrushColor(dc, theme_.surface);
    Ellipse(dc, left, top, left + size, top + size);
    if (chosen) {
        const int inset = scale(4);
        SetDCBrushColor(dc, theme_.accent);
        Ellipse(dc, left + inset, top + inset, left + size - inset, top + size - inset);
    }
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);

    wchar_t text[64]{};
    GetWindowTextW(item.hwndItem, text, 64);
    r.left = left + size + scale(12);
    const HGDIOBJ oldFont = SelectObject(dc, font_ != nullptr ? font_ : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, theme_.text);
    DrawTextW(dc, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

// Grey like the sidebar, accent colour while the settings page is open.
void MainWindow::styleSettingsButton()
{
    Theme theme = theme_;
    theme.bg = theme_.surface; // the sidebar is surface too
    // IconButton picks its glyph colour from the theme, so override both candidates.
    theme.text = theme.accent = settingsVisible_ ? theme_.accent : theme_.textMuted;
    settingsButton_.setTheme(theme);
}

void MainWindow::applyWindowChrome(const Theme& theme)
{
    theme_ = theme;
    Theme navTheme = theme;
    navTheme.bg = theme.surface; // the nav buttons sit on the address row, which is surface
    backButton_.setTheme(navTheme);
    forwardButton_.setTheme(navTheme);
    upButton_.setTheme(navTheme);
    styleSettingsButton();
    searchBox_.setTheme(theme);
    commandBar_.setTheme(theme);
    sidebar_.setTheme(theme);
    statusBar_.setTheme(theme);
    if (hwnd_ == nullptr) {
        return;
    }
    // Results are ignored on purpose: older Windows rejects these attributes and that is fine.
    const BOOL dark = theme.isDark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, kDwmImmersiveDarkMode, &dark, sizeof(dark));
    if (osBuildNumber() >= kMicaMinBuild) {
        const int backdrop = kBackdropMica;
        DwmSetWindowAttribute(hwnd_, kDwmSystemBackdropType, &backdrop, sizeof(backdrop));
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

LRESULT CALLBACK MainWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    MainWindow* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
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

bool MainWindow::forwardShellMenu(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result) const
{
    if (!shellMenu2_) {
        return false;
    }
    if ((message == WM_DRAWITEM && reinterpret_cast<const DRAWITEMSTRUCT*>(lParam)->CtlType != ODT_MENU) ||
        (message == WM_MEASUREITEM && reinterpret_cast<const MEASUREITEMSTRUCT*>(lParam)->CtlType != ODT_MENU)) {
        return false; // a control, not a menu
    }
    LRESULT value = 0;
    const HRESULT hr = shellMenu3_
        ? shellMenu3_->HandleMenuMsg2(message, wParam, lParam, &value)
        : (message == WM_MENUCHAR ? E_NOTIMPL : shellMenu2_->HandleMenuMsg(message, wParam, lParam));
    if (FAILED(hr)) {
        return false;
    }
    result = message == WM_MENUCHAR ? value : (message == WM_INITMENUPOPUP ? 0 : TRUE);
    return true;
}

LRESULT MainWindow::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_ERASEBKGND:
        paintBackground(reinterpret_cast<HDC>(wParam));
        return 1;
    case WM_CTLCOLOREDIT:
        if (reinterpret_cast<HWND>(lParam) == addressBar_.handle()) {
            if (const HBRUSH brush = addressBar_.ctlColor(reinterpret_cast<HDC>(wParam))) {
                return reinterpret_cast<LRESULT>(brush);
            }
        }
        break;
    case WM_SIZE:
        updateLayout();
        return 0;
    case WM_SETFOCUS:
        SetFocus(fileList_.handle());
        return 0;
    case WM_DRAWITEM: {
        LRESULT forwarded = 0;
        if (forwardShellMenu(message, wParam, lParam, forwarded)) {
            return forwarded;
        }
        const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        if (item->hwndItem == toolButton_) {
            drawToolButton(*item);
            return TRUE;
        }
        if (item->hwndItem == copyOnlyButton_ || item->hwndItem == keepFileButton_) {
            drawCrawlerOption(*item);
            return TRUE;
        }
        break;
    }
    case WM_INITMENUPOPUP:
    case WM_MEASUREITEM:
    case WM_MENUCHAR: {
        LRESULT forwarded = 0;
        if (forwardShellMenu(message, wParam, lParam, forwarded)) {
            return forwarded;
        }
        break;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        if (id == kCommandCrawlerSettings && HIWORD(wParam) == BN_CLICKED) {
            showCrawlerPage(!crawlerPage_);
            return 0;
        }
        if ((id == kCommandCrawlerCopyOnly || id == kCommandCrawlerKeepFile) && HIWORD(wParam) == BN_CLICKED) {
            const bool keep = id == kCommandCrawlerKeepFile;
            if (keep != crawlerKeepsFile_) {
                crawlerKeepsFile_ = keep;
                InvalidateRect(copyOnlyButton_, nullptr, TRUE);
                InvalidateRect(keepFileButton_, nullptr, TRUE);
                if (onCrawlerKeepsFileChanged) {
                    onCrawlerKeepsFileChanged(keep);
                }
            }
            return 0;
        }
        // 101..117 are everything App::start's onCommand handles; the crawler settings row
        // (116) is handled above and must not be forwarded.
        if (id >= kCommandBack && id <= kCommandUndo && id != kCommandCrawlerSettings) {
            if (onCommand) {
                onCommand(id);
            }
            SetFocus(fileList_.handle()); // keep keyboard keys working after a button click
            return 0;
        }
        break;
    }
    case WM_NOTIFY: {
        auto* header = reinterpret_cast<NMHDR*>(lParam);
        LRESULT result = 0;
        if (header->hwndFrom == fileList_.handle() && fileList_.handleNotify(header, result)) {
            return result;
        }
        break;
    }
    case WM_DPICHANGED: {
        const auto* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        applyDpi();
        updateLayout();
        return 0;
    }
    case WM_FC_THUMB_READY:
        fileList_.onThumbnailsReady();
        return 0;
    case WM_FC_JOB_DONE:
    case WM_FC_PROGRESS:
    case WM_FC_SEARCH_HITS:
    case WM_FC_INDEX_DONE:
    case kMapDoneMessage:
        if (onJobMessage) {
            onJobMessage(message, wParam, lParam);
        }
        return 0;
    case WM_DEVICECHANGE:
        if (wParam == DBT_DEVICEARRIVAL || wParam == DBT_DEVICEREMOVECOMPLETE) {
            sidebar_.refreshDrives();
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

void MainWindow::updateLayout()
{
    RECT client{};
    GetClientRect(hwnd_, &client);
    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    layout_ = computeLayout(client, previewVisible_, dpi);

    HDWP batch = BeginDeferWindowPos(13);
    const auto place = [&batch](HWND child, const RECT& r) {
        if (batch != nullptr) {
            batch = DeferWindowPos(batch, child, nullptr, r.left, r.top, r.right - r.left,
                                   r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    };

    const LONG size = MulDiv(kNavButtonSize, dpi, kBaseDpi);
    LONG left = layout_.addressRowRect.left + MulDiv(kPadding, dpi, kBaseDpi);
    const LONG top = layout_.addressBarRect.top;
    for (const HWND button : {backButton_.handle(), forwardButton_.handle(), upButton_.handle()}) {
        place(button, RECT{left, top, left + size, top + size});
        left += size + MulDiv(kGap, dpi, kBaseDpi);
    }
    place(tabStrip_.handle(), layout_.tabStripRect);
    place(addressBar_.handle(), layout_.addressBarRect);
    place(GetParent(searchBox_.handle()), layout_.searchBoxRect); // handle() is the EDIT in the pill
    place(commandBar_.handle(), layout_.commandBarRect);
    // The sidebar stops short so the settings button stays put under it.
    RECT side = layout_.sidebarRect;
    const LONG pad = MulDiv(kPadding, dpi, kBaseDpi);
    side.bottom = std::max(side.top, side.bottom - size - pad * 2);
    settingsStrip_ = {side.left, side.bottom, side.right, layout_.sidebarRect.bottom};
    place(sidebar_.handle(), side);
    place(settingsButton_.handle(),
          RECT{side.left + pad, side.bottom + pad, side.left + pad + size, side.bottom + pad + size});
    const LONG toolLeft = layout_.listRect.left + pad * 2;
    const LONG toolTop = layout_.listRect.top + MulDiv(84, dpi, kBaseDpi);
    place(toolButton_, RECT{toolLeft, toolTop, toolLeft + MulDiv(280, dpi, kBaseDpi),
                            toolTop + MulDiv(56, dpi, kBaseDpi)});
    LONG optionTop = toolTop + MulDiv(72, dpi, kBaseDpi);
    for (const HWND option : {copyOnlyButton_, keepFileButton_}) {
        place(option, RECT{toolLeft, optionTop, toolLeft + MulDiv(360, dpi, kBaseDpi),
                           optionTop + MulDiv(40, dpi, kBaseDpi)});
        optionTop += MulDiv(48, dpi, kBaseDpi);
    }
    place(fileList_.handle(), layout_.listRect);
    place(previewPane_.handle(), layout_.previewRect);
    place(statusBar_.handle(), layout_.statusBarRect);
    if (batch != nullptr) {
        EndDeferWindowPos(batch);
    }

    // The windows are already in place; this runs any inner layout the controls do in setBounds.
    tabStrip_.setBounds(layout_.tabStripRect);
    addressBar_.setBounds(layout_.addressBarRect);
    searchBox_.setBounds(layout_.searchBoxRect);
    commandBar_.setBounds(layout_.commandBarRect);
    sidebar_.setBounds(side);
    fileList_.setBounds(layout_.listRect);
    previewPane_.setBounds(layout_.previewRect);
    statusBar_.setBounds(layout_.statusBarRect);
    InvalidateRect(hwnd_, nullptr, TRUE); // border lines move when the preview toggles
}

void MainWindow::applyDpi()
{
    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    updateFont();
    // After updateFont, so controls that own their fonts win.
    searchBox_.setDpi(dpi);
    commandBar_.setDpi(dpi);
    sidebar_.setDpi(dpi);
    statusBar_.setDpi(dpi);
}

void MainWindow::paintBackground(HDC dc) const
{
    RECT client{};
    GetClientRect(hwnd_, &client);
    // Each area is filled once and then clipped out, so nothing flashes.
    const auto fill = [dc](const RECT& r, COLORREF color) {
        SetDCBrushColor(dc, color);
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        ExcludeClipRect(dc, r.left, r.top, r.right, r.bottom);
    };
    const LONG line = MulDiv(kLineWidth, static_cast<int>(GetDpiForWindow(hwnd_)), kBaseDpi);
    for (const RECT* row : {&layout_.tabStripRect, &layout_.addressRowRect, &layout_.commandBarRect}) {
        fill(RECT{row->left, row->bottom, row->right, row->bottom + line}, theme_.border);
    }
    const RECT& status = layout_.statusBarRect;
    const RECT& side = layout_.sidebarRect;
    fill(RECT{status.left, status.top - line, status.right, status.top}, theme_.border);
    fill(RECT{side.right, side.top, side.right + line, side.bottom}, theme_.border);
    if (previewVisible_ && !settingsVisible_) {
        const RECT& preview = layout_.previewRect;
        fill(RECT{preview.left - line, preview.top, preview.left, preview.bottom}, theme_.border);
    }
    if (settingsVisible_) {
        const RECT& list = layout_.listRect;
        const RECT page{list.left, list.top, client.right, list.bottom};
        paintSettings(dc, page);
        ExcludeClipRect(dc, page.left, page.top, page.right, page.bottom);
    }
    fill(layout_.addressRowRect, theme_.surface);
    fill(settingsStrip_, theme_.surface);
    fill(client, theme_.bg);
}

void MainWindow::updateFont()
{
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0,
                                    GetDpiForWindow(hwnd_))) {
        return;
    }
    const HFONT font = CreateFontIndirectW(&metrics.lfMessageFont);
    if (font == nullptr) {
        return;
    }
    const HWND controls[] = {addressBar_.handle(), searchBox_.handle(), fileList_.handle(),
                             previewPane_.handle()};
    for (const HWND control : controls) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    if (font_ != nullptr) {
        DeleteObject(font_);
    }
    font_ = font;
}

} // namespace fc::ui
#pragma comment(lib, "dwmapi.lib")
