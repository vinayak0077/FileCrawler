#include "ui/operation_dialogs.hpp"
#include "ui/form.hpp"
#include "ui/input_dialog.hpp"
#include "ui/message_dialog.hpp"
#include "core/item_name.hpp"
#include <algorithm>
#include <filesystem>
#include <mutex>
#include <memory>
#include <shobjidl.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <wrl/client.h>
#include <thread>
#include <condition_variable>
#include <atomic>
#include <cwchar>

namespace fc::ui {
namespace {
namespace fs = std::filesystem;
constexpr UINT ready = WM_APP + 51;
constexpr int field = 101, folders = 102, parent = 103, make = 104, openAfter = 105,
              browse = 106, level = 107, note = 108, go = 109, drivesButton = 110,
              beside = 111, resetPath = 112, location = 113, keepDates = 114;

bool recyclePath(const fs::path& path)
{
    for (const auto& part : path)
        if (!_wcsicmp(part.c_str(), L"$Recycle.Bin")) return true;
    return false;
}

// Return S_FALSE on cancel. Only the outer Extract button commits the path.
HRESULT chooseFolder(HWND owner, const Path& start, Path& path)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IFileOpenDialog> picker;
    HRESULT hr = CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(picker.GetAddressOf()));
    if (FAILED(hr)) return hr;
    FILEOPENDIALOGOPTIONS options{};
    if (FAILED(hr = picker->GetOptions(&options))) return hr;
    if (FAILED(hr = picker->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
                                      FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT)))
        return hr;
    picker->SetTitle(L"Choose where to extract the ZIP");
    picker->SetOkButtonLabel(L"Select folder");
    ComPtr<IShellItem> initial;
    if (start.empty()) {
        SHGetKnownFolderItem(FOLDERID_ComputerFolder, KF_FLAG_DEFAULT, nullptr,
                             IID_PPV_ARGS(initial.GetAddressOf()));
    } else {
        SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(initial.GetAddressOf()));
    }
    if (initial) picker->SetFolder(initial.Get());
    hr = picker->Show(owner);
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return S_FALSE;
    if (FAILED(hr)) return hr;
    ComPtr<IShellItem> selected;
    if (FAILED(hr = picker->GetResult(selected.GetAddressOf()))) return hr;
    PWSTR raw = nullptr;
    hr = selected->GetDisplayName(SIGDN_FILESYSPATH, &raw);
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> owned(raw, CoTaskMemFree);
    if (FAILED(hr)) return hr;
    if (!raw || !*raw) return E_FAIL;
    path = raw;
    return S_OK;
}

class Options final : public Form {
    FileOp& op;
    bool extract;
    std::mutex lock;
    std::condition_variable wake;
    std::atomic<bool> stopped{false};
    std::atomic<unsigned> generation{};
    std::thread worker;
    Path pending, displayed;
    std::vector<Path> names_;
    DWORD error{};
    bool requested = false;

    void showPath(const Path& path)
    {
        SetDlgItemTextW(dlg, field, path.c_str());
        SendDlgItemMessageW(dlg, field, EM_SETSEL, path.size(), path.size());
        SendDlgItemMessageW(dlg, field, EM_SCROLLCARET, 0, 0);
    }
    void scan(Path path)
    {
        if (recyclePath(path)) {
            MessageDialog::show(dlg, L"Choose a destination outside the Recycle Bin.", theme, true);
            return;
        }
        displayed = path;
        SetDlgItemTextW(dlg, location, path.empty() ? L"This PC" : path.c_str());
        EnableWindow(GetDlgItem(dlg, parent), !path.empty());
        showPath(path);
        SetDlgItemTextW(dlg, note, L"Reading folders...");
        SendDlgItemMessageW(dlg, folders, LB_RESETCONTENT, 0, 0);
        {
            std::lock_guard guard(lock);
            pending = std::move(path);
            requested = true;
            ++generation;
        }
        wake.notify_one();
    }
    void loop()
    {
        for (;;) {
            std::unique_lock guard(lock);
            wake.wait(guard, [&] { return requested || stopped; });
            if (stopped) return;
            const auto id = generation.load();
            const Path dir = pending;
            requested = false;
            guard.unlock();
            DWORD err = 0;
            std::vector<Path> rows;
            try {
                if (dir.empty()) {
                    DWORD drives = GetLogicalDrives();
                    for (int i = 0; i < 26; ++i)
                        if (drives & (1u << i)) rows.push_back(Path(1, static_cast<wchar_t>(L'A' + i)) + L":\\");
                } else {
                    std::error_code ec;
                    fs::directory_iterator it(dir, fs::directory_options::none, ec), end;
                    while (!ec && it != end && !stopped && id == generation && rows.size() < 4096) {
                        const auto name = it->path().filename();
                        const DWORD a = GetFileAttributesW(it->path().c_str());
                        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) &&
                            !(a & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) &&
                            !recyclePath(name)) rows.push_back(name.native());
                        it.increment(ec);
                    }
                    err = ec.value();
                }
                std::sort(rows.begin(), rows.end());
            } catch (...) { err = ERROR_INVALID_NAME; }
            guard.lock();
            if (stopped || id != generation) continue;
            names_ = std::move(rows);
            error = err;
            PostMessageW(dlg, ready, id, 0);
        }
    }
    void closing() override
    {
        { std::lock_guard guard(lock); stopped = true; }
        wake.notify_all();
        if (worker.joinable()) {
            CancelSynchronousIo(worker.native_handle());
            worker.join();
        }
    }
    Path archiveFolder() const
    {
        return fs::path(op.sources.empty() ? op.destination : op.sources.front()).parent_path().native();
    }
    void suggested()
    {
        const auto dir = archiveFolder();
        if (recyclePath(dir)) {
            scan({});
            return;
        }
        scan(dir);
        showPath(op.destination);
    }
    void build() override
    {
        add(L"STATIC", extract ? L"Destination folder" : L"Archive path", 0, 16, 14, 450, 20);
        HWND edit = add(L"EDIT", op.destination.c_str(), field, 16, 38, extract ? 384 : 448, 24,
                        WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL);
        SendMessageW(edit, EM_SETLIMITTEXT, 32760, 0);
        if (extract) {
            button(L"Browse...", browse, 408, 35, 96);
            button(L"This PC", drivesButton, 16, 76, 80);
            button(L"ZIP location", beside, 104, 76, 106);
            button(L"Suggested", resetPath, 218, 76, 100);
            button(L"New folder", make, 326, 76, 106);
            button(L"Go", go, 440, 76, 64);
            button(L"Up", parent, 16, 116, 56);
            add(L"STATIC", L"", location, 82, 122, 422, 22, SS_PATHELLIPSIS | SS_NOPREFIX);
            add(L"LISTBOX", L"Folders", folders, 16, 154, 488, 124,
                LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP | WS_BORDER);
            add(L"STATIC", L"", note, 16, 284, 488, 20, SS_ENDELLIPSIS | SS_NOPREFIX);
            add(L"BUTTON", L"Open folder after extraction", openAfter, 16, 314, 270, 28,
                BS_AUTOCHECKBOX | WS_TABSTOP);
            add(L"BUTTON", L"Keep ZIP dates on replaced files", keepDates, 16, 343, 284, 26,
                BS_AUTOCHECKBOX | WS_TABSTOP);
            CheckDlgButton(dlg, keepDates, op.preserveReplacementTimes ? BST_CHECKED : BST_UNCHECKED);
            worker = std::thread([this] { loop(); });
            suggested();
        } else {
            add(L"STATIC", L"Compression", 0, 16, 80, 110, 22);
            HWND combo = add(L"COMBOBOX", L"", level, 130, 76, 334, 150, WS_TABSTOP | CBS_DROPDOWNLIST);
            for (auto s : {L"Store only", L"Fast", L"Normal", L"Maximum"})
                SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
            SendMessageW(combo, CB_SETCURSEL, 2, 0);
            const auto start = op.destination.find_last_of(L"\\/") + 1;
            SendMessageW(edit, EM_SETSEL, start, op.destination.size() - 4);
        }
        button(extract ? L"Extract" : L"Create", IDOK, extract ? 304 : 264, extract ? 338 : 120, 96, true);
        button(L"Cancel", IDCANCEL, extract ? 408 : 368, extract ? 338 : 120, 96);
    }
    bool event(UINT msg, WPARAM wp, LPARAM) override
    {
        if (msg == ready && wp == generation.load()) {
            std::vector<Path> rows;
            DWORD err;
            { std::lock_guard guard(lock); rows.swap(names_); err = error; }
            const auto status = err ? L"Cannot browse (error " + std::to_wstring(err) + L")" :
                Path(rows.empty() ? L"No visible subfolders. Choose Browse or enter a path above." :
                     rows.size() == 4096 ? L"First 4096 folders shown. Browse to see more." :
                     L"Click to select a folder. Double-click to look inside.");
            SetDlgItemTextW(dlg, note, status.c_str());
            HWND list = GetDlgItem(dlg, folders);
            SendMessageW(list, WM_SETREDRAW, FALSE, 0);
            for (auto& name : rows) SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
            SendMessageW(list, WM_SETREDRAW, TRUE, 0);
            InvalidateRect(list, nullptr, TRUE);
            return true;
        }
        if (msg != WM_COMMAND) return false;
        const auto id = LOWORD(wp);
        if (id == field || id == level || id == openAfter || id == keepDates) return false;
        Path path = read(field);
        if (id == folders || (id == IDOK && extract && GetFocus() == GetDlgItem(dlg, folders))) {
            if (id == folders && HIWORD(wp) != LBN_DBLCLK && HIWORD(wp) != LBN_SELCHANGE) return false;
            auto i = SendDlgItemMessageW(dlg, folders, LB_GETCURSEL, 0, 0);
            if (i == LB_ERR) return true;
            const auto len = SendDlgItemMessageW(dlg, folders, LB_GETTEXTLEN, i, 0);
            if (len < 0) return true;
            Path name(static_cast<size_t>(len) + 1, 0);
            SendDlgItemMessageW(dlg, folders, LB_GETTEXT, i, reinterpret_cast<LPARAM>(name.data()));
            name.resize(len);
            path = (fs::path(displayed) / name).native();
            if (id == folders && HIWORD(wp) == LBN_SELCHANGE) showPath(path);
            else scan(path);
        } else if (id == parent) {
            fs::path p(displayed);
            scan(p == p.root_path() ? Path{} : p.parent_path().native());
        } else if (id == drivesButton) {
            scan({});
        } else if (id == beside) {
            scan(archiveFolder());
        } else if (id == resetPath) {
            suggested();
        } else if (id == browse) {
            Path chosen;
            const auto hr = chooseFolder(dlg, displayed, chosen);
            if (hr == S_OK) scan(std::move(chosen));
            else if (FAILED(hr))
                MessageDialog::show(dlg, L"Could not open the folder picker. Use the list or type a path.", theme, true);
        } else if (id == go) {
            if (!path.empty() && !fs::path(path).is_absolute())
                MessageDialog::show(dlg, L"Enter a full folder path or choose Browse.", theme, true);
            else scan(path);
        } else if (id == make) {
            if (!fs::path(path).is_absolute() || recyclePath(path)) {
                MessageDialog::show(dlg, L"Select a destination folder first.", theme, true);
                return true;
            }
            const auto name = promptForText(dlg, L"New folder", L"Created when extraction starts:", L"New folder", theme);
            if (name) {
                if (auto why = names::problem(*name)) MessageDialog::show(dlg, why, theme, true);
                else {
                    showPath((fs::path(path) / *name).native());
                    SetFocus(GetDlgItem(dlg, field));
                }
            }
        } else if (id == IDOK) {
            if (!fs::path(path).is_absolute()) {
                MessageDialog::show(dlg, L"Enter a full destination path.", theme, true);
                return true;
            }
            if (extract && recyclePath(path)) {
                MessageDialog::show(dlg, L"Choose a destination outside the Recycle Bin.", theme, true);
                return true;
            }
            if (extract) {
                op.openAfter = IsDlgButtonChecked(dlg, openAfter) == BST_CHECKED;
                op.preserveReplacementTimes = IsDlgButtonChecked(dlg, keepDates) == BST_CHECKED;
            }
            else {
                if (fs::path(path).filename().empty()) {
                    MessageDialog::show(dlg, L"Enter an archive filename.", theme, true);
                    return true;
                }
                if (_wcsicmp(fs::path(path).extension().c_str(), L".zip")) path += L".zip";
                if (auto why = names::problem(fs::path(path).filename().native())) {
                    MessageDialog::show(dlg, why, theme, true);
                    return true;
                }
                constexpr int levels[]{0,1,6,9};
                auto i = SendDlgItemMessageW(dlg, level, CB_GETCURSEL, 0, 0);
                if (i < 0 || i >= 4) return true;
                op.compression = levels[i];
            }
            op.destination = std::move(path);
            EndDialog(dlg, IDOK);
        } else return false;
        return true;
    }
public:
    Options(const Theme& t, FileOp& file) : Form(t), op(file), extract(file.kind == FileOpKind::Extract) {}
    ~Options() override { closing(); }
};

Path describeVersion(uint64_t bytes, uint64_t ticks)
{
    Path size = std::to_wstring(bytes);
    for (size_t n = size.size(); n > 3; n -= 3) size.insert(n - 3, 1, L',');
    FILETIME utc{static_cast<DWORD>(ticks), static_cast<DWORD>(ticks >> 32)}, local{};
    SYSTEMTIME t{};
    if (!ticks || !FileTimeToLocalFileTime(&utc, &local) || !FileTimeToSystemTime(&local, &t))
        return size + L" B   (date unavailable)";
    wchar_t date[40]{};
    swprintf_s(date, L"%04u-%02u-%02u  %02u:%02u:%02u", unsigned(t.wYear), unsigned(t.wMonth),
               unsigned(t.wDay), unsigned(t.wHour), unsigned(t.wMinute), unsigned(t.wSecond));
    return size + L" B    " + date;
}

// A fixed page of controls keeps memory and HWND count independent of ZIP size.
class SelectFiles final : public Form {
    static constexpr size_t count = 6;
    ConflictFiles& rows;
    size_t start = 0;
    HWND checks[count]{}, names[count]{}, incoming[count]{}, existing[count]{};
    void refresh()
    {
        const auto end = (std::min)(start + count, rows.size());
        const auto range = std::to_wstring(start + 1) + L" - " + std::to_wstring(end) +
                           L" of " + std::to_wstring(rows.size());
        SetDlgItemTextW(dlg, 201, range.c_str());
        EnableWindow(GetDlgItem(dlg, 202), start != 0);
        EnableWindow(GetDlgItem(dlg, 203), end < rows.size());
        for (size_t i = 0; i < count; ++i) {
            const bool used = start + i < end;
            for (HWND control : {checks[i], names[i], incoming[i], existing[i]})
                ShowWindow(control, used ? SW_SHOW : SW_HIDE);
            if (!used) continue;
            const auto& row = rows[start + i];
            SendMessageW(checks[i], BM_SETCHECK, row.replace ? BST_CHECKED : BST_UNCHECKED, 0);
            SetWindowTextW(names[i], row.name.c_str());
            SetWindowTextW(incoming[i], describeVersion(row.incomingBytes, row.incomingTime).c_str());
            SetWindowTextW(existing[i], describeVersion(row.existingBytes, row.existingTime).c_str());
        }
    }
    void build() override
    {
        add(L"STATIC", L"Check files to replace. Unchecked files keep their existing contents.", 0, 16, 12, 612, 20);
        add(L"STATIC", L"Incoming file", 0, 44, 42, 280, 20);
        add(L"STATIC", L"Existing file", 0, 346, 42, 280, 20);
        for (size_t i = 0; i < count; ++i) {
            const int y = 66 + static_cast<int>(i) * 48;
            checks[i] = add(L"BUTTON", L"", 300 + static_cast<int>(i), 16, y, 24, 21, WS_TABSTOP | BS_AUTOCHECKBOX);
            names[i] = add(L"EDIT", L"", 400 + static_cast<int>(i), 44, y, 584, 21,
                           ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP);
            incoming[i] = add(L"STATIC", L"", 0, 44, y + 22, 296, 20, SS_NOPREFIX);
            existing[i] = add(L"STATIC", L"", 0, 346, y + 22, 284, 20, SS_NOPREFIX);
        }
        add(L"STATIC", L"", 201, 16, 370, 152, 22);
        button(L"Previous", 202, 170, 364, 88);
        button(L"Next", 203, 266, 364, 76);
        button(L"Apply selection", 204, 384, 364, 144);
        button(L"Cancel", IDCANCEL, 536, 364, 92, true);
        refresh();
    }
    bool event(UINT m, WPARAM wp, LPARAM) override
    {
        if (m != WM_COMMAND || HIWORD(wp) != BN_CLICKED) return false;
        const auto id = LOWORD(wp);
        if (id >= 300 && id < 306) {
            const size_t i = start + (id - 300);
            if (i < rows.size()) rows[i].replace = IsDlgButtonChecked(dlg, id) == BST_CHECKED;
        } else if (id == 204) EndDialog(dlg, IDOK);
        else if (id == 202 || id == 203) {
            if (id == 202 && start >= count) start -= count;
            if (id == 203 && start + count < rows.size()) start += count;
            refresh();
            SetFocus(checks[0]);
        } else return false;
        return true;
    }
public:
    SelectFiles(const Theme& t, ConflictFiles& files) : Form(t), rows(files) {}
};

class Review final : public Form {
    const Path& folder;
    ConflictFiles& rows;
    void build() override
    {
        const auto title = std::to_wstring(rows.size()) +
            (rows.size() == 1 ? L" file already exists in this destination." : L" files already exist in this destination.");
        add(L"STATIC", title.c_str(), 0, 16, 14, 492, 20);
        add(L"EDIT", folder.c_str(), 111, 16, 40, 492, 22, ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP);
        add(L"STATIC", rows.front().name.c_str(), 0, 16, 72, 492, 22, SS_PATHELLIPSIS | SS_NOPREFIX);
        button(L"Replace all", 101, 16, 110, 138);
        button(L"Select replacements...", 102, 162, 110, 200);
        button(L"Skip all", 103, 370, 110, 138);
        button(L"Keep both", 104, 16, 150, 138);
        button(L"Cancel", IDCANCEL, 370, 150, 138, true);
    }
    bool event(UINT m, WPARAM wp, LPARAM) override
    {
        if (m != WM_COMMAND || HIWORD(wp) != BN_CLICKED) return false;
        const int command = LOWORD(wp);
        if (command < 101 || command > 104) return false;
        if (command == 102 &&
            SelectFiles(theme, rows).run(dlg, L"Select replacements", 644, 410, IDCANCEL) != IDOK)
            return true;
        // Return the exact command. Closing the window can never approve a replacement.
        EndDialog(dlg, command);
        return true;
    }
public:
    Review(const Theme& t, const Path& path, ConflictFiles& files) : Form(t), folder(path), rows(files) {}
};

class Conflict final : public Form {
public:
    Path path;
    Collision type;
    Choice answer;
    Conflict(const Theme& t, Path p, Collision c) : Form(t), path(std::move(p)), type(c) {}
    void build() override
    {
        add(L"STATIC", type == Collision::Folders ? L"Merge folders? Windows will ask about nested conflicts." :
            type == Collision::Mixed ? L"A file and folder cannot replace each other." :
            L"A file with this name already exists.", 0, 16, 14, 456, 24);
        add(L"EDIT", path.c_str(), 104, 16, 40, 456, 54, ES_READONLY | ES_MULTILINE | WS_VSCROLL | WS_TABSTOP);
        add(L"BUTTON", L"Apply to remaining conflicts of this type", 105, 16, 100, 444, 24,
            WS_TABSTOP | BS_AUTOCHECKBOX);
        if (type != Collision::Mixed) button(type == Collision::Folders ? L"Merge" : L"Replace", 101, 16, 140, 104);
        button(L"Skip", 102, 132, 140, 104);
        button(L"Keep both", 103, 248, 140, 108);
        button(L"Cancel", IDCANCEL, 368, 140, 104, true);
    }
    bool event(UINT m, WPARAM wp, LPARAM) override
    {
        if (m != WM_COMMAND || LOWORD(wp) < 101 || LOWORD(wp) > 103) return false;
        answer.action = LOWORD(wp) == 102 ? Decision::Skip : LOWORD(wp) == 103 ? Decision::Both :
            type == Collision::Folders ? Decision::Merge : Decision::Replace;
        answer.remaining = IsDlgButtonChecked(dlg, 105) == BST_CHECKED;
        EndDialog(dlg, IDOK);
        return true;
    }
};
}

bool archiveOptions(HWND owner, const Theme& theme, FileOp& op)
{
    const bool extract = op.kind == FileOpKind::Extract;
    return Options(theme, op).run(owner, extract ? L"Extract ZIP" : L"Create ZIP",
                                   extract ? 520 : 480, extract ? 386 : 166, field) == IDOK;
}
Choice reviewFiles(HWND owner, const Theme& theme, const Path& folder, ConflictFiles& rows)
{
    if (rows.empty()) return {};
    Review form(theme, folder, rows);
    switch (form.run(owner, L"Resolve file conflicts", 524, 196, IDCANCEL)) {
    case 101: return {Decision::Replace, true};
    case 102: return {Decision::Selected, true};
    case 103: return {Decision::Skip, true};
    case 104: return {Decision::Both, true};
    default: return {};
    }
}

Choice resolveConflict(HWND owner, const Theme& theme, const Path& path, Collision type)
{
    Conflict form(theme, path, type);
    form.run(owner, L"Resolve conflict", 488, 186, IDCANCEL);
    return form.answer;
}
} // namespace fc::ui
