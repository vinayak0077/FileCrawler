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
    if (auto created = sidebarButton_.create(hwnd_, instance, kCommandSidebar, L'\xE700',
                                             L"Toggle sidebar (Ctrl+B)"); !created.ok()) {
        return created.error();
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
    INITCOMMONCONTROLSEX bars{sizeof(INITCOMMONCONTROLSEX), ICC_BAR_CLASSES};
    InitCommonControlsEx(&bars);
    const wchar_t* labels[] = {L"Performance", L"FileCrawler Pro", L"Split view", L"Frosted glass",
                               L"Smooth transitions", L"Background depth", L"Animated background",
                               L"Choose background", L"Frame rate", L"Pause when minimised", L"Opacity", L"Speed", L"Size"};
    for (int i=0; i<ControlCount; ++i) {
        perf_[i] = i<Opacity ? makeOption(perfId+i, labels[i]) :
            CreateWindowExW(0, TRACKBAR_CLASSW, labels[i], WS_CHILD | WS_TABSTOP | TBS_NOTICKS | TBS_FIXEDLENGTH,
                            0,0,0,0,hwnd_, reinterpret_cast<HMENU>(INT_PTR(perfId+i)), instance, nullptr);
        if (!perf_[i]) return Fail(ErrorCode::IoError,L"Could not create Performance controls",GetLastError());
    }
    SendMessageW(perf_[Opacity], TBM_SETRANGE, FALSE, MAKELONG(1,40));
    SendMessageW(perf_[Speed], TBM_SETRANGE, FALSE, MAKELONG(25,200));
    SendMessageW(perf_[Size], TBM_SETRANGE, FALSE, MAKELONG(40,110));
    setPerformance({});
    firstOption_ = makeOption(kCommandOptionFirst, L"Copy the map only");
    secondOption_ = makeOption(kCommandOptionSecond, L"Copy the map and save it in the project");
    if (firstOption_ == nullptr || secondOption_ == nullptr) {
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

void MainWindow::setSidebarCompact(bool compact)
{
    compact_ = compact;
    sidebar_.setCompact(compact);
    styleSettingsButton();
    if (settingsVisible_ && !crawlerPage_) {
        InvalidateRect(firstOption_, nullptr, FALSE);
        InvalidateRect(secondOption_, nullptr, FALSE);
    }
    updateLayout();
}

void MainWindow::togglePreview()
{
    previewVisible_ = !previewVisible_;
    updateLayout();
    previewPane_.setVisible(previewVisible_ && !settingsVisible_);
}

void MainWindow::setSettingsVisible(bool visible)
{
    if (visible == settingsVisible_) {
        return;
    }
    settingsVisible_ = visible;
    styleSettingsButton();
    showCrawlerPage(false); // Settings always opens on the Tools list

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
    fileList_.syncAnimation();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void MainWindow::showTools()
{
    setSettingsVisible(true);
    showCrawlerPage(false);
}

void MainWindow::showCrawlerPage(bool open)
{
    performancePage_ = false;
    crawlerPage_ = open;
    refreshPerformance();
    SetWindowTextW(toolButton_, open ? L"Back to tools" : L"ProjectCrawler"); // also what screen readers say
    InvalidateRect(toolButton_, nullptr, TRUE);
    // The two pages share the same pair of owner-drawn choices.
    SetWindowTextW(firstOption_, open ? L"Copy the map only" : L"Compact");
    SetWindowTextW(secondOption_, open ? L"Copy the map and save it in the project" : L"Extended");
    for (const HWND option : {firstOption_, secondOption_}) {
        ShowWindow(option, settingsVisible_ ? SW_SHOW : SW_HIDE);
        InvalidateRect(option, nullptr, FALSE);
    }
    updateLayout();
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
    DrawTextW(dc, performancePage_ ? L"Settings  >  Performance" : crawlerPage_ ? L"Settings  >  ProjectCrawler" : L"Settings", -1, &title,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    SetTextColor(dc, theme_.textMuted);
    RECT section{title.left, page.top + MulDiv(56, dpi, kBaseDpi), title.right, page.bottom};
    if (performancePage_) {
        if (!performance_.pro) {
            section.top = page.top + MulDiv(116,dpi,kBaseDpi);
            DrawTextW(dc,L"Turn on Pro to use two folders side by side and customise visual effects.",-1,
                      &section,DT_LEFT | DT_WORDBREAK);
        } else if (performance_.enabled) {
            const int values[] = {performance_.opacity,performance_.speed,performance_.size};
            const wchar_t* names[] = {L"Opacity",L"Speed",L"Size"};
            for (int i=0;i<3;++i) {
                RECT r{};
                GetWindowRect(perf_[Opacity+i], &r);
                MapWindowPoints(nullptr,hwnd_,reinterpret_cast<POINT*>(&r),2);
                r.right=r.left;
                r.left=title.left;
                const auto label=std::wstring(names[i])+L"   "+
                    (i==1 && values[i]==100 ? std::wstring(L"Normal") : std::to_wstring(values[i])+L"%");
                DrawTextW(dc,label.c_str(),-1,&r,DT_LEFT|DT_SINGLELINE|DT_VCENTER);
            }
        }
        SelectObject(dc,oldFont);
        return;
    }
    DrawTextW(dc, crawlerPage_ ? L"WHEN THE SPIDER ICON IS CLICKED" : L"TOOLS", -1, &section,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    if (!crawlerPage_) {
        section.top = page.top + MulDiv(212, dpi, kBaseDpi);
        DrawTextW(dc, L"SIDEBAR LAYOUT", -1, &section, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    }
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
void MainWindow::drawSettingsOption(const DRAWITEMSTRUCT& item) const
{
    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    const auto scale = [dpi](int value) { return MulDiv(value, dpi, kBaseDpi); };
    const HDC dc = item.hDC;
    RECT r = item.rcItem;
    const bool chosen = (item.hwndItem == secondOption_) ==
                        (crawlerPage_ ? crawlerKeepsFile_ : !compact_);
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
    theme.bg = compact_ ? theme_.bg : theme_.surface;
    // IconButton picks its glyph colour from the theme, so override both candidates.
    theme.text = theme.accent = settingsVisible_ ? theme_.accent : theme_.textMuted;
    settingsButton_.setTheme(theme);
}

void MainWindow::notify(const std::wstring& message)
{
    if (!hwnd_ || IsIconic(hwnd_) || !IsWindowEnabled(hwnd_)) return;
    const RECT& status = layout_.statusBarRect;
    notification_.show(hwnd_, message.c_str(), theme_, 3200, status.bottom - status.top);
}

void MainWindow::applyWindowChrome(const Theme& theme)
{
    theme_ = theme;
    stylePane();
    notification_.setTheme(theme);
    Theme navTheme = theme;
    navTheme.text = blend(theme.textMuted, theme.text, 24);
    navTheme.accent = theme.text;
    navTheme.bg = theme.surface; // the nav buttons sit on the address row, which is surface
    sidebarButton_.setTheme(navTheme);
    backButton_.setTheme(navTheme);
    forwardButton_.setTheme(navTheme);
    upButton_.setTheme(navTheme);
    styleSettingsButton();
    searchBox_.setTheme(theme);
    Theme chrome=theme;
    chrome.glass=performance_.pro && performance_.glass;
    commandBar_.setTheme(chrome);
    sidebar_.setTheme(chrome);
    tabStrip_.setTheme(chrome);
    statusBar_.setTheme(theme);
    if (hwnd_ == nullptr) {
        return;
    }
    // Results are ignored on purpose: older Windows rejects these attributes and that is fine.
    const BOOL dark = theme.isDark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, kDwmImmersiveDarkMode, &dark, sizeof(dark));
    if (osBuildNumber() >= kMicaMinBuild) {
        const int backdrop = performance_.pro && performance_.glass ? 3 : kBackdropMica;
        const bool supported=SUCCEEDED(DwmSetWindowAttribute(hwnd_,kDwmSystemBackdropType,&backdrop,sizeof(backdrop)));
        acrylic_=false;
        MARGINS margins{};
        if(supported && chrome.glass)
            margins.cyTopHeight=MulDiv(kTabStripHeight+kAddressRowHeight+1,GetDpiForWindow(hwnd_),96);
        acrylic_=SUCCEEDED(DwmExtendFrameIntoClientArea(hwnd_,&margins)) && margins.cyTopHeight>0;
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
    case WM_TIMER:
        if (wParam==paneTimer) { finishPaneRead(); return 0; }
        break;
    case WM_CTLCOLORSTATIC:
        for (int i=Opacity; i<=Size; ++i) {
            if (perf_[i] && reinterpret_cast<HWND>(lParam)==perf_[i]) {
                HDC dc=reinterpret_cast<HDC>(wParam);
                SetBkColor(dc,theme_.bg);
                SetDCBrushColor(dc,theme_.bg);
                return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
            }
        }
        break;
    case WM_CTLCOLOREDIT:
        if (paneCreated_ && reinterpret_cast<HWND>(lParam)==rightAddress_.handle())
            return reinterpret_cast<LRESULT>(rightAddress_.ctlColor(reinterpret_cast<HDC>(wParam)));
        if (reinterpret_cast<HWND>(lParam) == addressBar_.handle()) {
            if (const HBRUSH brush = addressBar_.ctlColor(reinterpret_cast<HDC>(wParam))) {
                return reinterpret_cast<LRESULT>(brush);
            }
        }
        break;
    case WM_FC_DROP_MENU: {
        auto& popup = *reinterpret_cast<DropMenu*>(lParam);
        popup.handled = true;
        return commandBar_.showMenu(popup.menu, popup.at);
    }
    case WM_HSCROLL:
        if (performancePage_ && performance_.pro && lParam) {
            for (int i=Opacity;i<=Size;++i) if (reinterpret_cast<HWND>(lParam)==perf_[i]) {
                const int value=int(SendMessageW(perf_[i],TBM_GETPOS,0,0));
                (i==Opacity ? performance_.opacity : i==Speed ? performance_.speed : performance_.size)=value;
                InvalidateRect(hwnd_,nullptr,TRUE);
                if (LOWORD(wParam)!=TB_THUMBTRACK) {
                    fileList_.setPerformance(performance_);
                    if (onPerformanceChanged) onPerformanceChanged(performance_);
                }
                return 0;
            }
        }
        break;
    case WM_SIZE:
        fileList_.syncAnimation();
        if (wParam == SIZE_MINIMIZED) notification_.dismiss();
        else updateLayout();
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
        if (item->CtlType==ODT_BUTTON && item->CtlID>=perfId && item->CtlID<perfId+ControlCount) {
            drawPerformance(*item);
            return TRUE;
        }
        if (item->hwndItem == toolButton_) {
            drawToolButton(*item);
            return TRUE;
        }
        if (item->hwndItem == firstOption_ || item->hwndItem == secondOption_) {
            drawSettingsOption(*item);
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
        if (paneVisible_ && (id==paneUpId || id==paneRefreshId)) {
            if (id==paneUpId) rightList_.onUp(); else refreshPane();
            return 0;
        }
        if (settingsVisible_ && id>=perfId && id<perfId+Opacity && HIWORD(wParam)==BN_CLICKED
            && reinterpret_cast<HWND>(lParam)==perf_[id-perfId]) {
            changePerformance(id-perfId);
            return 0;
        }
        if (id == kCommandSidebar) {
            setSidebarCompact(!compact_);
            if (onSidebarModeChanged) onSidebarModeChanged(compact_);
            return 0;
        }
        if (id == kCommandCrawlerSettings && HIWORD(wParam) == BN_CLICKED) {
            showCrawlerPage(!crawlerPage_);
            return 0;
        }
        if ((id == kCommandOptionFirst || id == kCommandOptionSecond) && HIWORD(wParam) == BN_CLICKED) {
            if (!settingsVisible_) return 0;
            if (!crawlerPage_) {
                const bool compact = id == kCommandOptionFirst;
                if (compact != compact_) {
                    setSidebarCompact(compact);
                    if (onSidebarModeChanged) onSidebarModeChanged(compact);
                }
                return 0;
            }
            const bool keep = id == kCommandOptionSecond;
            if (keep != crawlerKeepsFile_) {
                crawlerKeepsFile_ = keep;
                InvalidateRect(firstOption_, nullptr, TRUE);
                InvalidateRect(secondOption_, nullptr, TRUE);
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
            if (!fileList_.isRenaming()) SetFocus(fileList_.handle());
            return 0;
        }
        break;
    }
    case WM_NOTIFY: {
        auto* header = reinterpret_cast<NMHDR*>(lParam);
        LRESULT result = 0;
        if (header->code==NM_CUSTOMDRAW) {
            for (int i=Opacity;i<=Size;++i) if (header->hwndFrom==perf_[i])
                return drawSlider(*reinterpret_cast<NMCUSTOMDRAW*>(header));
        }
        if (paneCreated_ && header->hwndFrom==rightList_.handle()) {
            if (header->code==NM_SETFOCUS) ListView_SetItemState(fileList_.handle(),-1,0,LVIS_SELECTED);
            if (rightList_.handleNotify(header,result)) return result;
        }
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
        if (paneCreated_) rightList_.onThumbnailsReady();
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
    case WM_CLOSE:
        statusBar_.transfers.dismiss();
        fileList_.cancelEdit();
        break;
    case WM_DESTROY:
        notification_.dismiss();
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
    layout_ = computeLayout(client, previewVisible_, dpi, compact_);

    layoutPane(layout_.listRect,dpi);
    HDWP batch = BeginDeferWindowPos(16);
    const auto place = [&batch](HWND child, const RECT& r) {
        if (batch != nullptr) {
            batch = DeferWindowPos(batch, child, nullptr, r.left, r.top, r.right - r.left,
                                   r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    };

    const LONG size = MulDiv(kNavButtonSize, dpi, kBaseDpi);
    LONG left = layout_.addressRowRect.left + MulDiv(kPadding, dpi, kBaseDpi);
    const LONG top = layout_.addressBarRect.top;
    for (const HWND button : {sidebarButton_.handle(), backButton_.handle(), forwardButton_.handle(), upButton_.handle()}) {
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
    LONG optionTop = toolTop + MulDiv(crawlerPage_ ? 72 : 156, dpi, kBaseDpi);
    for (const HWND option : {firstOption_, secondOption_}) {
        place(option, RECT{toolLeft, optionTop, toolLeft + MulDiv(crawlerPage_ ? 360 : 280, dpi, kBaseDpi),
                           optionTop + MulDiv(40, dpi, kBaseDpi)});
        optionTop += MulDiv(48, dpi, kBaseDpi);
    }
    layoutPerformance(dpi,toolLeft,client.right-pad*2,layout_.listRect.top,layout_.listRect.bottom);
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
    notification_.layout(layout_.statusBarRect.bottom - layout_.statusBarRect.top);
    InvalidateRect(hwnd_, nullptr, TRUE); // border lines move when the preview toggles
}

void MainWindow::applyDpi()
{
    const int dpi = static_cast<int>(GetDpiForWindow(hwnd_));
    for (int i=Opacity;i<=Size;++i)
        SendMessageW(perf_[i],TBM_SETTHUMBLENGTH,MulDiv(20,dpi,96),0);
    updateFont();
    // After updateFont, so controls that own their fonts win.
    searchBox_.setDpi(dpi);
    commandBar_.setDpi(dpi);
    sidebar_.setDpi(dpi);
    if(acrylic_) applyWindowChrome(theme_);
    statusBar_.setDpi(dpi);
}

void MainWindow::paintBackground(HDC dc)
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
    fill(RECT{status.left, status.top - line, status.right, status.top}, theme_.border);
    const RECT& body = layout_.listRect;
    if (paneVisible_) fill({body.right,body.top,paneRect_.left,body.bottom},theme_.border);
    if (!compact_) {
        fill(RECT{body.left - line, body.top, body.left, body.bottom}, theme_.border);
    }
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
    fill(layout_.addressRowRect, acrylic_ ? RGB(0,0,0) : theme_.surface);
    if (!compact_) fill(settingsStrip_, theme_.surface);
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
    if (paneCreated_) SendMessageW(rightAddress_.handle(),WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
    if (font_ != nullptr) {
        DeleteObject(font_);
    }
    font_ = font;
}

} // namespace fc::ui
#pragma comment(lib, "dwmapi.lib")
