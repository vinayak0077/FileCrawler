#include "app/app.hpp"

#include <commctrl.h>
#include <knownfolders.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cwchar>
#include <cwctype>
#include <iterator>
#include <utility>
#include <vector>

#include "platform/directory_reader.hpp"
#include "platform/file_ops.hpp"
#include "core/mft_index.hpp"
#include "core/settings.hpp"
#include "platform/messages.hpp"
#include "platform/project_crawler.hpp"
#include "platform/search_messages.hpp"
#include "platform/usn_reader.hpp"
#include "platform/walk_search.hpp"
#include "ui/input_dialog.hpp"
#include "ui/message_dialog.hpp"
#include "ui/properties_dialog.hpp"
#include "ui/status_bar.hpp"
#include "ui/theme.hpp"

namespace fc::app {

namespace {

constexpr size_t kSearchBatchSize = 200;
constexpr UINT kLoadingDelayMs = 200;
constexpr UINT_PTR kBusyCursorId = 0xB05;

using ListingResult = decltype(platform::DirectoryReader::read(std::declval<const Path&>()));

// Added to the file list only while a slow load is running.
LRESULT CALLBACK busyCursorProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                UINT_PTR, DWORD_PTR)
{
    if (message == WM_SETCURSOR) {
        SetCursor(LoadCursorW(nullptr, IDC_APPSTARTING));
        return TRUE;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

// Makes Windows re-send WM_SETCURSOR so the cursor changes without moving the mouse.
void refreshCursor()
{
    POINT point{};
    if (GetCursorPos(&point)) {
        SetCursorPos(point.x, point.y);
    }
}

// "<folder> - FileCrawler", so the title follows a click before the read finishes.
void setWindowTitle(HWND window, const Path& path)
{
    std::wstring name = path;
    const size_t end = path.find_last_not_of(L"\\/");
    if (end != Path::npos) {
        const size_t slash = path.find_last_of(L"\\/", end);
        const size_t begin = slash == Path::npos ? 0 : slash + 1;
        name = path.substr(begin, end + 1 - begin);
    }
    name += L" - FileCrawler";
    SetWindowTextW(window, name.c_str());
}

bool isValidName(const std::wstring& name)
{
    return !name.empty() && name.find_first_of(L"\\/:*?\"<>|") == std::wstring::npos;
}

// %APPDATA%\FileCrawler, or empty if APPDATA is unavailable.
Path settingsFolder()
{
    wchar_t appData[MAX_PATH]{};
    const DWORD length = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }
    return Path(appData) + L"\\FileCrawler";
}

// Falls back to the dark theme if APPDATA or settings.ini is unavailable.
ui::Theme loadTheme()
{
    if (const Path folder = settingsFolder(); !folder.empty()) {
        auto settings = Settings::load(folder + L"\\settings.ini");
        if (settings.ok()) {
            return ui::Theme::fromSetting(settings.value().get(L"theme"));
        }
    }
    return ui::Theme::dark();
}

// Makes popup menus follow the app theme. Windows has no documented API for this: uxtheme
// ordinals 135 (SetPreferredAppMode) and 136 (FlushMenuThemes), Windows 10 1903 and later.
void setMenuTheme(bool dark)
{
    static const HMODULE uxtheme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (uxtheme == nullptr) {
        return;
    }
    using SetMode = int(WINAPI*)(int);
    using Flush = void(WINAPI*)();
    const auto setMode = reinterpret_cast<SetMode>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(135)));
    const auto flush = reinterpret_cast<Flush>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(136)));
    if (setMode != nullptr && flush != nullptr) {
        setMode(dark ? 2 : 3); // force dark, force light
        flush();
    }
}

bool isSeparator(wchar_t c)
{
    return c == L'\\' || c == L'/';
}

Path withoutTrailingSeparators(Path path)
{
    while (path.size() > 1 && isSeparator(path.back())) {
        path.pop_back();
    }
    return path;
}

// The user's Downloads folder (the one the sidebar entry points at), looked up once.
bool isDownloadsFolder(const Path& folder)
{
    static const Path downloads = [] {
        Path result;
        PWSTR known = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &known))) {
            result = withoutTrailingSeparators(known);
        }
        CoTaskMemFree(known);
        return result;
    }();
    return !downloads.empty() &&
           _wcsicmp(withoutTrailingSeparators(folder).c_str(), downloads.c_str()) == 0;
}

// The sort that belongs to the folder the tab is showing (Downloads has its own).
SortSpec& sortSlot(Tab& tab)
{
    return isDownloadsFolder(tab.listing.folder) ? tab.downloadsSort : tab.sort;
}

// Call only while the list shows a real folder, not search results.
void saveView(Tab& tab, const ui::FileList& list)
{
    if (list.folder() == tab.listing.folder) {
        tab.views[tab.listing.folder] = {list.topIndex(), list.selectedName()};
    }
}

void restoreView(ui::FileList& list, Tab& tab)
{
    const ViewState& view = tab.views[tab.listing.folder];
    list.restoreView(view.topIndex, view.selectedName);
}

} // namespace

App::~App()
{
    stopSearchWorker();
    if (indexWorker_.joinable()) {
        indexWorker_.join();
    }
    if (worker_.joinable()) {
        if (running_) {
            running_->job.cancel = true;
        }
        worker_.join();
    }
    if (accelerators_ != nullptr) {
        DestroyAcceleratorTable(accelerators_);
    }
    if (fileAccelerators_ != nullptr) {
        DestroyAcceleratorTable(fileAccelerators_);
    }
}

Result<void> App::start(HINSTANCE instance, int showCommand)
{
    if (auto created = window_.create(instance); !created.ok()) {
        return created.error();
    }
    if (auto created = progress_.create(window_.handle(), instance); !created.ok()) {
        return created.error();
    }

    window_.onCommand = [this](int id) {
        if (id == ui::kCommandBack) {
            goBack();
        } else if (id == ui::kCommandForward) {
            goForward();
        } else if (id == ui::kCommandUp) {
            goUp();
        } else if (id == ui::kCommandNewTab) {
            newTab(tabs_.active().currentPath());
        } else if (id == ui::kCommandCloseTab) {
            closeTab(tabs_.activeIndex());
        } else if (id == ui::kCommandNextTab) {
            nextTab();
        } else if (id == ui::kCommandCopy) {
            copySelection(false);
        } else if (id == ui::kCommandCut) {
            copySelection(true);
        } else if (id == ui::kCommandPaste) {
            paste();
        } else if (id == ui::kCommandDelete) {
            deleteSelection();
        } else if (id == ui::kCommandRename) {
            renameSelection();
        } else if (id == ui::kCommandNewFolder) {
            newFolder();
        } else if (id == ui::kCommandCancelSearch) {
            endSearch();
        } else if (id == ui::kCommandBuildIndex) {
            buildIndex();
        } else if (id == ui::kCommandSettings) {
            window_.setSettingsVisible(!window_.settingsVisible());
            updateCommandState();
        }
    };
    window_.onJobMessage = [this](UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_FC_PROGRESS) {
            progress_.setPercent(static_cast<unsigned>(wParam));
        } else if (message == WM_FC_JOB_DONE) {
            if (lParam != 0) {
                finishLoad(static_cast<size_t>(wParam), lParam); // folder load
            } else {
                finishOperation(); // file operation
            }
        } else if (message == WM_FC_SEARCH_HITS) {
            addSearchHits(static_cast<size_t>(wParam),
                          reinterpret_cast<std::vector<FileEntry>*>(lParam));
        } else if (message == WM_FC_INDEX_DONE) {
            finishIndexBuild(wParam, lParam);
        } else if (message == ui::kMapDoneMessage) {
            finishProjectMap(lParam);
        }
    };
    window_.searchBox().onSearch = [this](std::wstring query) { startSearch(query); };
    window_.searchBox().onCancel = [this] { cancelSearch(); };
    progress_.onCancel = [this] {
        if (running_) {
            running_->job.cancel = true;
        }
    };
    window_.fileList().onActivate = [this](const FileEntry& entry) { openEntry(entry); };
    window_.fileList().onUp = [this] { goUp(); };
    window_.fileList().onBack = [this] { goBack(); };
    window_.fileList().onForward = [this] { goForward(); };
    window_.fileList().onOpenInNewTab = [this](const FileEntry& entry) { newTab(entry.path); };
    window_.addressBar().onNavigate = [this](Path path) { navigateTo(std::move(path)); };
    window_.addressBar().onError = [this](std::wstring message) { showError(message); };
    window_.tabStrip().onSelect = [this](size_t index) { selectTab(index); };
    window_.tabStrip().onClose = [this](size_t index) { closeTab(index); };
    window_.tabStrip().onNew = [this] { newTab(tabs_.active().currentPath()); };
    window_.fileList().onDropFiles = [this](std::vector<Path> paths, DWORD effect,
                                            const Path& destination) {
        dropFiles(std::move(paths), effect, destination);
    };
    window_.fileList().onDragFinished = [this](DWORD effect) {
        if (effect != DROPEFFECT_NONE && !running_) { // our own operation refreshes when done
            refreshFolder(); // the target may have moved files away
        }
    };
    window_.sidebar().onNavigate = [this](const Path& path) { navigateTo(path); };
    window_.onSelectionChanged = [this] { updateCommandState(); };
    window_.fileList().onSortChanged = [this](SortSpec) {
        saveActiveSort();
        updateCommandState();
    };
    window_.commandBar().onSort = [this](SortSpec spec) {
        spec.foldersFirst = window_.fileList().sortSpec().foldersFirst;
        window_.fileList().applySort(spec);
    };
    window_.commandBar().onView = [this](int mode) {
        tabs_.active().viewMode = mode;
        window_.fileList().setViewMode(static_cast<ui::ViewMode>(mode));
        updateCommandState();
        SetFocus(window_.fileList().handle());
    };
    window_.commandBar().onCrawlerClick = [this] { mapProject(); };
    window_.commandBar().onCrawlerDoubleClick = [this] {
        window_.showTools();
        updateCommandState();
    };
    window_.commandBar().onCommand = [this](ui::CommandBar::Command command) {
        using Command = ui::CommandBar::Command;
        int id = 0;
        switch (command) {
        case Command::NewFolder: id = ui::kCommandNewFolder; break;
        case Command::Cut: id = ui::kCommandCut; break;
        case Command::Copy: id = ui::kCommandCopy; break;
        case Command::Paste: id = ui::kCommandPaste; break;
        case Command::Rename: id = ui::kCommandRename; break;
        case Command::Delete: id = ui::kCommandDelete; break;
        }
        window_.onCommand(id); // same path as the keyboard accelerators
        SetFocus(window_.fileList().handle());
    };
    window_.tabStrip().onDropOnTab = [this](size_t index, std::vector<Path> paths, DWORD effect) {
        if (index < tabs_.count()) {
            dropFiles(std::move(paths), effect, tabs_.at(index).currentPath());
        }
    };

    ACCEL accelerators[] = {
        {FALT | FVIRTKEY, VK_LEFT, ui::kCommandBack},
        {FALT | FVIRTKEY, VK_RIGHT, ui::kCommandForward},
        {FALT | FVIRTKEY, VK_UP, ui::kCommandUp},
        {FCONTROL | FVIRTKEY, 'T', ui::kCommandNewTab},
        {FCONTROL | FVIRTKEY, 'W', ui::kCommandCloseTab},
        {FCONTROL | FVIRTKEY, VK_TAB, ui::kCommandNextTab},
        {FCONTROL | FSHIFT | FVIRTKEY, 'I', ui::kCommandBuildIndex},
    };
    accelerators_ = CreateAcceleratorTableW(accelerators, static_cast<int>(std::size(accelerators)));

    ACCEL fileAccelerators[] = {
        {FCONTROL | FVIRTKEY, 'C', ui::kCommandCopy},
        {FCONTROL | FVIRTKEY, 'X', ui::kCommandCut},
        {FCONTROL | FVIRTKEY, 'V', ui::kCommandPaste},
        {FVIRTKEY, VK_DELETE, ui::kCommandDelete},
        {FVIRTKEY, VK_F2, ui::kCommandRename},
        {FCONTROL | FSHIFT | FVIRTKEY, 'N', ui::kCommandNewFolder},
        {FVIRTKEY, VK_ESCAPE, ui::kCommandCancelSearch},
    };
    fileAccelerators_ = CreateAcceleratorTableW(fileAccelerators,
                                                static_cast<int>(std::size(fileAccelerators)));

    setTheme(loadTheme().isDark ? ui::Theme::dark() : ui::Theme::light());

    window_.show(showCommand);
    newTab(L"C:\\");
    return Ok();
}

int App::run()
{
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (TranslateAcceleratorW(window_.handle(), accelerators_, &message)) {
            continue;
        }
        // Clipboard and delete keys must not steal Ctrl+C, Ctrl+V or Delete from the address bar.
        if (GetFocus() == window_.fileList().handle() &&
            TranslateAcceleratorW(window_.handle(), fileAccelerators_, &message)) {
            continue;
        }
        // Ctrl+Shift+D toggles Dark and Light; bit 30 skips key auto-repeat.
        if (message.message == WM_KEYDOWN && message.wParam == 'D' &&
            (message.lParam & (1 << 30)) == 0 && GetKeyState(VK_CONTROL) < 0 &&
            GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_MENU) >= 0) {
            toggleTheme();
            continue;
        }
        // Ctrl+Shift+1..6 picks a view, as in Explorer.
        if (message.message == WM_KEYDOWN && message.wParam >= '1' && message.wParam <= '6' &&
            GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_MENU) >= 0 &&
            !window_.settingsVisible()) {
            window_.commandBar().onView(static_cast<int>(message.wParam - '1'));
            continue;
        }
        // Ctrl+L or Alt+D turns the breadcrumbs into an editable path.
        const bool ctrlL = message.message == WM_KEYDOWN && message.wParam == 'L' &&
            GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;
        const bool altD = message.message == WM_SYSKEYDOWN && message.wParam == 'D' &&
            GetKeyState(VK_CONTROL) >= 0;
        if (ctrlL || altD) {
            window_.addressBar().beginEdit();
            continue;
        }
        // Alt+Enter on the file list shows properties of the first selected item.
        if (message.message == WM_SYSKEYDOWN && message.wParam == VK_RETURN &&
            GetFocus() == window_.fileList().handle()) {
            if (const auto paths = window_.fileList().selectedPaths(); !paths.empty()) {
                ui::PropertiesDialog::show(window_.handle(), paths.front());
            }
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

void App::setTheme(const ui::Theme& theme)
{
    isDark_ = theme.isDark;
    setMenuTheme(isDark_);
    window_.applyWindowChrome(theme);
    // Calls setTheme on each control that has one.
    const auto apply = [&theme](auto& control) {
        if constexpr (requires { control.setTheme(theme); }) {
            control.setTheme(theme);
        }
    };
    apply(window_.fileList());
    apply(window_.tabStrip());
    apply(window_.addressBar());
    apply(window_.searchBox());
    apply(window_.commandBar());
    apply(window_.sidebar());
    [&apply](auto& window) {
        if constexpr (requires { window.statusBar(); }) {
            apply(window.statusBar());
        }
        if constexpr (requires { window.previewPane(); }) {
            apply(window.previewPane());
        }
    }(window_);
    RedrawWindow(window_.handle(), nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void App::toggleTheme()
{
    setTheme(isDark_ ? ui::Theme::light() : ui::Theme::dark());

    const Path folder = settingsFolder();
    if (folder.empty()) {
        showError(L"Cannot save the theme: APPDATA is unavailable.");
        return;
    }
    CreateDirectoryW(folder.c_str(), nullptr); // fails harmlessly if it exists
    const Path file = folder + L"\\settings.ini";
    Settings settings;
    if (auto loaded = Settings::load(file); loaded.ok()) {
        settings = std::move(loaded.value());
    } else if (loaded.error().code != ErrorCode::NotFound) {
        showError(loaded.error().message); // don't overwrite settings we could not read
        return;
    }
    settings.set(L"theme", isDark_ ? L"dark" : L"light");
    if (auto saved = settings.save(file); !saved.ok()) {
        showError(saved.error().message, saved.error().win32);
    }
}

void App::navigateTo(Path path)
{
    tabs_.active().views.erase(path); // a fresh visit starts at the top, nothing selected
    // History changes only after the folder was read successfully.
    loadFolder(path, [this, path] {
        tabs_.active().navigator.visit(path);
        finishNavigation();
    });
}

void App::loadFolder(const Path& path, std::function<void()> onLoaded,
                     std::function<void()> onFailed)
{
    endSearch();
    const size_t id = ++loadId_;
    navigating_ = static_cast<bool>(onLoaded);
    onLoaded_ = std::move(onLoaded);
    onLoadFailed_ = std::move(onFailed);

    ui::FileList& list = window_.fileList();
    if (navigating_) {
        window_.setSettingsVisible(false); // going somewhere shows the files again
        // The address bar and title follow the click at once; the old rows stay until the swap.
        window_.addressBar().setPath(path);
        setWindowTitle(window_.handle(), path);
        if (list.loadState() == ui::LoadState::Idle) {
            list.setLoadState(ui::LoadState::Pending); // read-only; a shown Loading... stays shown
        }
        updateCommandState();
    } else {
        list.setLoadState(ui::LoadState::Idle); // a plain refresh keeps its rows
    }
    SetTimer(window_.handle(), reinterpret_cast<UINT_PTR>(this), kLoadingDelayMs,
             &App::loadingTimer);

    // Detached so a slow drive never blocks the UI; a stale result is dropped in finishLoad.
    std::thread([path, id, hwnd = window_.handle()] {
        auto* result = new std::pair<Path, ListingResult>(path, platform::DirectoryReader::read(path));
        if (!PostMessageW(hwnd, WM_FC_JOB_DONE, static_cast<WPARAM>(id),
                          reinterpret_cast<LPARAM>(result))) {
            delete result;
        }
    }).detach();
}

void CALLBACK App::loadingTimer(HWND hwnd, UINT, UINT_PTR id, DWORD)
{
    KillTimer(hwnd, id);
    App* app = reinterpret_cast<App*>(id);
    if (app->navigating_) {
        app->window_.fileList().setLoadState(ui::LoadState::Loading); // swap old rows for the message
    }
    SetWindowSubclass(app->window_.fileList().handle(), busyCursorProc, kBusyCursorId, 0);
    refreshCursor();
}

void App::clearLoadingState()
{
    KillTimer(window_.handle(), reinterpret_cast<UINT_PTR>(this));
    if (RemoveWindowSubclass(window_.fileList().handle(), busyCursorProc, kBusyCursorId)) {
        refreshCursor();
    }
}

void App::cancelLoad()
{
    ++loadId_; // any result still on its way is now stale
    navigating_ = false;
    clearLoadingState();
}

void App::finishLoad(size_t id, LPARAM data)
{
    const std::unique_ptr<std::pair<Path, ListingResult>> result(
        reinterpret_cast<std::pair<Path, ListingResult>*>(data));
    if (id != loadId_) {
        return;
    }
    clearLoadingState();
    navigating_ = false;
    const auto onLoaded = std::move(onLoaded_);
    const auto onFailed = std::move(onLoadFailed_);

    auto& [path, listing] = *result;
    if (!listing.ok()) {
        // Nothing was swapped in: the old rows are still right, so put the old address and title back.
        window_.fileList().setLoadState(ui::LoadState::Idle);
        const Path current = tabs_.active().currentPath();
        window_.addressBar().setPath(current);
        setWindowTitle(window_.handle(), current);
        updateCommandState();
        showError(listing.error().message, listing.error().win32);
        if (onFailed && id == loadId_) { // the message box lets the user navigate meanwhile
            onFailed();
        }
        return;
    }
    endSearch();
    Tab& tab = tabs_.active();
    saveView(tab, window_.fileList()); // the list still shows the folder being left
    tab.listing = std::move(listing.value());
    tab.listing.folder = path;
    window_.fileList().setSortSpec(sortSlot(tab)); // before showListing, which sorts the rows
    showListing(tab);
    window_.addressBar().setPath(path);
    if (onLoaded) {
        onLoaded();
    }
    updateCommandState();
}

void App::showListing(Tab& tab)
{
    const HWND list = window_.fileList().handle();
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    window_.fileList().setViewMode(static_cast<ui::ViewMode>(tab.viewMode));
    window_.fileList().setListing(tab.listing);
    restoreView(window_.fileList(), tab); // scroll before painting, so no jump is visible
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, nullptr, FALSE);
}

void App::refreshFolder()
{
    if (!navigating_) { // a pending navigation wins over a refresh
        loadFolder(tabs_.active().currentPath());
    }
}

void App::reloadIfStale()
{
    // The tab was left before its folder finished loading.
    if (tabs_.active().listing.folder != tabs_.active().currentPath()) {
        loadFolder(tabs_.active().currentPath());
    }
}

void App::goBack()
{
    Navigator& navigator = tabs_.active().navigator;
    if (!navigator.canBack()) {
        return;
    }
    const Path target = navigator.back(); // peek, then undo until the load succeeds
    navigator.forward();
    loadFolder(target, [this] {
        tabs_.active().navigator.back();
        finishNavigation();
    });
}

void App::goForward()
{
    Navigator& navigator = tabs_.active().navigator;
    if (!navigator.canForward()) {
        return;
    }
    const Path target = navigator.forward();
    navigator.back();
    loadFolder(target, [this] {
        tabs_.active().navigator.forward();
        finishNavigation();
    });
}

void App::goUp()
{
    const Path child = tabs_.active().currentPath();
    if (auto parent = Navigator::parent(child)) {
        navigateTo(*parent);
        // Set after navigateTo cleared it; the load finishes later.
        const size_t end = child.find_last_not_of(L"\\/") + 1;
        const size_t start = child.find_last_of(L"\\/", end - 1) + 1;
        tabs_.active().views[*parent].selectedName = child.substr(start, end - start);
    }
}

void App::openEntry(const FileEntry& entry)
{
    if (entry.isDirectory) {
        navigateTo(entry.path);
        return;
    }

    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.hwnd = window_.handle();
    info.lpVerb = L"open";
    info.lpFile = entry.path.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info)) {
        showError(L"Cannot open " + entry.path, GetLastError());
    }
}

void App::showError(const std::wstring& message, unsigned long win32)
{
    std::wstring text = message;
    if (win32 != 0) {
        text += L" (error " + std::to_wstring(win32) + L")";
    }
    ui::MessageDialog::show(window_.handle(), text, isDark_ ? ui::Theme::dark() : ui::Theme::light(), true);
}

void App::updateNavigationState()
{
    const Navigator& navigator = tabs_.active().navigator;
    window_.setNavigationState(navigator.canBack(), navigator.canForward(),
                               Navigator::parent(navigator.current()).has_value());
    updateCommandState();
}

void App::updateCommandState()
{
    using Command = ui::CommandBar::Command;
    ui::CommandBar& bar = window_.commandBar();
    const bool settings = window_.settingsVisible(); // no file commands on a hidden list
    const int selected = settings ? 0 : window_.fileList().selectedCount();
    bar.setEnabled(Command::NewFolder, !settings);
    bar.setEnabled(Command::Cut, selected > 0);
    bar.setEnabled(Command::Copy, selected > 0);
    bar.setEnabled(Command::Delete, selected > 0);
    bar.setEnabled(Command::Rename, selected == 1);
    // The app pastes from its own list, not the Windows clipboard.
    bar.setEnabled(Command::Paste, !clipboard_.empty() && !navigating_ && !settings);
    bar.setSortSpec(window_.fileList().sortSpec());
    bar.setViewMode(static_cast<int>(window_.fileList().viewMode()));
}

void App::newTab(Path path)
{
    saveActiveSort();
    if (tabs_.count() > 0 && !searchActive_) {
        saveView(tabs_.active(), window_.fileList());
    }
    tabs_.add(std::move(path)); // becomes the active tab
    window_.fileList().setSortSpec(sortSlot(tabs_.active()));
    tabs_.active().setTitleFromPath();
    refreshTabStrip();
    loadFolder(tabs_.active().currentPath(), [this] { finishNavigation(); },
               [this] { showActiveTab(); });
}

void App::closeTab(size_t index)
{
    if (tabs_.count() <= 1 || index >= tabs_.count()) {
        return;
    }
    const bool wasActive = index == tabs_.activeIndex();
    if (wasActive) {
        cancelLoad();
        endSearch();
    }
    tabs_.close(index);
    if (wasActive) {
        showActiveTab();
        reloadIfStale();
    } else {
        refreshTabStrip();
    }
}

void App::selectTab(size_t index)
{
    if (index >= tabs_.count() || index == tabs_.activeIndex()) {
        return;
    }
    cancelLoad();
    endSearch();
    saveActiveSort();
    saveView(tabs_.active(), window_.fileList());
    tabs_.setActive(index);
    showActiveTab();
    reloadIfStale();
}

void App::nextTab()
{
    if (tabs_.count() > 1) {
        selectTab((tabs_.activeIndex() + 1) % tabs_.count());
    }
}

void App::saveActiveSort()
{
    if (tabs_.count() > 0) {
        sortSlot(tabs_.active()) = window_.fileList().sortSpec();
    }
}

void App::showActiveTab()
{
    window_.setSettingsVisible(false);
    Tab& tab = tabs_.active();
    window_.fileList().setSortSpec(sortSlot(tab));
    showListing(tab);
    window_.addressBar().setPath(tab.currentPath());
    finishNavigation();
}

void App::finishNavigation()
{
    tabs_.active().setTitleFromPath();
    setWindowTitle(window_.handle(), tabs_.active().currentPath());
    window_.sidebar().setCurrentPath(tabs_.active().currentPath());
    refreshTabStrip();
    updateNavigationState();
}

void App::refreshTabStrip()
{
    std::vector<std::wstring> titles;
    titles.reserve(tabs_.count());
    for (size_t i = 0; i < tabs_.count(); ++i) {
        titles.push_back(tabs_.at(i).title);
    }
    window_.tabStrip().setTabs(titles, tabs_.activeIndex());
}

void App::copySelection(bool cut)
{
    std::vector<Path> paths = window_.fileList().selectedPaths();
    if (paths.empty()) {
        return;
    }
    clipboard_ = std::move(paths);
    clipboardIsCut_ = cut;
    updateCommandState();
}

void App::paste()
{
    if (clipboard_.empty() || navigating_) { // the current folder is about to change
        return;
    }
    FileOp op;
    op.kind = clipboardIsCut_ ? FileOpKind::Move : FileOpKind::Copy;
    op.sources = clipboard_;
    op.destination = tabs_.active().currentPath();
    runOperation(std::move(op), clipboardIsCut_ ? L"Moving..." : L"Copying...");
}

void App::deleteSelection()
{
    std::vector<Path> paths = window_.fileList().selectedPaths();
    if (paths.empty()) {
        return;
    }
    FileOp op;
    op.kind = FileOpKind::Delete;
    op.sources = std::move(paths);
    runOperation(std::move(op), L"Deleting...");
}

void App::renameSelection()
{
    std::vector<Path> paths = window_.fileList().selectedPaths();
    if (paths.size() != 1) {
        return;
    }
    const size_t slash = paths[0].find_last_of(L"\\/");
    const std::wstring oldName = slash == Path::npos ? paths[0] : paths[0].substr(slash + 1);

    auto name = ui::promptForText(window_.handle(), L"Rename", L"New name:", oldName);
    if (!name || *name == oldName) {
        return;
    }
    if (!isValidName(*name)) {
        showError(L"The name is empty or contains characters that are not allowed.");
        return;
    }
    FileOp op;
    op.kind = FileOpKind::Rename;
    op.sources = std::move(paths);
    op.newName = std::move(*name);
    runOperation(std::move(op), L"Renaming...");
}

void App::newFolder()
{
    if (navigating_) {
        return;
    }
    auto name = ui::promptForText(window_.handle(), L"New folder", L"Folder name:", L"New folder");
    if (!name) {
        return;
    }
    if (!isValidName(*name)) {
        showError(L"The name is empty or contains characters that are not allowed.");
        return;
    }
    FileOp op;
    op.kind = FileOpKind::NewFolder;
    op.destination = tabs_.active().currentPath();
    op.newName = std::move(*name);
    runOperation(std::move(op), L"Creating folder...");
}

void App::dropFiles(std::vector<Path> paths, DWORD effect, const Path& destination)
{
    if (paths.empty() || destination.empty()) {
        return;
    }
    const bool move = (effect & DROPEFFECT_MOVE) != 0;
    FileOp op;
    op.kind = move ? FileOpKind::Move : FileOpKind::Copy;
    op.sources = std::move(paths);
    op.destination = destination;
    runOperation(std::move(op), move ? L"Moving..." : L"Copying...");
}

void App::stopSearchWorker()
{
    if (searchEngine_) {
        searchEngine_->cancel();
    }
    if (searchWorker_.joinable()) {
        searchWorker_.join();
    }
}

std::unique_ptr<SearchEngine> App::makeSearchEngine(const Path& root)
{
    if (root.size() >= 2 && root[1] == L':' && platform::UsnReader::isElevated()) {
        const wchar_t drive = static_cast<wchar_t>(std::towupper(root[0]));
        const auto slot = indexSlot(drive);
        if (slot->ready() || platform::MftSearch::hasCache(drive)) {
            return std::make_unique<platform::MftSearch>(slot);
        }
    }
    return std::make_unique<platform::WalkSearch>();
}

std::shared_ptr<platform::MftIndexSlot> App::indexSlot(wchar_t drive)
{
    auto& slot = indexSlots_[drive];
    if (!slot) {
        slot = std::make_shared<platform::MftIndexSlot>(drive);
    }
    return slot;
}

void App::buildIndex()
{
    if (indexBuilding_) {
        return;
    }
    const Path current = tabs_.active().currentPath();
    if (current.size() < 2 || current[1] != L':') {
        showError(L"Indexing needs a folder on a drive letter.");
        return;
    }
    if (!platform::UsnReader::isElevated()) {
        showError(L"Building the index requires running FileCrawler as administrator.");
        return;
    }
    if (indexWorker_.joinable()) {
        indexWorker_.join();
    }

    const wchar_t drive = static_cast<wchar_t>(std::towupper(current[0]));
    const auto slot = indexSlot(drive);
    const HWND hwnd = window_.handle();
    indexBuilding_ = true;
    indexWorker_ = std::thread([slot, hwnd, drive] {
        auto read = platform::UsnReader::readVolume(drive);
        Error* failure = nullptr;
        size_t count = 0;
        if (!read.ok()) {
            failure = new Error(read.error());
        } else {
            count = read.value().size();
            if (auto saved = platform::MftSearch::saveCache(read.value()); !saved.ok()) {
                failure = new Error(saved.error()); // still usable from memory
            }
            slot->set(std::make_shared<const MftIndex>(std::move(read.value())));
        }
        if (!PostMessageW(hwnd, WM_FC_INDEX_DONE, static_cast<WPARAM>(count),
                          reinterpret_cast<LPARAM>(failure))) {
            delete failure;
        }
    });
}

void App::finishIndexBuild(WPARAM count, LPARAM failure)
{
    const std::unique_ptr<Error> error(reinterpret_cast<Error*>(failure));
    if (indexWorker_.joinable()) {
        indexWorker_.join();
    }
    indexBuilding_ = false;
    if (error) {
        showError(error->message, error->win32);
        return;
    }
    const std::wstring text = L"Index built: " + std::to_wstring(count) + L" entries.";
    ui::MessageDialog::show(window_.handle(), text, isDark_ ? ui::Theme::dark() : ui::Theme::light(), false);
}

void App::mapProject()
{
    if (mapping_) {
        return; // one run at a time
    }
    const Path folder = tabs_.active().currentPath();
    if (!Navigator::parent(folder)) {
        showError(L"Open a project folder first. Project Crawler does not map a whole drive.");
        return;
    }
    mapping_ = true;
    window_.commandBar().setCrawlerBusy(true);
    // Detached so closing the app never waits for the script.
    std::thread([folder, hwnd = window_.handle()] {
        auto* result = new platform::ProjectMap(platform::buildProjectMap(folder));
        if (!PostMessageW(hwnd, ui::kMapDoneMessage, 0, reinterpret_cast<LPARAM>(result))) {
            delete result;
        }
    }).detach();
}

void App::finishProjectMap(LPARAM data)
{
    const std::unique_ptr<platform::ProjectMap> map(reinterpret_cast<platform::ProjectMap*>(data));
    mapping_ = false;
    window_.commandBar().setCrawlerBusy(false); // back to grey is the "copied" signal
    if (!map->error.empty()) {
        showError(map->error);
    } else if (!platform::copyToClipboard(window_.handle(), map->text)) {
        showError(L"The map was written, but it could not be copied to the clipboard.", GetLastError());
    }
}

void App::startSearch(const std::wstring& query)
{
    if (query.empty()) {
        return;
    }
    stopSearchWorker();
    cancelLoad();
    window_.setSettingsVisible(false);

    Tab& tab = tabs_.active();
    if (!searchActive_) {
        saveView(tab, window_.fileList());
    }
    searchResults_ = Listing{};
    searchResults_.folder = tab.currentPath();
    searchEngine_ = makeSearchEngine(tab.currentPath());
    searchActive_ = true;
    ++searchId_;

    tab.title = L"Search results";
    window_.fileList().setListing(searchResults_);
    updateCommandState();
    refreshTabStrip();

    const HWND hwnd = window_.handle();
    searchWorker_ = std::thread([engine = searchEngine_.get(), root = tab.currentPath(), query, hwnd,
                                 id = searchId_] {
        auto batch = std::make_unique<std::vector<FileEntry>>();
        const auto flush = [&] {
            if (batch->empty()) {
                return;
            }
            auto* hits = batch.release();
            if (!PostMessageW(hwnd, WM_FC_SEARCH_HITS, static_cast<WPARAM>(id),
                              reinterpret_cast<LPARAM>(hits))) {
                delete hits;
            }
            batch = std::make_unique<std::vector<FileEntry>>();
        };
        engine->search(root, query, [&](const FileEntry& entry) {
            batch->push_back(entry);
            if (batch->size() >= kSearchBatchSize) {
                flush();
            }
        });
        flush();
    });
}

void App::addSearchHits(size_t id, std::vector<FileEntry>* hits)
{
    const std::unique_ptr<std::vector<FileEntry>> owned(hits); // always freed, even when stale
    if (!owned || !searchActive_ || id != searchId_) {
        return;
    }
    searchResults_.entries.insert(searchResults_.entries.end(),
                                  std::make_move_iterator(owned->begin()),
                                  std::make_move_iterator(owned->end()));
    window_.fileList().setListing(searchResults_);
    updateCommandState();
}

void App::endSearch()
{
    if (!searchActive_) {
        return;
    }
    searchActive_ = false;
    if (searchEngine_) {
        searchEngine_->cancel();
    }
    searchResults_ = Listing{};

    Tab& tab = tabs_.active();
    tab.setTitleFromPath();
    showListing(tab);
    updateCommandState();
    refreshTabStrip();
}

void App::cancelSearch()
{
    endSearch();
    window_.searchBox().clear();
    SetFocus(window_.fileList().handle());
}

void App::runOperation(FileOp op, const wchar_t* text)
{
    if (running_) {
        return; // one operation at a time
    }
    running_ = std::make_unique<RunningOp>();
    running_->op = std::move(op);
    progress_.show(text);

    const HWND hwnd = window_.handle();
    worker_ = std::thread([run = running_.get(), hwnd] {
        platform::FileOps::run(run->op, run->job, hwnd);
        PostMessageW(hwnd, WM_FC_JOB_DONE, 0, 0);
    });
}

void App::finishOperation()
{
    if (!running_) {
        return;
    }
    if (worker_.joinable()) {
        worker_.join(); // the worker has already posted its last message
    }
    progress_.hide();

    Result<void>& result = running_->job.result;
    if (!result.ok()) {
        if (result.error().code != ErrorCode::Cancelled) {
            showError(result.error().message, result.error().win32);
        }
    } else if (running_->op.kind == FileOpKind::Move) {
        clipboard_.clear(); // a cut can be pasted only once
    }
    running_.reset();
    refreshFolder();
}

} // namespace fc::app
