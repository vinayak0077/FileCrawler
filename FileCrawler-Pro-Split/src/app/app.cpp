#include "app/app.hpp"
#include "app/name_checks.hpp"
#include "core/new_items.hpp"
#include <algorithm>
#include <fstream>
#include <filesystem>

#include <commctrl.h>
#include <knownfolders.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cwchar>
#include <cwctype>
#include <functional>
#include <iterator>
#include <utility>
#include <vector>
#include <optional>
#include <memory>
#include <roapi.h>
#include <windows.applicationmodel.datatransfer.h>
#include <windows.storage.h>
#include <wrl/client.h>
#include <wrl/event.h>
#include <wrl/implements.h>
#include <wrl/wrappers/corewrappers.h>

#include "platform/directory_reader.hpp"
#include "platform/this_pc_reader.hpp"
#include "platform/clipboard_files.hpp"
#include "platform/file_ops.hpp"
#include "core/log.hpp"
#include "core/mft_index.hpp"
#include "core/settings.hpp"
#include "platform/messages.hpp"
#include "platform/project_crawler.hpp"
#include "platform/search_messages.hpp"
#include "platform/usn_reader.hpp"
#include "platform/walk_search.hpp"
#include "ui/input_dialog.hpp"
#include "ui/operation_dialogs.hpp"
#include "ui/message_dialog.hpp"
#include "ui/properties_dialog.hpp"
#include "ui/status_bar.hpp"
#include "ui/theme.hpp"

namespace fc::app {

    // True when a standard edit box has focus (address bar, search box, in-place rename).
// There, Ctrl+Z must undo typing, not file operations.
bool textEditHasFocus()
{
    wchar_t cls[16]{};
    GetClassNameW(GetFocus(), cls, 16); // GetFocus() == nullptr just leaves cls empty
    return _wcsicmp(cls, L"Edit") == 0;
}

namespace {


constexpr UINT kLoadingDelayMs = 200;
constexpr UINT_PTR kBusyCursorId = 0xB05;
constexpr UINT_PTR kWatchSubclassId = 0xFC57;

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
    if (isRecycleBin(path)) {
        SetWindowTextW(window, L"Recycle Bin - FileCrawler");
        return;
    }
    if (isThisPc(path)) {
        SetWindowTextW(window, L"This PC - FileCrawler");
        return;
    }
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

bool pathLess(const Path& a, const Path& b)
{
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
}

// Worker only. Do not treat permission failures or disconnected drives as free names.
Result<bool> targetExists(const Path& path)
{
    Path probe = path;
    if (probe.size() >= MAX_PATH && !probe.starts_with(L"\\\\?\\") && !probe.starts_with(L"\\\\.\\")) {
        std::replace(probe.begin(), probe.end(), L'/', L'\\');
        if (probe.starts_with(L"\\\\")) probe = L"\\\\?\\UNC\\" + probe.substr(2);
        else if (probe.size() > 2 && probe[1] == L':') probe = L"\\\\?\\" + probe;
    }
    if (GetFileAttributesW(probe.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    const DWORD error = GetLastError();
    if (error == ERROR_FILE_NOT_FOUND) return false;
    return Fail(ErrorCode::IoError, L"Cannot check " + path + L". Check the folder and permissions.", error);
}

std::wstring renamePreview(const FileOp& op, size_t skipped)
{
    std::wstring text = L"Rename " + std::to_wstring(op.sources.size()) + L" item(s)?";
    if (skipped) text += L"\r\nSkipped " + std::to_wstring(skipped) +
                         L" unchanged, duplicate or occupied name(s).";
    const size_t shown = std::min<size_t>(op.sources.size(), 20);
    for (size_t i = 0; i < shown; ++i) {
        const auto& path = op.sources[i];
        text += L"\r\n" + path.substr(path.find_last_of(L"\\/") + 1) + L"  \u2192  " + op.newNames[i];
    }
    if (shown < op.sources.size())
        text += L"\r\nAnd " + std::to_wstring(op.sources.size() - shown) + L" more.";
    return text;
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

// Paths cannot contain quotes, so only trailing backslashes need doubling.
std::wstring quoteArg(const Path& path)
{
    size_t slashes = 0;
    while (slashes < path.size() && path[path.size() - 1 - slashes] == L'\\') {
        ++slashes;
    }
    return L"\"" + path + std::wstring(slashes, L'\\') + L"\"";
}

bool isFile(const Path& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

Path expanded(const wchar_t* text)
{
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = ExpandEnvironmentStringsW(text, buffer, MAX_PATH);
    return length > 0 && length <= MAX_PATH ? Path(buffer) : Path();
}

// Full path, so a program planted in the target folder is never run.
Path systemFile(const wchar_t* name)
{
    wchar_t buffer[MAX_PATH]{};
    const UINT length = GetSystemDirectoryW(buffer, MAX_PATH);
    return length > 0 && length < MAX_PATH ? Path(buffer) + L"\\" + name : Path();
}

// Empty if VS Code is not installed.
Path findCode()
{
    wchar_t command[1024]{};
    DWORD bytes = sizeof(command);
    if (RegGetValueW(HKEY_CLASSES_ROOT, L"Applications\\Code.exe\\shell\\open\\command", nullptr,
                     RRF_RT_REG_SZ, nullptr, command, &bytes) == ERROR_SUCCESS && command[0] == L'"') {
        if (const wchar_t* end = wcschr(command + 1, L'"')) {
            const Path exe(static_cast<const wchar_t*>(command + 1), end);
            if (isFile(exe)) {
                return exe;
            }
        }
    }
    for (const wchar_t* candidate : {L"%LOCALAPPDATA%\\Programs\\Microsoft VS Code\\Code.exe",
                                     L"%ProgramFiles%\\Microsoft VS Code\\Code.exe"}) {
        const Path exe = expanded(candidate);
        if (isFile(exe)) {
            return exe;
        }
    }
    return {};
}

bool launch(HWND owner, const Path& exe, const std::wstring& arguments, const Path& directory = {})
{
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_FLAG_NO_UI;
    info.hwnd = owner;
    info.lpFile = exe.c_str();
    info.lpParameters = arguments.c_str();
    info.lpDirectory = directory.empty() ? nullptr : directory.c_str();
    info.nShow = SW_SHOWNORMAL;
    return !exe.empty() && ShellExecuteExW(&info);
}

// The command-line folder as a full path, or C:\ if it is missing or not a folder.
Path startFolder(const Path& requested)
{
    const DWORD size = requested.empty() ? 0 : GetFullPathNameW(requested.c_str(), 0, nullptr, nullptr);
    if (size > 0) {
        Path full(size, L'\0');
        const DWORD length = GetFullPathNameW(requested.c_str(), size, full.data(), nullptr);
        if (length > 0 && length < size) {
            full.resize(length);
            full = withoutTrailingSeparators(full);
            if (full.size() == 2 && full[1] == L':') {
                full += L'\\';
            }
            const DWORD attributes = GetFileAttributesW(full.c_str());
            if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                return full;
            }
        }
    }
    return L"C:\\";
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
    if (!tab.listing.folder.empty() && list.folder() == tab.listing.folder) {
        tab.views[tab.listing.folder] = {list.topIndex(), list.selectedName()};
    }
}

void restoreView(ui::FileList& list, Tab& tab)
{
    const ViewState& view = tab.views[tab.listing.folder];
    list.restoreView(view.topIndex, view.selectedName);
}

// True while the tab shows the Recycle Bin, whose rows are not real files.
bool inBin(const Tab& tab)
{
    return isRecycleBin(tab.listing.folder);
}

// True while the tab shows the This PC drive list.
bool inThisPc(const Tab& tab)
{
    return isThisPc(tab.listing.folder);
}

// Empty if the setting or the file is missing.
std::wstring loadSetting(const wchar_t* key)
{
    if (const Path folder = settingsFolder(); !folder.empty()) {
        if (auto settings = Settings::load(folder + L"\\settings.ini"); settings.ok()) {
            return settings.value().get(key);
        }
    }
    return {};
}

Result<void> saveSetting(const wchar_t* key, const std::wstring& value)
{
    const Path folder = settingsFolder();
    if (folder.empty()) {
        return Fail(ErrorCode::IoError, L"Cannot save settings: APPDATA is unavailable.", 0);
    }
    CreateDirectoryW(folder.c_str(), nullptr); // fails harmlessly if it exists
    const Path file = folder + L"\\settings.ini";
    Settings settings;
    if (auto loaded = Settings::load(file); loaded.ok()) {
        settings = std::move(loaded.value());
    } else if (loaded.error().code != ErrorCode::NotFound) {
        return loaded.error(); // don't overwrite settings we could not read
    }
    settings.set(key, value);
    return settings.save(file);
}

constexpr size_t kMaxHistory = 10;
constexpr size_t kMaxQueryLength = 100;

// "a|b|c", newest first, no duplicates (case-insensitive), at most kMaxHistory entries.
std::wstring pushHistory(const std::wstring& joined, std::wstring query)
{
    for (wchar_t& c : query) {
        if (c == L'|') {
            c = L' ';
        }
    }
    query = query.substr(0, kMaxQueryLength);
    std::wstring result = query;
    size_t count = 1;
    size_t pos = 0;
    while (pos <= joined.size() && count < kMaxHistory) {
        size_t end = joined.find(L'|', pos);
        if (end == std::wstring::npos) {
            end = joined.size();
        }
        const std::wstring item = joined.substr(pos, end - pos);
        if (!item.empty() && _wcsicmp(item.c_str(), query.c_str()) != 0) {
            result += L'|' + item;
            ++count;
        }
        pos = end + 1;
    }
    return result;
}

WorkspaceState readWorkspace()
{
    const auto folder = settingsFolder();
    if (folder.empty()) return {};
    std::ifstream in(std::filesystem::path(folder + L"\\workspace.bin"), std::ios::binary);
    return in ? WorkspaceState::read(in) : WorkspaceState{};
}

bool writeWorkspace(const WorkspaceState& state, bool saveTabs)
{
    const auto folder = settingsFolder();
    if (folder.empty()) return false;
    CreateDirectoryW(folder.c_str(), nullptr);
    const Path target = folder + L"\\workspace.bin";
    const Path temp = target + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    // Merge changes made by other FileCrawler windows since this one opened.
    HANDLE lock = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 8; ++attempt) {
        lock = CreateFileW((target + L".lock").c_str(), GENERIC_WRITE | DELETE, 0, nullptr,
                           OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (lock != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION) break;
        Sleep(15); // Only after the window closes, when two instances exit together.
    }
    if (lock == INVALID_HANDLE_VALUE) return false;
    struct Guard {
        HANDLE handle;
        const Path& file;
        ~Guard() { DeleteFileW(file.c_str()); CloseHandle(handle); }
    } guard{lock, temp};
    auto merged = readWorkspace();
    for (const auto& page : state.pages)
        if (page.dirty) merged.remember(page.path, page.style);
    if (saveTabs) {
        merged.tabs = state.tabs;
        merged.active = state.active;
        merged.preview = state.preview;
        merged.maximized = state.maximized;
        merged.left = state.left;
        merged.top = state.top;
        merged.width = state.width;
        merged.height = state.height;
    }
    std::ofstream out(std::filesystem::path(temp), std::ios::binary | std::ios::trunc);
    if (!out || !merged.write(out)) return false;
    out.close();
    return out && MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

SortSpec parseSort(const std::wstring& text, const SortSpec& fallback)
{
    int column = 0;
    int direction = 0;
    int folders = 0;
    if (swscanf_s(text.c_str(), L"%d,%d,%d", &column, &direction, &folders) != 3 || column < 0 ||
        column > 3 || direction < 0 || direction > 1) {
        return fallback;
    }
    return SortSpec{static_cast<SortColumn>(column), static_cast<SortDirection>(direction), folders != 0};
}

// Sort and view remembered from the last run; anything missing or invalid keeps the tab's defaults.
void loadViewSettings(Tab& tab)
{
    const Path folder = settingsFolder();
    if (folder.empty()) {
        return;
    }
    auto loaded = Settings::load(folder + L"\\settings.ini");
    if (!loaded.ok()) {
        return;
    }
    const Settings& settings = loaded.value();
    tab.sort = parseSort(settings.get(L"sort"), tab.sort);
    tab.downloadsSort = parseSort(settings.get(L"downloadsSort"), tab.downloadsSort);
    const std::wstring view = settings.get(L"view");
    if (view.size() == 1 && view[0] >= L'0' && view[0] <= L'5') {
        tab.viewMode = view[0] - L'0';
    }
}

bool isZipFile(const Path& path)
{
    return path.size() > 4 && _wcsicmp(path.c_str() + path.size() - 4, L".zip") == 0;
}

std::wstring zipStem(const Path& path)
{
    const std::wstring name = path.substr(path.find_last_of(L"\\/") + 1);
    return name.substr(0, name.size() - 4);
}

using Microsoft::WRL::Callback;
using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Implements;
using Microsoft::WRL::RuntimeClassFlags;
using Microsoft::WRL::Wrappers::HStringReference;
namespace dt = ABI::Windows::ApplicationModel::DataTransfer;
namespace st = ABI::Windows::Storage;
namespace fnd = ABI::Windows::Foundation;

// Read-only list handed to DataPackage::SetStorageItems.
class ShareItems final : public Microsoft::WRL::RuntimeClass<
                             RuntimeClassFlags<Microsoft::WRL::WinRtClassicComMix>,
                             fnd::Collections::IIterable<st::IStorageItem*>,
                             fnd::Collections::IIterator<st::IStorageItem*>> {
    InspectableClass(L"FileCrawler.ShareItems", BaseTrust)
public:
    std::vector<ComPtr<st::IStorageItem>> items;
    size_t pos = 0;

    HRESULT STDMETHODCALLTYPE First(fnd::Collections::IIterator<st::IStorageItem*>** iterator) override
    {
        pos = 0;
        *iterator = this;
        AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Current(st::IStorageItem** current) override
    {
        *current = pos < items.size() ? items[pos].Get() : nullptr;
        if (!*current) {
            return E_BOUNDS;
        }
        (*current)->AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HasCurrent(boolean* hasCurrent) override
    {
        *hasCurrent = pos < items.size();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE MoveNext(boolean* hasCurrent) override
    {
        if (pos < items.size()) {
            ++pos;
        }
        *hasCurrent = pos < items.size();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetMany(unsigned int capacity, st::IStorageItem** array, unsigned int* actual) override
    {
        unsigned int count = 0;
        for (; count < capacity && pos + count < items.size(); ++count) {
            array[count] = items[pos + count].Get();
            array[count]->AddRef();
        }
        pos += count;
        *actual = count;
        return S_OK;
    }
};

// Lives from the Share click until the share sheet has its data. The DataRequested handler holds it,
// and remove_DataRequested in finishShare drops that handler, which frees everything.
struct ShareState {
    ComPtr<dt::IDataTransferManager> manager;
    EventRegistrationToken token{};
    ComPtr<st::IStorageFileStatics> files;
    std::vector<Path> paths;
    std::wstring title;
    ComPtr<ShareItems> items;
    ComPtr<dt::IDataRequest> request;
    ComPtr<dt::IDataPackage> data;
    ComPtr<dt::IDataRequestDeferral> deferral;
};

void finishShare(const std::shared_ptr<ShareState>& state, HRESULT hr)
{
    if (SUCCEEDED(hr) && state->data) {
        hr = state->data->SetStorageItems(state->items.Get(), TRUE);
    }
    if (FAILED(hr) && state->request) {
        state->request->FailWithDisplayText(HStringReference(L"FileCrawler could not share these files.").Get());
    }
    if (state->deferral) {
        state->deferral->Complete();
    }
    state->manager->remove_DataRequested(state->token);
}

// Opens the files one at a time, so nothing runs in parallel and no locking is needed.
void shareNext(std::shared_ptr<ShareState> state, size_t index)
{
    if (index == state->paths.size()) {
        finishShare(state, S_OK);
        return;
    }
    const Path& path = state->paths[index];
    ComPtr<fnd::IAsyncOperation<st::StorageFile*>> operation;
    HRESULT hr = state->files->GetFileFromPathAsync(
        HStringReference(path.c_str(), static_cast<unsigned>(path.size())).Get(), &operation);
    if (SUCCEEDED(hr)) {
        hr = operation->put_Completed(
            Callback<Implements<RuntimeClassFlags<ClassicCom>, fnd::IAsyncOperationCompletedHandler<st::StorageFile*>>>(
                [state, index](fnd::IAsyncOperation<st::StorageFile*>* done, fnd::AsyncStatus status) -> HRESULT {
                    ComPtr<st::IStorageFile> file;
                    ComPtr<st::IStorageItem> item;
                    HRESULT result = status == fnd::AsyncStatus::Completed ? done->GetResults(&file) : E_FAIL;
                    if (SUCCEEDED(result)) {
                        result = file.As(&item);
                    }
                    if (FAILED(result)) {
                        finishShare(state, result);
                        return S_OK;
                    }
                    state->items->items.push_back(item);
                    shareNext(state, index + 1);
                    return S_OK;
                }).Get());
    }
    if (FAILED(hr)) {
        finishShare(state, hr);
    }
}

// Windows share sheet. Everything is created on click; nothing is kept after the sheet has its data.
Result<void> shareItems(HWND owner, const std::vector<Path>& paths)
{
    if (paths.empty()) {
        return Ok();
    }
    for (const Path& path : paths) {
        const DWORD attributes = GetFileAttributesW(path.c_str());
        const DWORD error = attributes == INVALID_FILE_ATTRIBUTES ? GetLastError() : 0;
        if (error != 0 || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            return Fail(ErrorCode::IoError, L"Only files can be shared: " + path, error);
        }
    }
    const auto failed = [](HRESULT hr, const wchar_t* what) {
        return Fail(ErrorCode::IoError, what, static_cast<unsigned long>(hr));
    };

    ComPtr<IDataTransferManagerInterop> interop;
    HRESULT hr = RoGetActivationFactory(
        HStringReference(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager).Get(),
        IID_PPV_ARGS(&interop));
    if (FAILED(hr)) {
        return failed(hr, L"The share sheet is not available.");
    }
    auto state = std::make_shared<ShareState>();
    hr = RoGetActivationFactory(HStringReference(RuntimeClass_Windows_Storage_StorageFile).Get(),
                                IID_PPV_ARGS(&state->files));
    if (SUCCEEDED(hr)) {
        hr = interop->GetForWindow(owner, IID_PPV_ARGS(&state->manager));
    }
    if (FAILED(hr)) {
        return failed(hr, L"Cannot start the share sheet.");
    }
    state->paths = paths;
    state->title = paths[0].substr(paths[0].find_last_of(L"\\/") + 1);
    state->items = Microsoft::WRL::Make<ShareItems>();

    const auto handler = Callback<Implements<RuntimeClassFlags<ClassicCom>,
        fnd::ITypedEventHandler<dt::DataTransferManager*, dt::DataRequestedEventArgs*>>>(
        [state](dt::IDataTransferManager*, dt::IDataRequestedEventArgs* args) -> HRESULT {
            ComPtr<dt::IDataPackagePropertySet> properties;
            HRESULT result = args->get_Request(&state->request);
            if (SUCCEEDED(result)) { result = state->request->GetDeferral(&state->deferral); }
            if (SUCCEEDED(result)) { result = state->request->get_Data(&state->data); }
            if (SUCCEEDED(result)) { result = state->data->get_Properties(&properties); }
            if (SUCCEEDED(result)) {
                result = properties->put_Title(
                    HStringReference(state->title.c_str(), static_cast<unsigned>(state->title.size())).Get());
            }
            if (FAILED(result)) {
                finishShare(state, result);
            } else {
                shareNext(state, 0);
            }
            return S_OK;
        });
    hr = state->manager->add_DataRequested(handler.Get(), &state->token);
    if (SUCCEEDED(hr)) {
        hr = interop->ShowShareUIForWindow(owner);
        if (FAILED(hr)) {
            state->manager->remove_DataRequested(state->token);
        }
    }
    if (FAILED(hr)) {
        return failed(hr, L"Cannot open the share sheet.");
    }
    return Ok();
}

// Classic shell menu. Tracked on the main window (see MainWindow::forwardShellMenu), so our owner-drawn
// menus on the command bar are never involved.
Result<void> showShellMenu(ui::MainWindow& window, const std::vector<Path>& paths, POINT at, bool background)
{
    if (paths.empty()) {
        return Ok();
    }
    const HWND owner = window.handle();
    const auto parentOf = [](const Path& path) { return path.substr(0, path.find_last_of(L"\\/")); };
    const auto failed = [](HRESULT hr, const std::wstring& what) {
        return Fail(ErrorCode::IoError, what, static_cast<unsigned long>(hr));
    };
    const Path parent = background ? paths[0] : parentOf(paths[0]);

    // The child pointers point into these, so they must outlive the menu.
    using Pidl = std::unique_ptr<ITEMIDLIST, decltype(&ILFree)>;
    std::vector<Pidl> owned;
    std::vector<PCUITEMID_CHILD> children;
    ComPtr<IShellFolder> folder;
    ComPtr<IContextMenu> menu;
    HRESULT hr;
    if (background) {
        ComPtr<IShellItem> item;
        hr = SHCreateItemFromParsingName(parent.c_str(), nullptr, IID_PPV_ARGS(&item));
        if (SUCCEEDED(hr)) hr = item->BindToHandler(nullptr, BHID_SFObject, IID_PPV_ARGS(&folder));
        if (SUCCEEDED(hr)) hr = folder->CreateViewObject(owner, IID_PPV_ARGS(&menu));
    } else {
        for (const Path& path : paths) {
            if (_wcsicmp(parentOf(path).c_str(), parent.c_str()) != 0) {
                return Fail(ErrorCode::IoError, L"Select items from one folder to use more options.");
            }
            PIDLIST_ABSOLUTE full = nullptr;
            hr = SHParseDisplayName(path.c_str(), nullptr, &full, 0, nullptr);
            if (FAILED(hr)) {
                return failed(hr, L"Cannot read " + path);
            }
            owned.emplace_back(full, &ILFree);
            PCUITEMID_CHILD child = nullptr;
            ComPtr<IShellFolder> itemParent;
            hr = SHBindToParent(full, IID_PPV_ARGS(&itemParent), &child);
            if (FAILED(hr)) {
                return failed(hr, L"Cannot read " + path);
            }
            if (!folder) {
                folder = itemParent;
            }
            children.push_back(child);
        }

        hr = folder->GetUIObjectOf(owner, static_cast<UINT>(children.size()), children.data(),
                                           __uuidof(IContextMenu), nullptr,
                                           reinterpret_cast<void**>(menu.GetAddressOf()));
    }
    if (FAILED(hr)) {
        return failed(hr, L"Cannot load the shell menu.");
    }
    HMENU popup = CreatePopupMenu();
    if (!popup) {
        return Fail(ErrorCode::IoError, L"Cannot create the menu.", GetLastError());
    }
    constexpr UINT kFirst = 1;
    constexpr UINT kLast = 0x7FFF;
    hr = menu->QueryContextMenu(popup, 0, kFirst, kLast, CMF_NORMAL);
    if (FAILED(hr)) {
        DestroyMenu(popup);
        return failed(hr, L"Cannot build the shell menu.");
    }

    ComPtr<IContextMenu2> menu2;
    ComPtr<IContextMenu3> menu3;
    menu.As(&menu2); // either may stay null; then that menu type simply is not forwarded
    menu.As(&menu3);
    window.setShellMenu(menu2.Get(), menu3.Get());
    SetForegroundWindow(owner);
    const UINT command = static_cast<UINT>(
        TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, owner, nullptr));
    window.setShellMenu(nullptr, nullptr);

    hr = S_OK;
    if (command != 0) {
        CMINVOKECOMMANDINFOEX info{};
        info.cbSize = sizeof(info);
        info.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
        info.hwnd = owner;
        info.lpVerb = MAKEINTRESOURCEA(command - kFirst);
        info.lpVerbW = MAKEINTRESOURCEW(command - kFirst);
        info.lpDirectoryW = parent.c_str();
        info.nShow = SW_SHOWNORMAL;
        info.ptInvoke = at;
        hr = menu->InvokeCommand(reinterpret_cast<CMINVOKECOMMANDINFO*>(&info));
    }
    DestroyMenu(popup);
    if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return failed(hr, L"The shell command failed.");
    }
    return Ok();
}

} // namespace

App::~App()
{
    watcher_.stop();
    if (captured_ && !writeWorkspace(workspace_, restoreSession_))
        Log::error(L"Could not save FileCrawler workspace");
    RemoveWindowSubclass(window_.handle(), &App::windowProc, kWatchSubclassId);
    stopIndex_ = true;
    searches_.shutdown();
    if (!recentQueries_.empty()) {
        auto history = loadSetting(L"searchHistory");
        for (const auto& q : recentQueries_) history = pushHistory(history, q);
        static_cast<void>(saveSetting(L"searchHistory", history));
    }
    if (indexWorker_.joinable()) {
        indexWorker_.join();
    }
    if (worker_.joinable()) {
        if (running_) {
            running_->job.stop();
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

Result<void> App::start(HINSTANCE instance, int showCommand, const Path& folder)
{
    if (auto created = window_.create(instance); !created.ok()) {
        return created.error();
    }
    SetWindowSubclass(window_.handle(), &App::windowProc, kWatchSubclassId,
                      reinterpret_cast<DWORD_PTR>(this));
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
        } else if (id == ui::kCommandUndo) {
            undoLast();
        } else if (id == ui::kCommandCancelSearch) {
            cancelSearch();
        } else if (id == ui::kCommandBuildIndex) {
            buildIndex();
        } else if (id == ui::kCommandSettings) {
            window_.setSettingsVisible(!window_.settingsVisible());
            updateCommandState();
        }
    };
    window_.onJobMessage = [this](UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_FC_PROGRESS) {
            if (running_ && !isTransfer(running_->op.kind)) progress_.setPercent(static_cast<unsigned>(wParam));
        } else if (message == WM_FC_JOB_DONE) {
            if (lParam != 0) {
                finishLoad(static_cast<size_t>(wParam), lParam); // folder load
            } else {
                finishOperation();
                auto& panel = window_.statusBar().transfers;
                if (!closing_ && !running_ && !panel.queue.waiting.empty()) {
                    auto next = panel.queue.pop();
                    runOperation(std::move(next.op), next.label.c_str());
                }
            }
        } else if (message == WM_FC_SEARCH_HITS) {
            addSearchHits(static_cast<size_t>(wParam));
        } else if (message == WM_FC_INDEX_DONE) {
            finishIndexBuild(wParam);
        } else if (message == ui::kMapDoneMessage) {
            finishProjectMap(lParam);
        }
    };
    window_.searchBox().onSearch = [this](std::wstring query) { startSearch(query, true); };
    window_.searchBox().onChanged = [this] { stopSearchWorker(); };
    window_.searchBox().onLive = [this](std::wstring query) { startSearch(query, false); };
    window_.searchBox().onCancel = [this] { cancelSearch(); };
    progress_.onCancel = [this] {
        if (running_) {
            running_->job.stop();
        }
    };
    window_.fileList().onActivate = [this](const FileEntry& entry) { openEntry(entry); };
    window_.fileList().onUp = [this] { goUp(); };
    window_.fileList().onBack = [this] { goBack(); };
    window_.fileList().onForward = [this] { goForward(); };
    window_.fileList().onOpenInNewTab = [this](const FileEntry& entry) {
        if (!inBin(tabs_.active())) {
            newTab(entry.path);
        }
    };
    window_.fileList().onContextMenu = [this](POINT at, const FileEntry* entry) { showContextMenu(at, entry); };
    window_.fileList().onRename = [this](const Path& path, const std::wstring& name) { commitRename(path, name); };
    window_.fileList().canEdit = [this] {
        return !running_ && !navigating_ && !window_.settingsVisible();
    };
    window_.fileList().onCreate = [this](const Path& folder, const std::wstring& name, bool directory) {
        commitCreate(folder, name, directory);
    };
    window_.fileList().onRenameEnded = [this] {
        draftItem_ = 0;
        // After a commit, running_ is set and finishOperation() refreshes.
        if (std::exchange(renameDirty_, false) && !running_) {
            refreshFolder();
        }
    };
    window_.addressBar().onNavigate = [this](Path path) { navigateTo(std::move(path)); };
    window_.addressBar().onError = [this](std::wstring message) { showError(message); };
    window_.tabStrip().onSelect = [this](size_t index) { selectTab(index); };
    window_.tabStrip().onClose = [this](size_t index) { closeTab(index); };
    window_.tabStrip().onMove = [this](size_t from, size_t to) {
        tabs_.move(from, to);
        refreshTabStrip();
    };
    window_.tabStrip().onTearOff = [this](size_t index) {
        if (tabs_.count() <= 1 || index >= tabs_.count()) {
            return;
        }
        const Path path = tabs_.at(index).currentPath();
        if (isRecycleBin(path) || isThisPc(path)) {  // startFolder() would turn these into C:\ in the new window
            return;
        }
        std::vector<wchar_t> self(32768);
        const DWORD length = GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size()));
        if (length == 0 || length >= self.size() ||
            !launch(window_.handle(), Path(self.data(), length), quoteArg(path))) {
            showError(L"Cannot open a new window.", GetLastError());
            return;
        }
        closeTab(index);  // only after the new window started
    };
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
    window_.onSelectionChanged = [this] {
        const auto count = window_.fileList().selectedCount();
        const auto text = count ? std::to_wstring(count) + L" selected" : std::wstring{};
        ui::StatusBar::setMessage(window_.handle(), text.c_str());
        updateCommandState();
    };
    window_.fileList().onSortChanged = [this](SortSpec) {
        rememberPage();
        updateCommandState();
    };
    window_.commandBar().onSort = [this](SortSpec spec) {
        spec.foldersFirst = window_.fileList().sortSpec().foldersFirst;
        window_.fileList().applySort(spec);
    };
    window_.commandBar().onView = [this](int mode) {
        if (tabs_.count() == 0) return;
        window_.fileList().setViewMode(static_cast<ui::ViewMode>(mode));
        rememberPage();
        updateCommandState();
        SetFocus(window_.fileList().handle());
    };
    window_.commandBar().onGroup = [this](int by, int direction) {
        window_.fileList().setGroup(static_cast<ui::GroupBy>(by), static_cast<SortDirection>(direction));
        rememberPage();
        updateCommandState();
        SetFocus(window_.fileList().handle());
    };
    window_.commandBar().onShowOptions = [this](bool hidden, bool extensions) {
        ui::FileList& list = window_.fileList();
        window_.paneOptions(hidden,extensions);
        list.setShowHidden(hidden);
        list.setShowExtensions(extensions);
        window_.commandBar().setShowOptions(hidden, extensions);
        for (const auto& [key, on] : {std::pair{L"showHidden", hidden}, std::pair{L"showExtensions", extensions}}) {
            if (auto saved = saveSetting(key, on ? L"1" : L"0"); !saved.ok()) {
                showError(saved.error().message, saved.error().win32);
                break;
            }
        }
        if (searchActive_) {
            list.setListing(searchResults_);
        } else if (!navigating_) { // a pending navigation applies the new setting when it lands
            Tab& tab = tabs_.active();
            saveView(tab, list);
            showListing(tab);
        }
        updateCommandState();
        SetFocus(list.handle());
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
        case Command::NewFolder: {
            const auto folder = tabs_.active().currentPath();
            const int choice = window_.commandBar().showNewMenu();
            if (choice && folder == tabs_.active().currentPath()) createItem(choice);
            return;
        }
        case Command::Cut: id = ui::kCommandCut; break;
        case Command::Copy: id = ui::kCommandCopy; break;
        case Command::Paste: id = ui::kCommandPaste; break;
        case Command::Rename: id = ui::kCommandRename; break;
        case Command::Delete: id = ui::kCommandDelete; break;
        }
        window_.onCommand(id); // same path as the keyboard accelerators
        if (!window_.fileList().isRenaming()) {
            SetFocus(window_.fileList().handle());
        }
    };
    window_.tabStrip().onDropOnTab = [this](size_t index, std::vector<Path> paths, DWORD effect) {
        if (index < tabs_.count()) {
            dropFiles(std::move(paths), effect, tabs_.at(index).currentPath());
        }
    };

    ACCEL accelerators[] = {
        {FCONTROL | FVIRTKEY, 'B', ui::kCommandSidebar},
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
        {FCONTROL | FVIRTKEY, 'Z', ui::kCommandUndo},
    };
    fileAccelerators_ = CreateAcceleratorTableW(fileAccelerators,
                                                static_cast<int>(std::size(fileAccelerators)));

    setTheme(loadTheme().isDark ? ui::Theme::dark() : ui::Theme::light());

    window_.setSidebarCompact(loadSetting(L"sidebarMode") != L"extended");
    window_.onSidebarModeChanged = [this](bool compact) {
        if (auto saved = saveSetting(L"sidebarMode", compact ? L"compact" : L"extended"); !saved.ok())
            showError(saved.error().message, saved.error().win32);
    };
    window_.sidebar().setPins(loadSetting(L"pins"));
    window_.sidebar().onPinsChanged = [this](const std::wstring& joined) {
        if (auto saved = saveSetting(L"pins", joined); !saved.ok()) {
            showError(saved.error().message, saved.error().win32);
        }
    };

    window_.onPanePaste = [this](const Path& destination) {
        if (running_ || destination.empty()) return;
        FileOp op;
        bool cut=false;
        if (!platform::getClipboardFiles(window_.handle(),op.sources,cut) || op.sources.empty()) return;
        op.kind=cut?FileOpKind::Move:FileOpKind::Copy;
        op.destination=destination;
        if (cut) op.clipboardSequence=GetClipboardSequenceNumber();
        runOperation(std::move(op),cut?L"Moving...":L"Copying...");
    };
    window_.setPerformance(ui::Performance::decode(loadSetting(L"performanceV1")));
    window_.onPerformanceChanged = [this](const ui::Performance& value) {
        if (auto saved = saveSetting(L"performanceV1", value.encode()); !saved.ok()) {
            showError(saved.error().message, saved.error().win32);
        }
    };

    window_.setCrawlerKeepsFile(loadSetting(L"crawlerKeepsFile") == L"1");
    window_.onCrawlerKeepsFileChanged = [this](bool keep) {
        if (auto saved = saveSetting(L"crawlerKeepsFile", keep ? L"1" : L"0"); !saved.ok()) {
            showError(saved.error().message, saved.error().win32);
        }
    };

    const bool showHidden = loadSetting(L"showHidden") == L"1"; // default: off
    const bool showExtensions = loadSetting(L"showExtensions") != L"0"; // default: on
    window_.paneOptions(showHidden,showExtensions);
    window_.fileList().setShowHidden(showHidden);
    window_.fileList().setShowExtensions(showExtensions);
    window_.commandBar().setShowOptions(showHidden, showExtensions);

    startWorkspace(folder, showCommand);
    return Ok();
}

int App::run()
{
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (window_.paneKey(message)) continue;
        auto& panel = window_.statusBar().transfers;
        if (panel.key(message)) continue;
        if (message.message == WM_KEYDOWN && message.wParam == 'J' && GetKeyState(VK_CONTROL) < 0 &&
            GetKeyState(VK_MENU) >= 0 && GetKeyState(VK_SHIFT) >= 0) {
            if (!(message.lParam & (1 << 30))) panel.toggle();
            continue;
        }
    // Shift+Delete deletes permanently; the Delete accelerator below does not match with Shift held.
    if (message.message == WM_KEYDOWN && message.wParam == VK_DELETE &&
        (message.lParam & (1 << 30)) == 0 && GetKeyState(VK_SHIFT) < 0 &&
        GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0 &&
        GetFocus() == window_.fileList().handle()) {
        permanentDelete();
        continue;
    }
    // F5 refreshes the folder.
    if (message.message == WM_KEYDOWN && message.wParam == VK_F5 &&
        (GetFocus() == window_.fileList().handle() || window_.fileList().isRenaming())) {
        if (!searchActive_) {
            refreshFolder();
        }
        continue;
    }
    // Ctrl+Z outside the file list (the list uses fileAccelerators_ below).
    if (message.message == WM_KEYDOWN && message.wParam == 'Z' &&
        GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0 &&
        GetFocus() != window_.fileList().handle() && !textEditHasFocus()) {
        undoLast();
        continue;
    }
    // Ctrl+Y or Ctrl+Shift+Z redoes; edit boxes keep their own redo.
    if (message.message == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0 &&
        ((message.wParam == 'Y' && GetKeyState(VK_SHIFT) >= 0) ||
         (message.wParam == 'Z' && GetKeyState(VK_SHIFT) < 0)) &&
        !textEditHasFocus()) {
        redoLast();
        continue;
    }
    if (TranslateAcceleratorW(window_.handle(), accelerators_, &message)) {
        continue;
    }
    
        // Clipboard and delete keys must not steal Ctrl+C, Ctrl+V or Delete from the address bar.
        if (GetFocus() == window_.fileList().handle() &&
            TranslateAcceleratorW(window_.handle(), fileAccelerators_, &message)) {
            continue;
        }
        if (message.message == WM_KEYDOWN && message.wParam == 'C' &&
            GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_MENU) >= 0 &&
            GetFocus() == window_.fileList().handle()) {
            copyAsPath();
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
                ui::PropertiesDialog::show(window_.handle(), paths.front(), window_.theme());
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
    // applyWindowChrome styles the tab strip, sidebar and command bar together.
    apply(window_.addressBar());
    apply(window_.searchBox());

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
    if (auto saved = saveSetting(L"theme", isDark_ ? L"dark" : L"light"); !saved.ok()) {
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
    // A watcher refresh must not consume a pending live query.
    if (onLoaded || searchActive_) endSearch();
    const size_t id = ++loadId_;
    navigating_ = static_cast<bool>(onLoaded);
    onLoaded_ = std::move(onLoaded);
    onLoadFailed_ = std::move(onFailed);

    ui::FileList& list = window_.fileList();
    if (navigating_) {
        renameDirty_ = false;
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
        auto* result = new std::pair<Path, ListingResult>(path, isThisPc(path) ? platform::readThisPc() : platform::DirectoryReader::read(path));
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
    renameDirty_ = false;
    window_.fileList().cancelEdit();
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
    if (!navigating_ && window_.fileList().isRenaming()) {
        renameDirty_ = true; // a refresh started before the edit
        return;
    }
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
    if (searchActive_) endSearch();
    Tab& tab = tabs_.active();
    saveView(tab, window_.fileList()); // the list still shows the folder being left
    tab.listing = std::move(listing.value());
    tab.listing.folder = path;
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
    applyPage(tab);
    window_.fileList().setViewMode(static_cast<ui::ViewMode>(tab.viewMode));
    window_.fileList().setListing(tab.listing);
    restoreView(window_.fileList(), tab); // scroll before painting, so no jump is visible
    if (!selectAfterLoad_.empty()) {
        const size_t cut = selectAfterLoad_.find_last_of(L"\\/");
        if (_wcsicmp(withoutTrailingSeparators(selectAfterLoad_.substr(0, cut)).c_str(),
                     withoutTrailingSeparators(tab.listing.folder).c_str()) == 0) {
            window_.fileList().restoreView(window_.fileList().topIndex(),
                                           selectAfterLoad_.substr(cut + 1));
            selectAfterLoad_.clear();
        }
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, nullptr, FALSE);
    watchActiveFolder(); // every swap of the shown folder passes here: load, tab switch, end of search
}

void App::watchActiveFolder()
{
    const Path& folder = tabs_.active().listing.folder;
    if (searchActive_ || folder.empty() || isRecycleBin(folder) || isThisPc(folder)) { // the bin has no folder to watch
        unwatchFolder();
        return;
    }
    if (folder == watchedPath_) {
        return; // a plain refresh keeps its target
    }
    watchedPath_ = folder;
    watcher_.watch(folder, window_.handle(), WM_FC_FOLDER_CHANGED, ++watchId_);
}

void App::unwatchFolder()
{
    watcher_.unwatch();
    watchedPath_.clear();
    ++watchId_; // messages already queued are now stale
}

void App::folderChanged(size_t id, bool gone)
{
    if (id != watchId_ || searchActive_) {
        return;
    }
    if (IsIconic(window_.handle())) {
        // No background refresh: remember it, stop watching, refresh once on restore.
        if (gone) {
            stale_ = Stale::Gone;
        } else if (stale_ == Stale::None) {
            stale_ = Stale::Changed;
        }
        unwatchFolder();
        return;
    }
    if (!gone) {
        if (!running_ || running_->preview) { // a preview may be cancelled
            refreshFolder(); // saveView/restoreView in finishLoad keep selection and scroll
        }
        return;
    }
    handleFolderGone();
}

void App::handleFolderGone()
{
    const Path folder = tabs_.active().listing.folder;
    unwatchFolder();
    if (navigating_) {
        return; // the pending navigation starts a new watch
    }
    if (auto parent = Navigator::parent(folder)) {
        navigateTo(*parent);
    } else {
        refreshFolder(); // no parent: shows the load error
    }
}

void App::resumeAfterMinimize()
{
    const Stale stale = std::exchange(stale_, Stale::None);
    if (stale == Stale::None || searchActive_) {
        return;
    }
    if (stale == Stale::Gone) {
        handleFolderGone();
    } else {
        refreshFolder(); // finishLoad -> showListing starts the watch again
    }
}

LRESULT CALLBACK App::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR,
                                 DWORD_PTR data)
{
    App* app = reinterpret_cast<App*>(data);
    if (message == WM_FC_CONFLICT) {
        auto* run = app->running_.get();
        if (!run || run->serial != wParam || app->closing_) return 0;
        std::unique_lock guard(run->job.lock);
        if (run->job.cancel) return 0;
        const auto path = run->conflictPath;
        const auto type = run->collision;
        const auto review = run->job.review;
        guard.unlock();
        const auto answer = review
            ? ui::reviewFiles(hwnd, app->window_.theme(), path, *review)
            : ui::resolveConflict(hwnd, app->window_.theme(), path, type);
        if (!app->running_ || app->running_->serial != wParam) return 0;
        guard.lock();
        run->answer = answer;
        run->answered = true;
        guard.unlock();
        run->job.wake.notify_all();
        return 0;
    }
    if (message == WM_CLOSE || message == WM_DESTROY) {
        if (!app->closing_) app->captureWorkspace();
        app->closing_ = true;
        app->stopIndex_ = true;
        app->window_.searchBox().stopTimer();
        app->stopSearchWorker();
        app->window_.statusBar().transfers.queue.waiting.clear();
        app->renameDirty_ = false;
        if (app->running_) {
            app->running_->job.stop();
            if (app->worker_.joinable() && (app->running_->op.kind == FileOpKind::Zip ||
                app->running_->op.kind == FileOpKind::Extract))
                CancelSynchronousIo(app->worker_.native_handle());
        }
    }
    if (message == WM_FC_FOLDER_CHANGED) {
        app->folderChanged(static_cast<size_t>(wParam), lParam != 0);
        return 0;
    }
    const LRESULT result = DefSubclassProc(hwnd, message, wParam, lParam);
    if (message == WM_SIZE && wParam != SIZE_MINIMIZED) {
        app->resumeAfterMinimize(); // cheap no-op unless something changed while minimized
    }
    return result;
}

void App::refreshFolder() // CHANGED
{
    if (window_.fileList().isRenaming()) {
        renameDirty_ = true; // refreshed once when the edit ends
        return;
    }
    if (!navigating_) { // a pending navigation wins over a refresh
        loadFolder(tabs_.active().currentPath());
    }
}

void App::reloadIfStale()
{
    // The tab was left before its folder finished loading.
    if (tabs_.active().listing.folder != tabs_.active().currentPath()) {
        const auto path = tabs_.active().currentPath();
        loadFolder(path, [this] { finishNavigation(); }, [this, path] {
            if (!isThisPc(path) && tabs_.active().listing.folder.empty()) navigateTo(kThisPcPath);
        });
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
    if (isRecycleBin(child) || isThisPc(child)) {
        return;
    }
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
    if (inBin(tabs_.active())) {
        return;
    }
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

void App::showContextMenu(POINT screen, const FileEntry* entry)
{
    if (window_.settingsVisible()) {
        return;
    }
    if (inThisPc(tabs_.active())) {
        if (!entry) return;
        const FileEntry drive = *entry;
        HMENU popup = CreatePopupMenu();
        if (!popup) return;
        AppendMenuW(popup, MF_STRING, 1, L"Open");
        const bool removable = drive.driveType == DRIVE_REMOVABLE || drive.driveType == DRIVE_CDROM;
        AppendMenuW(popup, removable && !running_ ? MF_STRING : MF_GRAYED, 2, L"Eject");
        AppendMenuW(popup, MF_STRING, 3, L"Properties");
        const int command = window_.commandBar().showMenu(popup, screen);
        if (command == 1) openEntry(drive);
        if (command == 2 && removable && !running_) {
            FileOp op;
            op.kind = FileOpKind::Eject;
            op.sources = {drive.path};
            runOperation(std::move(op), L"Ejecting...");
        }
        if (command == 3) ui::PropertiesDialog::show(window_.handle(), drive.path, window_.theme());
        return;
    }
    if (inBin(tabs_.active())) {
        showBinMenu(screen, entry);
        return;
    }
    // Copied, because the listing can change while the menu is open.
    const std::optional<FileEntry> target = entry ? std::optional<FileEntry>(*entry) : std::nullopt;
    const std::vector<Path> before = window_.fileList().selectedPaths();
    const Path current = tabs_.active().currentPath();
    const auto selected = target ? window_.fileList().selectedEntries() : std::vector<FileEntry>{};

    enum : int { kOpen = 1, kOpenTab, kCut, kCopy, kPaste, kRename, kDelete, kProperties,
                 kCopyPath, kOpenWith, kNotepad, kTerminal, kCode, kNewWindow, kPin, kZip,
                 kShare, kMoreOptions, kUndo, kExtract };
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    const auto add = [menu](int id, const wchar_t* text, bool enabled = true) {
        AppendMenuW(menu, MF_STRING | (enabled ? 0u : MF_GRAYED), id, text);
    };
    if (target) {
        const bool single = before.size() == 1;
        add(kCut, L"Cut\tCtrl+X");
        add(kCopy, L"Copy\tCtrl+C");
        add(kCopyPath, L"Copy as path\tCtrl+Shift+C");
        add(kRename, L"Rename\tF2", !before.empty());
        add(kDelete, L"Delete\tDel");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        add(kOpen, L"Open\tEnter", single);
        if (target->isDirectory) {
            add(kOpenTab, L"Open in new tab", single);
            add(kNewWindow, L"Open in new window", single);
            add(kTerminal, L"Open in Terminal", single);
        } else {
            add(kOpenWith, L"Open with...", single);
            add(kNotepad, L"Edit in Notepad", single);
        }
        add(kCode, L"Open with Code", single);
        if (target->isDirectory) {
            add(kPin, L"Pin to Quick access");
        }
        add(kZip, L"Compress to ZIP");
        if (single && isZipFile(target->path)) {
            add(kExtract, L"Extract\u2026");
        }
        add(kShare, L"Share", std::none_of(selected.begin(), selected.end(), [](const auto& item) { return item.isDirectory; }));
        add(kProperties, L"Properties\tAlt+Enter", single);
        add(kMoreOptions, L"More options");
    } else {
        add(kPaste, L"Paste\tCtrl+V", !navigating_);
        if (HMENU created = ui::CommandBar::makeNewMenu()) {
            if (!AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(created), L"New"))
                DestroyMenu(created);
        }
        if (!undo_.empty()) {
            add(kUndo,
                undoKind_ == FileOpKind::Delete   ? L"Undo Delete\tCtrl+Z"
                : undoKind_ == FileOpKind::Rename ? L"Undo Rename\tCtrl+Z"
                : undoKind_ == FileOpKind::NewFile ? L"Undo New file\tCtrl+Z"
                                                  : L"Undo Move\tCtrl+Z",
                !running_ && !navigating_);
        }
        add(kTerminal, L"Open in Terminal");
        add(kCode, L"Open with Code");
        add(kMoreOptions, L"More options");
        add(kProperties, L"Properties");
    }

    const int id = window_.commandBar().showMenu(menu, screen);
    // Never act on different files than the ones the menu was opened for.
    if (id == 0 || tabs_.active().currentPath() != current || window_.fileList().selectedPaths() != before) {
        return;
    }
    if (!target && new_items::lookup(id)) {
        createItem(id);
        return;
    }
    const Path path = target ? target->path : current;
    const auto start = [this](const Path& exe, const std::wstring& arguments) {
        if (!launch(window_.handle(), exe, arguments)) {
            showError(L"Cannot start " + exe, GetLastError());
        }
    };
    switch (id) {
    case kOpen: openEntry(*target); break;
    case kOpenTab: newTab(path); break;
    case kCut: copySelection(true); break;
    case kCopy: copySelection(false); break;
    case kCopyPath: copyAsPath(); break;
    case kPaste: paste(); break;
    case kRename: renameSelection(); break;
    case kDelete: deleteSelection(); break;
    case kUndo: undoLast(); break;
    case kNotepad: start(systemFile(L"notepad.exe"), quoteArg(path)); break;
    case kCode: {
        const auto code = findCode();
        if (code.empty()) showError(L"Visual Studio Code was not found.");
        else start(code, quoteArg(path));
        break;
    }
    case kOpenWith: {
        const OPENASINFO info{path.c_str(), nullptr, OAIF_EXEC | OAIF_ALLOW_REGISTRATION};
        const HRESULT result = SHOpenWithDialog(window_.handle(), &info);
        if (FAILED(result) && result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            showError(L"Cannot open " + path, static_cast<unsigned long>(result));
        }
        break;
    }
    case kTerminal: {
        // "-d ." avoids wt treating ';' in a folder name as a command separator.
        const Path wt = expanded(L"%LOCALAPPDATA%\\Microsoft\\WindowsApps\\wt.exe");
        if (!isFile(wt) || !launch(window_.handle(), wt, L"-d .", path)) {
            const Path shell = systemFile(L"WindowsPowerShell\\v1.0\\powershell.exe");
            if (!launch(window_.handle(), shell, L"-NoExit", path)) {
                showError(L"Cannot open a terminal in " + path, GetLastError());
            }
        }
        break;
    }
    case kNewWindow: {
        std::vector<wchar_t> self(32768);
        const DWORD length = GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size()));
        if (length > 0 && length < self.size()) {
            start(Path(self.data(), length), quoteArg(path));
        }
        break;
    }
    case kPin:
        for (const auto& item : selected) if (item.isDirectory) window_.sidebar().pin(item.path);
        break;
    case kZip:
    case kExtract: {
        const bool extract = id == kExtract;
        const auto slash = path.find_last_of(L"\\/");
        const auto leaf = path.substr(slash + 1);
        const auto base = extract ? zipStem(path) : leaf.substr(0, names::stemLength(leaf, target->isDirectory));
        FileOp op;
        op.kind = extract ? FileOpKind::Extract : FileOpKind::Zip;
        op.sources = before;
        op.destination = path.substr(0, slash + 1) + base + (extract ? L"" : L".zip");
        if (ui::archiveOptions(window_.handle(), window_.theme(), op))
            runOperation(std::move(op), extract ? L"Extracting..." : L"Compressing...");
        break;
    }
    case kShare:
        if (auto shared = shareItems(window_.handle(), before); !shared.ok()) {
            showError(shared.error().message, shared.error().win32);
        }
        break;
    case kMoreOptions:
        if (auto shown = showShellMenu(window_, target ? before : std::vector<Path>{current}, screen, !target); !shown.ok()) {
            showError(shown.error().message, shown.error().win32);
        }
        CoFreeUnusedLibraries(); // unload shell extension DLLs that are no longer in use
        break;
    case kProperties:
        ui::PropertiesDialog::show(window_.handle(), path, window_.theme());
        break;
    }
}

void App::showBinMenu(POINT screen, const FileEntry* entry)
{
    enum : int { kRestore = 1, kPurge, kRestoreAll, kEmpty };
    const std::vector<Path> before = window_.fileList().selectedPaths();
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    const UINT busy = running_ || navigating_ ? static_cast<UINT>(MF_GRAYED) : 0u;
    const auto add = [menu, busy](int id, const wchar_t* text, bool enabled = true) {
        AppendMenuW(menu, MF_STRING | (enabled ? busy : static_cast<UINT>(MF_GRAYED)), id, text);
    };
    if (entry) {
        add(kRestore, L"Restore");
        add(kPurge, L"Delete permanently\tDel");
    } else {
        const bool any = !tabs_.active().listing.entries.empty();
        add(kRestoreAll, L"Restore all items", any);
        add(kEmpty, L"Empty Recycle Bin", any);
    }
    const int id = window_.commandBar().showMenu(menu, screen);
    // Never act on different items than the ones the menu was opened for.
    if (id == 0 || !inBin(tabs_.active()) || window_.fileList().selectedPaths() != before) {
        return;
    }
    switch (id) {
    case kRestore: binCommand(FileOpKind::Restore, false); break;
    case kPurge: binCommand(FileOpKind::Purge, false); break;
    case kRestoreAll: binCommand(FileOpKind::Restore, true); break;
    case kEmpty: binCommand(FileOpKind::Purge, true); break;
    }
}

void App::binCommand(FileOpKind kind, bool all)
{
    if (running_ || navigating_) {
        return;
    }
    FileOp op;
    op.kind = kind;
    if (!all) {
        op.sources = window_.fileList().selectedPaths();
        if (op.sources.empty()) {
            return;
        }
    }
    if (kind == FileOpKind::Restore) {
        const auto what = all ? std::wstring(L"all items") : std::to_wstring(op.sources.size()) + L" selected item(s)";
        if (!ui::MessageDialog::confirm(window_.handle(), L"Restore " + what + L" to their original locations?",
                                        window_.theme())) return;
    }
    if (kind == FileOpKind::Purge) {
        const std::wstring what = all ? std::wstring(L"all items in the Recycle Bin")
                                      : std::to_wstring(op.sources.size()) + L" selected item(s)";
        if (!ui::MessageDialog::confirm(window_.handle(),
            L"Permanently delete " + what + L"?\r\nThis cannot be undone.", window_.theme(), true)) {
            return;
        }
    }
    runOperation(std::move(op), kind == FileOpKind::Restore ? L"Restoring..." : L"Deleting...");
}

void App::showError(const std::wstring& message, unsigned long win32)
{
    std::wstring text = message;
    if (text.empty()) text = L"The operation could not be completed.";
    if (win32 != 0) {
        text += L" (error " + std::to_wstring(win32) + L")";
    }
    // Modal message pumps dispatch worker completions. Coalesce reentrant repeats
    // and keep one distinct pending error; retain overflow details in the log.
    if (!activeError_.empty()) {
        if (text != activeError_ && text != pendingError_) {
            if (pendingError_.empty()) pendingError_ = text;
            else Log::warn(text);
        }
        return;
    }
    window_.dismissNotification();
    const HWND focus = GetFocus();
    activeError_ = std::move(text);
    do {
        ui::MessageDialog::show(window_.handle(), activeError_, window_.theme(), true);
        activeError_ = std::exchange(pendingError_, std::wstring{});
    } while (!activeError_.empty() && IsWindow(window_.handle()));
    if (GetActiveWindow() == window_.handle() && IsChild(window_.handle(), focus) &&
        IsWindowVisible(focus) && IsWindowEnabled(focus)) SetFocus(focus);
}

void App::updateNavigationState()
{
    const Navigator& navigator = tabs_.active().navigator;
    window_.setNavigationState(navigator.canBack(), navigator.canForward(),
                               !isRecycleBin(navigator.current()) && !isThisPc(navigator.current()) &&
                                   Navigator::parent(navigator.current()).has_value());
    updateCommandState();
}

void App::updateCommandState()
{
    using Command = ui::CommandBar::Command;
    ui::CommandBar& bar = window_.commandBar();
    const bool settings = window_.settingsVisible(); // no file commands on a hidden list
    const bool pc = !settings && inThisPc(tabs_.active());
    const bool bin = !settings && (inBin(tabs_.active()) || pc); // only Delete (= delete permanently) applies
    const int selected = settings ? 0 : window_.fileList().selectedCount();
    bar.setEnabled(Command::NewFolder, !settings && !bin);
    bar.setEnabled(Command::Cut, selected > 0 && !bin);
    bar.setEnabled(Command::Copy, selected > 0 && !bin);
    bar.setEnabled(Command::Delete, selected > 0 && !pc);
    bar.setEnabled(Command::Rename, selected > 0 && !bin);
    // The app pastes from its own list, not the Windows clipboard.
    bar.setEnabled(Command::Paste, !navigating_ && !settings && !bin); // paste() checks the Windows clipboard
    bar.setSortSpec(window_.fileList().sortSpec());
    bar.setViewMode(static_cast<int>(window_.fileList().viewMode()));
    bar.setGroup(static_cast<int>(window_.fileList().groupBy()),
                 static_cast<int>(window_.fileList().groupDirection()));
}

void App::newTab(Path path)
{
    endSearch();
    if (tabs_.count() > 0 && !searchActive_) {
        saveView(tabs_.active(), window_.fileList());
    }
    Tab& tab = tabs_.add(std::move(path)); // becomes the active tab
    initializeDefaults(tab);
    tab.setTitleFromPath();
    refreshTabStrip();
    loadFolder(tab.currentPath(), [this] { finishNavigation(); },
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

void App::initializeDefaults(Tab& tab)
{
    if (defaultView_ >= 0) return;
    loadViewSettings(tab);
    defaultSort_ = tab.sort;
    defaultDownloads_ = tab.downloadsSort;
    defaultView_ = static_cast<int>(tab.viewMode);
}

void App::rememberPage()
{
    if (!tabs_.count() || searchActive_ || navigating_) return;
    auto& tab = tabs_.active();
    auto& list = window_.fileList();
    if (tab.listing.folder.empty() || list.folder() != tab.listing.folder) return;
    const auto spec = list.sortSpec();
    sortSlot(tab) = spec;
    tab.viewMode = static_cast<int>(list.viewMode());
    workspace_.remember(tab.listing.folder, {static_cast<int>(tab.viewMode),
        static_cast<int>(spec.column), static_cast<int>(spec.direction), spec.foldersFirst ? 1 : 0,
        static_cast<int>(list.groupBy()), static_cast<int>(list.groupDirection())});
}

void App::applyPage(Tab& tab)
{
    const Path path = tab.listing.folder.empty() ? tab.currentPath() : tab.listing.folder;
    const auto& defaults = isDownloadsFolder(path) ? defaultDownloads_ : defaultSort_;
    const auto style = workspace_.lookup(path, {defaultView_, static_cast<int>(defaults.column),
        static_cast<int>(defaults.direction), defaults.foldersFirst ? 1 : 0, 0, 0});
    tab.viewMode = style.view;
    sortSlot(tab) = SortSpec{static_cast<SortColumn>(style.column),
        static_cast<SortDirection>(style.direction), style.foldersFirst != 0};
    auto& list = window_.fileList();
    list.setSortSpec(sortSlot(tab));
    list.setGroup(static_cast<ui::GroupBy>(style.group), static_cast<SortDirection>(style.groupDirection));
}

void App::captureWorkspace()
{
    if (!tabs_.count()) return;
    captured_ = true;
    if (!restoreSession_) return;
    if (!searchActive_ && window_.fileList().loadState() == ui::LoadState::Idle)
        saveView(tabs_.active(), window_.fileList());
    workspace_.tabs.clear();
    const size_t active = tabs_.activeIndex();
    const size_t first = active >= WorkspaceState::maxTabs ? active - WorkspaceState::maxTabs + 1 : 0;
    workspace_.active = static_cast<int>(active - first);
    for (size_t i = first; i < tabs_.count() && workspace_.tabs.size() < WorkspaceState::maxTabs; ++i) {
        auto& tab = tabs_.at(i);
        SavedTab row{tab.currentPath(), 0, {}};
        const auto it = tab.views.find(row.path);
        if (it != tab.views.end()) {
            row.top = std::max(0, static_cast<int>(it->second.topIndex));
            row.selected = it->second.selectedName;
        }
        workspace_.tabs.push_back(std::move(row));
    }
    workspace_.preview = window_.previewVisible();
    WINDOWPLACEMENT pos{sizeof(pos)};
    if (GetWindowPlacement(window_.handle(), &pos)) {
        const auto& r = pos.rcNormalPosition;
        workspace_.left = r.left; workspace_.top = r.top;
        workspace_.width = r.right - r.left; workspace_.height = r.bottom - r.top;
        workspace_.maximized = pos.showCmd == SW_SHOWMAXIMIZED || (pos.flags & WPF_RESTORETOMAXIMIZED);
    }
}

void App::startWorkspace(const Path& requested, int showCommand)
{
    workspace_ = readWorkspace();
    restoreSession_ = requested.empty();
    if (!restoreSession_ || workspace_.tabs.empty()) {
        window_.show(showCommand);
        newTab(startFolder(requested));
        return;
    }
    for (const auto& saved : workspace_.tabs) {
        Tab& tab = tabs_.add(saved.path);
        initializeDefaults(tab);
        tab.listing.folder.clear(); // reloadIfStale reads only the tab selected by the user
        tab.views[saved.path] = {saved.top, saved.selected};
        tab.setTitleFromPath();
    }
    tabs_.setActive(static_cast<size_t>(workspace_.active));
    if (workspace_.preview) window_.togglePreview();
    if (workspace_.width >= 320 && workspace_.height >= 200) {
        WINDOWPLACEMENT pos{sizeof(pos)};
        pos.showCmd = SW_HIDE;
        pos.rcNormalPosition = {workspace_.left, workspace_.top, workspace_.left + workspace_.width,
                                workspace_.top + workspace_.height};
        SetWindowPlacement(window_.handle(), &pos);
    }
    window_.show(workspace_.maximized && (showCommand == SW_SHOWNORMAL || showCommand == SW_SHOWDEFAULT)
                     ? SW_SHOWMAXIMIZED : showCommand);
    showActiveTab();
    reloadIfStale();
}

void App::showActiveTab()
{
    window_.setSettingsVisible(false);
    Tab& tab = tabs_.active();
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
        const Path& shown = tabs_.at(i).currentPath();
        titles.push_back(isRecycleBin(shown) ? L"Recycle Bin" : isThisPc(shown) ? L"This PC" : tabs_.at(i).title);
    }
    window_.tabStrip().setTabs(titles, tabs_.activeIndex());
}

void App::copySelection(bool cut)
{
    if (inBin(tabs_.active()) || inThisPc(tabs_.active())) {
        return;
    }
    std::vector<Path> paths = window_.fileList().selectedPaths();
    if (paths.empty()) {
        return;
    }
    clipboard_ = std::move(paths);
    clipboardIsCut_ = cut;
    if (!platform::setClipboardFiles(window_.handle(), clipboard_, cut)) {
        showError(L"Cannot copy to the clipboard", GetLastError());
    }
    updateCommandState();
}

void App::copyAsPath()
{
    std::wstring text;
    for (const Path& path : window_.fileList().selectedPaths()) {
        if (!text.empty()) {
            text += L"\r\n";
        }
        text += L"\"" + path + L"\"";
    }
    if (text.empty()) return;
    if (!platform::copyToClipboard(window_.handle(), text)) {
        showError(L"Cannot copy the path", GetLastError());
    } else {
        window_.notify(L"Paths copied");
    }
}

void App::paste()
{
    if (inBin(tabs_.active()) || inThisPc(tabs_.active()) || navigating_) { // the current folder is about to change
        return;
    }
    // The Windows clipboard is the source, so files copied in Explorer paste here too.
    if (!platform::getClipboardFiles(window_.handle(), clipboard_, clipboardIsCut_)) {
        return;
    }
    FileOp op;
    op.kind = clipboardIsCut_ ? FileOpKind::Move : FileOpKind::Copy;
    op.sources = clipboard_;
    if (clipboardIsCut_) op.clipboardSequence = GetClipboardSequenceNumber();
    op.destination = tabs_.active().currentPath();
    runOperation(std::move(op), clipboardIsCut_ ? L"Moving..." : L"Copying...");
}

void App::deleteSelection()
{
    if (inThisPc(tabs_.active())) {
        return;
    }
    if (inBin(tabs_.active())) { // Delete in the bin means delete permanently
        binCommand(FileOpKind::Purge, false);
        return;
    }
    std::vector<Path> paths = window_.fileList().selectedPaths();
    if (paths.empty()) {
        return;
    }
    FileOp op;
    op.kind = FileOpKind::Delete;
    op.sources = std::move(paths);
    runOperation(std::move(op), L"Deleting...");
}

void App::permanentDelete()
{
    if (inThisPc(tabs_.active())) {
        return;
    }
    if (inBin(tabs_.active())) { // the bin has its own permanent delete
        binCommand(FileOpKind::Purge, false);
        return;
    }
    if (running_ || navigating_ || window_.settingsVisible()) {
        return;
    }
    std::vector<Path> paths = window_.fileList().selectedPaths();
    if (paths.empty()) {
        return;
    }
    const std::wstring what = paths.size() == 1 ? L"\"" + paths.front() + L"\""
                                                : std::to_wstring(paths.size()) + L" items";
    if (!ui::MessageDialog::confirm(window_.handle(),
            L"Permanently delete " + what + L"?\r\nThis cannot be undone.", window_.theme(), true)) {
        return;
    }
    FileOp op;
    op.kind = FileOpKind::Delete;
    op.toRecycleBin = false;
    op.sources = std::move(paths);
    runOperation(std::move(op), L"Deleting...");
}

void App::renameSelection()
{
    auto& list = window_.fileList();
    if (running_ || navigating_ || window_.settingsVisible() || list.isRenaming() ||
        inBin(tabs_.active()) || inThisPc(tabs_.active())) return;
    if (list.beginRename()) return;
    const auto items = list.selectedEntries();
    if (items.empty()) return;
    const auto generation = loadId_;
    if (items.size() == 1) {
        const auto& item = items.front();
        auto name = ui::promptForText(window_.handle(), L"Rename", L"New name:", item.name, window_.theme());
        if (name && *name != item.name && generation == loadId_) commitRename(item.path, *name);
        return;
    }
    auto base = ui::promptForText(window_.handle(), L"Rename selected items", L"Base name:", L"", window_.theme());
    if (!base || generation != loadId_ || running_ || navigating_) return;
    if (const auto* why = names::problem(*base)) {
        showError(why);
        return;
    }
    FileOp op;
    op.kind = FileOpKind::Rename;
    op.newName = *base;
    op.sources.reserve(items.size());
    op.newNames.reserve(items.size());
    for (const auto& item : items) {
        op.sources.push_back(item.path);
        op.newNames.push_back(names::batchName(*base, item.name, item.isDirectory, op.sources.size()));
    }
    runOperation(std::move(op), L"Checking names...", true);
}

void App::commitRename(const Path& path, const std::wstring& name)
{
    if (running_ || navigating_ || inBin(tabs_.active()) || inThisPc(tabs_.active())) return;
    if (const auto* why = names::problem(name)) {
        showError(why);
        return;
    }
    FileOp op;
    op.kind = FileOpKind::Rename;
    op.sources.push_back(path);
    op.newName = name;
    runOperation(std::move(op), L"Renaming...");
}

void App::newFolder()
{
    beginCreate(true, L"New folder");
}

void App::createItem(int id)
{
    const auto* item = new_items::lookup(id);
    if (!item) return;
    if (id == new_items::first) {
        newFolder();
        return;
    }
    if (item == &new_items::items[std::size(new_items::items) - 1]) {
        if (running_ || navigating_ || window_.settingsVisible() || window_.fileList().isRenaming() ||
            inBin(tabs_.active()) || inThisPc(tabs_.active())) return;
        const auto folder = tabs_.active().currentPath();
        auto name = ui::promptForText(window_.handle(), L"Custom file",
            L"Enter a filename with its extension", L"", window_.theme());
        draftItem_ = 0;
        if (name) commitCreate(folder, *name, false);
        return;
    }
    beginCreate(false, item->suggestion, id);
}

void App::beginCreate(bool directory, const std::wstring& initial, int item)
{
    auto& list = window_.fileList();
    if (running_ || navigating_ || window_.settingsVisible() || list.isRenaming() ||
        inBin(tabs_.active()) || inThisPc(tabs_.active())) return;
    const auto folder = tabs_.active().currentPath();
    // Suggest a free name from the in-memory listing. The worker checks again on disk.
    std::wstring suggestion = initial;
    const auto& rows = tabs_.active().listing.entries;
    const auto taken = [&](const std::wstring& candidate) {
        return std::any_of(rows.begin(), rows.end(), [&](const FileEntry& row) {
            return CompareStringOrdinal(row.name.c_str(), -1, candidate.c_str(), -1, TRUE) == CSTR_EQUAL;
        });
    };
    if (taken(initial)) {
        const auto prefix = initial.substr(0, names::stemLength(initial, directory)) + L" (";
        // Only keep references to similarly named rows, and only until the edit opens.
        const auto less = [](std::wstring_view a, std::wstring_view b) {
            return CompareStringOrdinal(a.data(), static_cast<int>(a.size()),
                                        b.data(), static_cast<int>(b.size()), TRUE) == CSTR_LESS_THAN;
        };
        std::set<std::wstring_view, decltype(less)> used(less);
        const int length = static_cast<int>(prefix.size());
        for (const auto& row : rows) {
            if (row.name.size() >= prefix.size() &&
                CompareStringOrdinal(row.name.c_str(), length, prefix.c_str(), length, TRUE) == CSTR_EQUAL)
                used.emplace(row.name);
        }
        for (size_t i = 2; ; ++i) {
            suggestion = names::numbered(initial, directory, i);
            if (!used.contains(suggestion)) break;
        }
    }
    if (list.beginCreate(folder, suggestion, directory)) {
        draftItem_ = item;
        return;
    }
    auto name = ui::promptForText(window_.handle(), directory ? L"New folder" : L"New file",
                                  directory ? L"Folder name:" : L"File name:", suggestion, window_.theme());
    if (name) {
        draftItem_ = item;
        commitCreate(folder, *name, directory);
    }
}

void App::commitCreate(const Path& folder, const std::wstring& entered, bool directory)
{
    const auto* item = new_items::lookup(std::exchange(draftItem_, 0));
    const auto name = new_items::complete(item, entered);
    if (running_ || navigating_ || folder != tabs_.active().currentPath() ||
        isRecycleBin(folder) || isThisPc(folder)) return;
    if (const auto* why = names::problem(name)) {
        showError(why);
        return;
    }
    FileOp op;
    op.kind = directory ? FileOpKind::NewFolder : FileOpKind::NewFile;
    op.destination = folder;
    op.newName = name;
    runOperation(std::move(op), directory ? L"Creating folder..." : L"Creating file...",
                 false, item && !directory ? item->starter : nullptr);
}

void App::dropFiles(std::vector<Path> paths, DWORD effect, const Path& destination)
{
    if (paths.empty() || destination.empty() || isRecycleBin(destination) || isThisPc(destination) || inBin(tabs_.active())) {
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
    ++searchId_;
    searches_.cancel();
}

std::unique_ptr<SearchEngine> App::makeSearchEngine(const Path& root)
{
    if (root.size() >= 2 && root[1] == L':' && platform::UsnReader::isElevated()) {
        const wchar_t drive = static_cast<wchar_t>(std::towupper(root[0]));
        const auto slot = indexSlot(drive);
        return std::make_unique<platform::MftSearch>(slot);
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
    indexWorker_ = std::thread([this, slot, hwnd, drive] {
        auto read = platform::UsnReader::readVolume(drive, &stopIndex_);
        if (stopIndex_) return;
        indexFailure_.reset();
        size_t count = 0;
        if (!read.ok()) {
            indexFailure_ = std::make_unique<Error>(read.error());
        } else {
            count = read.value().size();
            if (auto saved = platform::MftSearch::saveCache(read.value(), &stopIndex_); !saved.ok()) {
                indexFailure_ = std::make_unique<Error>(saved.error()); // still usable from memory
            }
            slot->set(std::make_shared<const MftIndex>(std::move(read.value())));
        }
        if (!stopIndex_) PostMessageW(hwnd, WM_FC_INDEX_DONE, static_cast<WPARAM>(count), 0);
    });
}

void App::finishIndexBuild(WPARAM count)
{
    if (!indexBuilding_) return;
    if (indexWorker_.joinable()) indexWorker_.join();
    const auto error = std::move(indexFailure_);
    indexBuilding_ = false;
    if (error) {
        showError(error->message, error->win32);
        return;
    }
    const std::wstring text = L"Index built: " + std::to_wstring(count) + L" entries.";
    window_.notify(text);
}

void App::mapProject()
{
    if (mapping_) {
        return; // one run at a time
    }
    const Path folder = tabs_.active().currentPath();
    if (isRecycleBin(folder) || isThisPc(folder) || !Navigator::parent(folder)) {
        showError(L"Open a project folder first. Project Crawler does not map a whole drive.");
        return;
    }
    mapping_ = true;
    window_.commandBar().setCrawlerBusy(true);
    // Detached so closing the app never waits for the script.
    std::thread([folder, keep = window_.crawlerKeepsFile(), hwnd = window_.handle()] {
        auto* result = new platform::ProjectMap(platform::buildProjectMap(folder, keep));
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
    } else if (!platform::copyFileToClipboard(window_.handle(), map->file)) {
        showError(L"The map was written, but it could not be copied to the clipboard.", GetLastError());
    } else {
        window_.notify(L"Project map copied");
    }
}

void App::startSearch(const std::wstring& query, bool committed)
{
    if (inBin(tabs_.active()) || inThisPc(tabs_.active())) {
        return;
    }
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    const SearchFilter filter = SearchFilter::parse(
        query, (static_cast<uint64_t>(now.dwHighDateTime) << 32) | now.dwLowDateTime);
    if (filter.name.empty() && !filter.active()) {
        if (searchActive_) endSearch();
        return;
    }
    if (committed) {
        auto item = query.substr(0, kMaxQueryLength);
        std::erase_if(recentQueries_, [&](const auto& q) { return !_wcsicmp(q.c_str(), item.c_str()); });
        if (recentQueries_.size() == kMaxHistory) recentQueries_.erase(recentQueries_.begin());
        recentQueries_.push_back(std::move(item));
    }
    stopSearchWorker();
    unwatchFolder();
    cancelLoad();
    window_.setSettingsVisible(false);

    Tab& tab = tabs_.active();
    if (!searchActive_) {
        saveView(tab, window_.fileList());
    }
    searchResults_ = Listing{};
    searchResults_.folder = tab.currentPath();
    auto engine = makeSearchEngine(tab.currentPath());
    engine->setFilter(filter);
    searchActive_ = true;
    ++searchId_;

    rendered_ = 0;
    window_.fileList().searchMessage(L"Searching...");
    tab.title = L"Search results";
    window_.fileList().setListing(searchResults_);
    updateCommandState();
    refreshTabStrip();

    const HWND hwnd = window_.handle();
    searches_.submit({searchId_, std::move(engine), tab.currentPath(), filter.name,
        [hwnd](size_t id) { return PostMessageW(hwnd, WM_FC_SEARCH_HITS, id, 0) != FALSE; }});
}

void App::addSearchHits(size_t id)
{
    if (!searchActive_ || id != searchId_) return;
    auto batch = searches_.take(id);
    if (!batch) return;
    auto& rows = searchResults_.entries;
    rows.insert(rows.end(), std::make_move_iterator(batch->entries.begin()),
                std::make_move_iterator(batch->entries.end()));
    auto& list = window_.fileList();
    if (batch->done) list.searchMessage(batch->failed ? L"Search failed" : L"No matching items");
    const auto now = GetTickCount64();
    if (!batch->done && rendered_ && rows.size() < rendered_ * 2 && now - lastPaint_ < 200) return;
    if (!rendered_ || rows.size() != rendered_ || batch->done) {
        list.setSearchResults(searchResults_);
        lastPaint_ = now;
        rendered_ = rows.size();
        updateCommandState();
    }
    if (batch->limited || batch->failed)
        ui::StatusBar::setMessage(window_.handle(), batch->limited ?
            L"Result limit reached. Refine your search." : L"Search incomplete.");
}

void App::endSearch()
{
    window_.searchBox().clear();
    if (!searchActive_) return;
    searchActive_ = false;
    stopSearchWorker();
    window_.fileList().searchMessage(L"This folder is empty");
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
    SetFocus(window_.fileList().handle());
}

void App::undoLast()
{
    Log::info(L"undo: requested, items=" + std::to_wstring(undo_.size()) +
              L" running=" + std::to_wstring(running_ != nullptr) +
              L" navigating=" + std::to_wstring(navigating_));
    if (undo_.empty() || running_ || navigating_ || window_.settingsVisible()) {
        return;
    }
    // Redo replays the original operation on the restored paths.
    FileOp redo = undoOp_;
    redo.kind = undoKind_ == FileOpKind::NewFile ? FileOpKind::Restore : undoKind_;
    redo.toRecycleBin = true;
    redo.sources.clear();
    for (const UndoItem& item : undo_) {
        redo.sources.push_back(item.from);
    }
    if (!undoOp_.newNames.empty()) { redo = FileOp{}; } // a batch rename has no single name to replay
    FileOp op;
    op.kind = FileOpKind::Undo;
    op.undoOf = undoKind_;
    op.undo = std::move(undo_);
    undo_.clear(); // one level: a failed restore is not retried
    runOperation(std::move(op), L"Undoing...");
    redo_ = std::move(redo); // after runOperation, which clears redo_ for every other kind
}

void App::redoLast()
{
    if (redo_.sources.empty() || running_ || navigating_ || window_.settingsVisible()) {
        return;
    }
    FileOp op = std::move(redo_);
    redo_ = FileOp{};
    const FileOpKind kind = op.kind;
    runOperation(std::move(op), kind == FileOpKind::Move     ? L"Moving..."
                                : kind == FileOpKind::Rename ? L"Renaming..."
                                : kind == FileOpKind::Restore ? L"Restoring..."
                                                              : L"Deleting...");
}

// Templates are immutable ASCII/UTF-8 literals. Write once on the operation
// worker, using exclusive creation so a late collision never overwrites a file.
static Result<void> writeStarter(const FileOp& op, OpJob& job, std::string_view bytes)
{
    const auto path = childPath(op.destination, op.newName);
    Path native = path;
    if (!native.starts_with(L"\\\\?\\")) {
        if (native.starts_with(L"\\\\")) native = L"\\\\?\\UNC\\" + native.substr(2);
        else if (native.size() > 2 && native[1] == L':' && native[2] == L'\\')
            native = L"\\\\?\\" + native;
    }
    HANDLE out = CreateFileW(native.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE)
        return Fail(ErrorCode::IoError, L"Cannot create the starter file.", GetLastError());
    DWORD written = 0;
    const BOOL ok = WriteFile(out, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    const DWORD error = ok ? ERROR_WRITE_FAULT : GetLastError();
    const bool stopped = job.cancel.load();
    if (!ok || written != bytes.size() || stopped) {
        FILE_DISPOSITION_INFO remove{TRUE};
        const BOOL cleaned = SetFileInformationByHandle(out, FileDispositionInfo, &remove, sizeof(remove));
        CloseHandle(out);
        if (!cleaned) return Fail(ErrorCode::IoError, L"Could not remove the incomplete file: " + path, error);
        if (stopped) return Fail(ErrorCode::Cancelled, L"Cancelled.");
        return Fail(ErrorCode::IoError, L"Cannot write the starter file.", error);
    }
    CloseHandle(out);
    job.created = path;
    return Ok();
}

void App::runOperation(FileOp op, const wchar_t* text, bool preview, const char* starter)
{
    if (closing_) return;
    auto& panel = window_.statusBar().transfers;
    if (running_) {
        if (op.kind != FileOpKind::Copy && op.kind != FileOpKind::Move && op.kind != FileOpKind::Zip &&
            op.kind != FileOpKind::Extract && !(op.kind == FileOpKind::Delete && op.toRecycleBin)) {
            showError(L"Wait for the current operation to finish.");
            return;
        }
        auto label = transferLabel(op);
        if (!panel.queue.push({std::move(op), std::move(label)})) {
            showError(L"The transfer queue is full. Press Ctrl+J to review queued operations.");
        } else {
            panel.refresh();
            window_.notify(L"Queued. Press Ctrl+J to review transfers.");
        }
        return;
    }
    running_ = std::make_unique<RunningOp>();
    running_->op = std::move(op);
    running_->preview = preview;
    running_->load = loadId_;
    running_->search = searchId_;
    const HWND hwnd = window_.handle();
    auto* current = running_.get();
    current->serial = ++nextSerial_;
    const auto kind = current->op.kind;
    if (isTransfer(kind)) {
        current->title = transferLabel(current->op);
        current->job.item(current->title);
        panel.begin(current->job, text, kind == FileOpKind::Zip || kind == FileOpKind::Extract);
    } else progress_.show(text);
    current->job.conflict = [current, hwnd](const Path& path, Collision type) -> Choice {
        std::unique_lock guard(current->job.lock);
        if (current->job.cancel) return {};
        current->conflictPath = path;
        current->collision = type;
        current->answered = false;
        if (!PostMessageW(hwnd, WM_FC_CONFLICT, current->serial, 0)) return {};
        current->job.wake.wait(guard, [current] { return current->answered || current->job.cancel; });
        return current->job.cancel ? Choice{} : current->answer;
    };
    worker_ = std::thread([run = running_.get(), hwnd, starter] {
        run->job.result = checkNames(run->op, run->preview, run->skipped, pathLess, targetExists,
                                     [run] { return run->job.cancel.load(); });
        const bool naming = run->op.kind == FileOpKind::Rename || run->op.kind == FileOpKind::NewFile ||
                            run->op.kind == FileOpKind::NewFolder;
        if (naming && run->job.cancel) run->job.result = Fail(ErrorCode::Cancelled, L"Cancelled.");
        if (run->job.result.ok() && !run->preview) {
            run->submitted = true;
            if (starter && run->op.kind == FileOpKind::NewFile)
                run->job.result = writeStarter(run->op, run->job, starter);
            else
                platform::FileOps::run(run->op, run->job, hwnd);
        }
        PostMessageW(hwnd, WM_FC_JOB_DONE, 0, 0);
    });
}

static std::wstring extractSummary(const OpJob& job)
{
    return std::to_wstring(job.replaced) + L" replaced, " +
           std::to_wstring(job.completed - job.replaced) + L" new, " +
           std::to_wstring(job.skipped) + L" skipped";
}

void App::finishOperation()
{
    if (!running_) {
        return;
    }
    if (worker_.joinable()) {
        worker_.join(); // the worker has already posted its last message
    }
    window_.refreshPane();
    if (isTransfer(running_->op.kind)) {
        auto& job = running_->job;
        std::wstring state = job.result.ok() ? L"Done" :
            job.result.error().code == ErrorCode::Cancelled ? L"Cancelled" : L"Failed";
        if (!job.result.ok() && job.result.error().win32)
            state += L" (" + std::to_wstring(job.result.error().win32) + L")";
        if (running_->op.kind == FileOpKind::Extract) {
            state += L"  " + extractSummary(job);
            if (!job.result.ok()) state += L"  " + job.result.error().message;
            Log::info(L"Extract to " + running_->op.destination + L": " + state);
        } else if (job.skipped) state += L" (" + std::to_wstring(job.skipped) + L" skipped)";
        if (!job.result.ok() && job.completed) state += L" (" + std::to_wstring(job.completed) + L" completed)";
        if (job.result.ok() && running_->op.kind == FileOpKind::Restore) state = L"Sent to Windows";
        auto receipt = state + L"   " + running_->title;
        if (running_->op.kind == FileOpKind::Extract)
            receipt += L"  ->  " + running_->op.destination;
        window_.statusBar().transfers.finish(receipt);
    } else progress_.hide();

    if (!running_->submitted) {
        // No disk mutation. A cancelled preview or a failed preflight preserves undo.
        auto checked = std::move(running_);
        const auto current = [&] {
            return checked->load == loadId_ && checked->search == searchId_ && !navigating_ &&
                   !running_ && IsWindow(window_.handle());
        };
        if (GetActiveWindow() == window_.handle() && (!GetFocus() || GetFocus() == window_.handle()))
            SetFocus(window_.fileList().handle());
        if (checked->job.cancel) {
            if (!checked->preview && current() && !searchActive_) refreshFolder();
            return;
        }
        if (checked->preview && !current()) return;
        if (!checked->job.result.ok()) {
            const auto& error = checked->job.result.error();
            if (error.code != ErrorCode::Cancelled) showError(error.message, error.win32);
            if (current() && !searchActive_) refreshFolder();
        } else if (checked->preview &&
                   ui::MessageDialog::confirm(window_.handle(), renamePreview(checked->op, checked->skipped),
                                              window_.theme()) && current()) {
            runOperation(std::move(checked->op), L"Renaming...");
        }
        return;
    }
    if (running_->op.kind != FileOpKind::Undo && running_->op.kind != FileOpKind::Eject &&
        (running_->job.completed || (running_->job.result.ok() && !running_->job.skipped))) redo_ = FileOp{};
    Result<void>& result = running_->job.result;
    if (!result.ok()) {
        if (result.error().code != ErrorCode::Cancelled) {
            auto message = result.error().message;
            if (running_->job.completed) message += L"\r\nCompleted items: " + std::to_wstring(running_->job.completed);
            showError(message, result.error().win32);
        }
    } else if (running_->op.kind == FileOpKind::Move) {
        if (running_->op.clipboardSequence && !running_->job.skipped &&
            running_->op.clipboardSequence == GetClipboardSequenceNumber()) {
            platform::clearClipboardFiles(window_.handle(), running_->op.clipboardSequence);
            clipboard_.clear();
        }
    }
    // Only Delete (to Recycle Bin), Rename, Move and NewFile are undoable. Any other operation,
    // including a permanent delete (no resulting items) and Undo itself, clears the record.
    // A cancelled or partly failed operation keeps what did succeed.
    const FileOpKind kind = running_->op.kind;
    if (kind == FileOpKind::Zip || kind == FileOpKind::Extract || kind == FileOpKind::Eject) {
        auto finished = std::move(running_);
        const auto& archive = finished->op;
        if (kind == FileOpKind::Eject) {
            if (result.ok()) {
                window_.notify(L"Media ejected");
                window_.sidebar().refreshDrives();
                if (inThisPc(tabs_.active())) refreshFolder();
            }
            return;
        }
        if (kind == FileOpKind::Extract) {
            if (result.ok()) window_.notify(extractSummary(finished->job));
            else if (result.error().code == ErrorCode::Cancelled)
                window_.notify(L"Extraction cancelled. " + extractSummary(finished->job));
        } else if (result.ok()) window_.notify(L"ZIP created");
        if (result.ok() && archive.openAfter && !navigating_ && loadId_ == finished->load)
            navigateTo(archive.destination);
        else if (!navigating_ && !searchActive_) refreshFolder();
        return;
    }
    if (kind == FileOpKind::Undo && !result.ok()) {
        redo_ = FileOp{}; // a partial or failed undo cannot be replayed safely
    }
    const auto& op = running_->op;
    Path created;
    if (result.ok()) {
        if (kind == FileOpKind::NewFolder) created = childPath(op.destination, op.newName);
        if (kind == FileOpKind::Rename && op.newNames.empty() && op.sources.size() == 1)
            created = renamedPath(op.sources.front(), op.newName);
        if (kind == FileOpKind::Rename && !op.newNames.empty())
            window_.notify(std::to_wstring(op.sources.size()) + L" items renamed");
        if (kind == FileOpKind::Restore) window_.notify(L"Restore requested");
        if (running_->job.skipped) window_.notify(std::to_wstring(running_->job.skipped) + L" item(s) skipped");
        if (kind == FileOpKind::Undo) window_.notify(L"Undo complete");
    }
    if ((kind == FileOpKind::Copy || kind == FileOpKind::Move || kind == FileOpKind::Delete) &&
        !running_->job.completed && running_->job.undo.empty() && (!result.ok() || running_->job.skipped)) {
        // A no-op (including Skip all) leaves the preceding undo record intact.
    } else if ((kind == FileOpKind::Delete && running_->op.toRecycleBin) || kind == FileOpKind::Rename ||
        kind == FileOpKind::Move) {
        undo_ = std::move(running_->job.undo);
        undoKind_ = kind;
        undoOp_.destination = running_->op.destination;
        undoOp_.newName = running_->op.newName;
        undoOp_.newNames = running_->op.newNames;
    } else if (kind == FileOpKind::NewFile && result.ok()) {
        undo_.clear();
        undo_.push_back({running_->job.created, {}});
        undoOp_ = FileOp{};
        undoKind_ = kind;
        created = running_->job.created;
    } else {
        undo_.clear();
    }
    Log::info(L"undo: op " + std::to_wstring(static_cast<int>(kind)) + L" finished, undoable items=" +
              std::to_wstring(undo_.size()));
    running_.reset();
    // The progress dialog can leave focus on nothing, and Ctrl+Z is only translated while the list has it.
    const HWND focus = GetFocus();
    if (GetActiveWindow() == window_.handle() && (focus == nullptr || focus == window_.handle())) {
        Log::info(L"undo: focus was lost, returning it to the file list");
        SetFocus(window_.fileList().handle());
    }
    if (!navigating_ && !created.empty() &&
        withoutTrailingSeparators(created.substr(0, created.find_last_of(L"\\/"))) ==
            withoutTrailingSeparators(tabs_.active().currentPath())) {
        selectAfterLoad_ = std::move(created);
    }
    if (!searchActive_ || !isTransfer(kind)) refreshFolder();
}

} // namespace fc::app