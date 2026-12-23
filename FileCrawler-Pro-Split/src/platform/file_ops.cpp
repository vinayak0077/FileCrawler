#include "platform/file_ops.hpp"
#include "platform/archive_job.hpp"
#include "platform/drive_eject.hpp"
#include "core/item_name.hpp"
#include <array>
#include "platform/conflict_files.hpp"
#include <set>
#include <optional>

#include <shellapi.h>
#include <cstddef>
#include <string>
#include <shlobj.h>
#include <shobjidl.h>
#include <memory>
#include <vector>
#include <wrl/client.h>

#include "platform/op_progress_sink.hpp"

namespace fc::platform {

namespace {

using Microsoft::WRL::ComPtr;

class ComScope {
public:
    ComScope() : hr_(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) {}
    ~ComScope()
    {
        if (SUCCEEDED(hr_)) {
            CoUninitialize();
        }
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;
    bool ok() const { return SUCCEEDED(hr_) || hr_ == RPC_E_CHANGED_MODE; }

private:
    HRESULT hr_;
};

Error hresultError(HRESULT hr, const wchar_t* what)
{
    ErrorCode code = ErrorCode::IoError;
    if (hr == E_ABORT || hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        code = ErrorCode::Cancelled;
    } else if (hr == E_ACCESSDENIED || hr == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED)) {
        code = ErrorCode::AccessDenied;
    } else if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ||
               hr == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) {
        code = ErrorCode::NotFound;
    }
    return Fail(code, what, static_cast<unsigned long>(hr));
}

// folder\name, or folder\stem (n).ext when the name is taken. Never overwrites.
Path uniquePath(const Path& folder, const std::wstring& name)
{
    Path base = folder;
    if (!base.empty() && base.back() != L'\\') {
        base += L'\\';
    }
    const size_t dot = name.find_last_of(L'.');
    const size_t split = (dot == std::wstring::npos || dot == 0) ? name.size() : dot;
    Path path = base + name;
    for (int n = 2; GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; ++n) {
        path = base + name.substr(0, split) + L" (" + std::to_wstring(n) + L")" + name.substr(split);
    }
    return path;
}

HRESULT queueItems(IFileOperation* fileOp, const FileOp& op, IShellItem* destination, OpJob& job)
{
    if (op.kind == FileOpKind::NewFolder) {
        return fileOp->NewItem(destination, FILE_ATTRIBUTE_DIRECTORY, op.newName.c_str(), nullptr,
                               nullptr);
    }
    for (size_t i = 0; i < op.sources.size(); ++i) {
        if (job.cancel) return E_ABORT;
        const auto* proposed = op.newNames.empty() ? nullptr : op.newNames[i].c_str();
        ComPtr<IShellItem> item;
        HRESULT hr = SHCreateItemFromParsingName(op.sources[i].c_str(), nullptr,
                                                 IID_PPV_ARGS(item.GetAddressOf()));
        if (FAILED(hr)) {
            return hr;
        }
        switch (op.kind) {
        case FileOpKind::Copy:
            hr = fileOp->CopyItem(item.Get(), destination, proposed, nullptr);
            break;
        case FileOpKind::Move:
            hr = fileOp->MoveItem(item.Get(), destination, proposed, nullptr);
            break;
        case FileOpKind::Delete:
            hr = fileOp->DeleteItem(item.Get(), nullptr);
            break;
        case FileOpKind::Rename:
            hr = fileOp->RenameItem(item.Get(), (op.newNames.empty() ? op.newName : op.newNames[i]).c_str(),
                                    nullptr);
            break;
        default:
            break;
        }
        if (FAILED(hr)) {
            return hr;
        }
        if (op.kind == FileOpKind::Rename && op.newNames.empty()) {
            break;
        }
    }
    return S_OK;
}

// Puts each recorded item back where it came from (Move/Delete) or under its old name (Rename).
// Never overwrites: a taken name is left to the shell's own conflict prompt. Items that can no
// longer be found (gone from the Recycle Bin, moved again, folder deleted) are skipped and counted.
// Returns S_FALSE when nothing could be queued.
HRESULT queueUndo(IFileOperation* fileOp, const FileOp& op, size_t& skipped, OpJob& job)
{
    size_t queued = 0;
    for (const UndoItem& entry : op.undo) {
        if (job.cancel) return E_ABORT;
        if (op.undoOf == FileOpKind::NewFile) { // undo of a create: the new item goes to the Recycle Bin
            ComPtr<IShellItem> created;
            if (SUCCEEDED(SHCreateItemFromParsingName(entry.from.c_str(), nullptr,
                                                      IID_PPV_ARGS(created.GetAddressOf()))) &&
                SUCCEEDED(fileOp->DeleteItem(created.Get(), nullptr))) {
                ++queued;
            } else {
                ++skipped;
            }
            continue;
        }
        const size_t slash = entry.from.find_last_of(L"\\/");
        if (slash == Path::npos || slash == 0 || entry.now.empty()) {
            ++skipped;
            continue;
        }
        Path folder = entry.from.substr(0, slash);
        if (folder.size() == 2 && folder[1] == L':') {
            folder += L'\\'; // drive root
        }
        const std::wstring name = entry.from.substr(slash + 1);

        ComPtr<IShellItem> now;
        SFGAOF attributes = 0;
        if (FAILED(SHCreateItemFromIDList(reinterpret_cast<PCIDLIST_ABSOLUTE>(entry.now.data()),
                                          IID_PPV_ARGS(now.GetAddressOf()))) ||
            FAILED(now->GetAttributes(SFGAO_VALIDATE, &attributes))) { // SFGAO_VALIDATE: item must still exist
            ++skipped;
            continue;
        }
        HRESULT hr = S_OK;
        if (op.undoOf == FileOpKind::Rename) {
            hr = fileOp->RenameItem(now.Get(), name.c_str(), nullptr);
        } else {
            ComPtr<IShellItem> parent;
            hr = SHCreateItemFromParsingName(folder.c_str(), nullptr, IID_PPV_ARGS(parent.GetAddressOf()));
            if (SUCCEEDED(hr)) {
                hr = fileOp->MoveItem(now.Get(), parent.Get(), name.c_str(), nullptr);
            }
        }
        if (FAILED(hr)) {
            ++skipped;
        } else {
            ++queued;
        }
    }
    return queued > 0 ? S_OK : S_FALSE;
}

// System.Recycle.DeletedFrom: the folder an item was deleted from.
const PROPERTYKEY kDeletedFrom = {{0x9B174B33, 0x40FF, 0x11D2, {0xA2, 0x7E, 0x00, 0xC0, 0x4F, 0xC3, 0x08, 0x71}}, 2};

std::wstring takeString(PWSTR text)
{
    std::wstring result = text != nullptr ? text : L"";
    CoTaskMemFree(text);
    return result;
}

// True if the Recycle Bin item was deleted from one of the wanted full paths. The shell may hide the
// extension in the display name, so the extension of the stored file is tried as well.
bool isWantedBinItem(IShellItem* item, const std::vector<Path>& wanted)
{
    ComPtr<IShellItem2> item2;
    PWSTR text = nullptr;
    if (FAILED(item->QueryInterface(IID_PPV_ARGS(item2.GetAddressOf()))) ||
        FAILED(item2->GetString(kDeletedFrom, &text))) {
        return false;
    }
    Path folder = takeString(text);
    if (!folder.empty() && folder.back() != L'\\') {
        folder += L'\\';
    }
    std::wstring name;
    text = nullptr;
    if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &text))) {
        name = takeString(text);
    }
    std::wstring ext;
    text = nullptr;
    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &text))) {
        const std::wstring stored = takeString(text);
        const size_t dot = stored.find_last_of(L'.');
        const size_t slash = stored.find_last_of(L'\\');
        if (dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash)) {
            ext = stored.substr(dot);
        }
    }
    for (const Path& path : wanted) {
        if (_wcsicmp(path.c_str(), (folder + name).c_str()) == 0 ||
            (!ext.empty() && _wcsicmp(path.c_str(), (folder + name + ext).c_str()) == 0)) {
            return true;
        }
    }
    return false;
}

// The Recycle Bin's items, or only those deleted from the wanted paths. Nothing is cached.
HRESULT binItems(OpJob& job, const std::vector<Path>& wanted, std::vector<ComPtr<IShellItem>>& out)
{
    ComPtr<IShellItem> bin;
    HRESULT hr = SHGetKnownFolderItem(FOLDERID_RecycleBinFolder, KF_FLAG_DEFAULT, nullptr,
                                      IID_PPV_ARGS(bin.GetAddressOf()));
    if (FAILED(hr)) {
        return hr;
    }
    ComPtr<IEnumShellItems> items;
    hr = bin->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(items.GetAddressOf()));
    if (FAILED(hr)) {
        return hr;
    }
    ComPtr<IShellItem> item;
    while ((hr = items->Next(1, item.ReleaseAndGetAddressOf(), nullptr)) == S_OK) {
        if (job.cancel) return E_ABORT;
        if (wanted.empty() || isWantedBinItem(item.Get(), wanted)) {
            out.push_back(item);
        }
    }
    // Multiple deleted versions can have the same display path. Never expand a
    // selection into a larger permanent deletion than the user confirmed.
    if (!wanted.empty() && out.size() > wanted.size()) return HRESULT_FROM_WIN32(ERROR_DUP_NAME);
    return FAILED(hr) ? hr : S_OK;
}

// The shell's own "undelete" verb on the bin items (empty sources = all). Conflict prompts are the shell's.
Result<void> restoreFromBin(const FileOp& op, OpJob& job, HWND owner)
{
    std::vector<ComPtr<IShellItem>> items;
    HRESULT hr = binItems(job, op.sources, items);
    if (FAILED(hr)) {
        return hresultError(hr, L"Cannot read the Recycle Bin");
    }
    if (items.empty()) {
        return Fail(ErrorCode::NotFound, L"The items are no longer in the Recycle Bin.");
    }
    using Pidl = std::unique_ptr<ITEMIDLIST, decltype(&ILFree)>;
    std::vector<Pidl> owned; // the child pointers point into these
    std::vector<PCUITEMID_CHILD> children;
    ComPtr<IShellFolder> folder;
    for (const ComPtr<IShellItem>& item : items) {
        if (job.cancel) return Fail(ErrorCode::Cancelled, L"Cancelled.");
        PIDLIST_ABSOLUTE full = nullptr;
        if (FAILED(SHGetIDListFromObject(item.Get(), &full))) {
            return Fail(ErrorCode::IoError, L"Cannot read a Recycle Bin item");
        }
        owned.emplace_back(full, &ILFree);
        PCUITEMID_CHILD child = nullptr;
        ComPtr<IShellFolder> parent;
        if (FAILED(SHBindToParent(full, IID_PPV_ARGS(parent.GetAddressOf()), &child))) {
            return Fail(ErrorCode::IoError, L"Cannot read a Recycle Bin item");
        }
        if (!folder) {
            folder = parent;
        }
        children.push_back(child);
    }
    ComPtr<IContextMenu> menu;
    hr = folder->GetUIObjectOf(owner, static_cast<UINT>(children.size()), children.data(),
                               __uuidof(IContextMenu), nullptr, reinterpret_cast<void**>(menu.GetAddressOf()));
    if (FAILED(hr)) {
        return hresultError(hr, L"Cannot restore from the Recycle Bin");
    }
    HMENU popup = CreatePopupMenu(); // QueryContextMenu registers the verbs; the menu is never shown
    if (!popup) {
        return Fail(ErrorCode::IoError, L"Cannot create the menu", GetLastError());
    }
    hr = menu->QueryContextMenu(popup, 0, 1, 0x7FFF, CMF_NORMAL);
    if (SUCCEEDED(hr)) {
        CMINVOKECOMMANDINFOEX info{};
        info.cbSize = sizeof(info);
        info.fMask = CMIC_MASK_UNICODE;
        info.hwnd = owner;
        info.lpVerb = "undelete";
        info.lpVerbW = L"undelete";
        info.nShow = SW_SHOWNORMAL;
        job.cancellable = false; // the native restore verb controls cancellation after handoff
        hr = job.cancel ? E_ABORT : menu->InvokeCommand(reinterpret_cast<CMINVOKECOMMANDINFO*>(&info));
    }
    DestroyMenu(popup);
    if (FAILED(hr)) {
        return hresultError(hr, L"Restore failed");
    }
    if (!op.sources.empty() && items.size() < op.sources.size()) {
        const std::wstring message = std::to_wstring(op.sources.size() - items.size()) +
                                     L" item(s) were no longer in the Recycle Bin.";
        return Fail(ErrorCode::NotFound, message.c_str());
    }
    job.percent = 100;
    return Ok();
}

// Queues the chosen bin items for permanent deletion. S_FALSE when none could be found.
HRESULT queuePurge(IFileOperation* fileOp, const FileOp& op, size_t& skipped, OpJob& job)
{
    std::vector<ComPtr<IShellItem>> items;
    HRESULT hr = binItems(job, op.sources, items);
    if (FAILED(hr)) {
        return hr;
    }
    skipped = op.sources.size() > items.size() ? op.sources.size() - items.size() : 0;
    for (const ComPtr<IShellItem>& item : items) {
        if (job.cancel) return E_ABORT;
        hr = fileOp->DeleteItem(item.Get(), nullptr);
        if (FAILED(hr)) {
            return hr;
        }
    }
    return items.empty() ? S_FALSE : S_OK;
}

Result<void> execute(const FileOp& op, OpJob& job, HWND owner, bool replace = false)
{
    const bool needsSources = op.kind != FileOpKind::NewFolder && op.kind != FileOpKind::NewFile &&
                              op.kind != FileOpKind::Undo && op.kind != FileOpKind::Restore &&
                              op.kind != FileOpKind::Purge; // the last two: empty = the whole bin
    const bool needsDestination = op.kind == FileOpKind::Copy || op.kind == FileOpKind::Move ||
                                  op.kind == FileOpKind::NewFolder || op.kind == FileOpKind::NewFile;
    const bool needsName = op.kind == FileOpKind::Rename || op.kind == FileOpKind::NewFolder ||
                           op.kind == FileOpKind::NewFile;
    if ((needsSources && op.sources.empty()) || (op.kind == FileOpKind::Undo && op.undo.empty()) ||
        (needsDestination && op.destination.empty()) ||
        (needsName && op.newName.empty()) ||
        (!op.newNames.empty() && op.newNames.size() != op.sources.size())) {
        return Fail(ErrorCode::InvalidArgument, L"The file operation is incomplete");
    }

    ComScope com;
    if (!com.ok()) {
        return Fail(ErrorCode::IoError, L"COM initialization failed");
    }

    if (op.kind == FileOpKind::Restore) {
        return restoreFromBin(op, job, owner);
    }

    ComPtr<IFileOperation> fileOp;
    HRESULT hr = CoCreateInstance(__uuidof(FileOperation), nullptr, CLSCTX_ALL,
                                  IID_PPV_ARGS(fileOp.GetAddressOf()));
    if (FAILED(hr)) {
        return hresultError(hr, L"Cannot create the file operation");
    }

    // Suppress progress only. Shell retains access, elevation and nested conflict UI.
    DWORD flags = FOF_SILENT | FOFX_ADDUNDORECORD;
    if ((op.kind == FileOpKind::Delete && op.toRecycleBin) ||
        (op.kind == FileOpKind::Undo && op.undoOf == FileOpKind::NewFile)) {
        flags |= FOF_ALLOWUNDO;
    }
    if (op.kind == FileOpKind::Purge || (op.kind == FileOpKind::Delete && !op.toRecycleBin)) {
        flags |= FOF_NOCONFIRMATION; // the app already asked
    }
    // Only this explicitly approved regular file can be replaced. Never apply this
    // flag to a folder merge, unrelated items, or a whole transfer queue.
    if (replace) flags |= FOF_NOCONFIRMATION;
    hr = fileOp->SetOperationFlags(flags);
    if (FAILED(hr)) return hresultError(hr, L"Cannot configure the file operation");
    if (owner) fileOp->SetOwnerWindow(owner);

    ComPtr<IShellItem> destination;
    if (needsDestination) {
        hr = SHCreateItemFromParsingName(op.destination.c_str(), nullptr,
                                         IID_PPV_ARGS(destination.GetAddressOf()));
        if (FAILED(hr)) {
            return hresultError(hr, L"Cannot open the destination folder");
        }
    }

    ComPtr<IFileOperationProgressSink> sink;
    sink.Attach(new OpProgressSink(job, isTransfer(op.kind) ? nullptr : owner));
    DWORD cookie = 0;
    hr = fileOp->Advise(sink.Get(), &cookie);
    if (FAILED(hr)) return hresultError(hr, L"Cannot monitor the file operation");

    size_t skipped = 0;
    if (op.kind == FileOpKind::NewFile) {
        job.created = uniquePath(op.destination, op.newName);
        const std::wstring name = job.created.substr(job.created.find_last_of(L'\\') + 1);
        hr = fileOp->NewItem(destination.Get(), FILE_ATTRIBUTE_NORMAL, name.c_str(), nullptr, nullptr);
    } else {
        hr = op.kind == FileOpKind::Undo    ? queueUndo(fileOp.Get(), op, skipped, job)
             : op.kind == FileOpKind::Purge ? queuePurge(fileOp.Get(), op, skipped, job)
                                            : queueItems(fileOp.Get(), op, destination.Get(), job);
    }
    BOOL aborted = FALSE;
    if (job.cancel) hr = E_ABORT;
    if (hr == S_OK) { // S_FALSE: nothing could be queued
        hr = fileOp->PerformOperations();
        const auto status = fileOp->GetAnyOperationsAborted(&aborted);
        if (SUCCEEDED(hr) && FAILED(status)) hr = status;
    }
    fileOp->Unadvise(cookie);
    if (job.failure && SUCCEEDED(hr)) hr = static_cast<HRESULT>(job.failure);

    if (FAILED(hr)) {
        if (hr == E_ABORT || job.cancel.load()) {
            return Fail(ErrorCode::Cancelled, L"The operation was cancelled");
        }
        return hresultError(hr, L"The file operation failed");
    }
    if (aborted) {
        return Fail(ErrorCode::Cancelled, L"The operation was cancelled");
    }
    if (skipped > 0) {
        const std::wstring message =
            std::to_wstring(skipped) +
            (op.kind == FileOpKind::Purge
                 ? std::wstring(L" item(s) were no longer in the Recycle Bin.")
                 : std::wstring(L" item(s) could not be restored. They were moved or deleted again, are no "
                                L"longer in the Recycle Bin, or their folder is gone."));
        return Fail(ErrorCode::NotFound, message.c_str());
    }
    job.percent = 100;
    return Ok();
}

struct LessPath {
    bool operator()(const Path& x, const Path& y) const
    {
        return CompareStringOrdinal(x.c_str(), -1, y.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    }
};

// Keep ordinary runs batched. Flush before an ambiguous target so a later
// decision cannot grant overwrite permission to any other source.
Result<void> transfer(const FileOp& op, OpJob& job, HWND owner)
{
    if (op.destination.empty() || op.sources.empty()) return execute(op, job, owner);
    Path folder = op.destination;
    if (folder.back() != L'\\' && folder.back() != L'/') folder += L'\\';
    // Review regular top-level files together. Never grant blanket overwrite
    // permission to a directory, link, repeated target or a later collision.
    struct Match {
        size_t sourceIndex;
        conflicts::Snapshot incoming, existing;
    };
    std::vector<Match> matches;
    auto rows = std::make_shared<ConflictFiles>();
    std::set<Path, LessPath> reviewed;
    for (size_t index = 0; index < op.sources.size(); ++index) {
        if (job.cancel) return Fail(ErrorCode::Cancelled, L"Cancelled.");
        const Path& src = op.sources[index];
        const auto name = src.substr(src.find_last_of(L"\\/") + 1);
        if (name.empty()) continue;
        const auto target = folder + name;
        const auto attrs = GetFileAttributesW(target.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            CompareStringOrdinal(src.c_str(), -1, target.c_str(), -1, TRUE) == CSTR_EQUAL ||
            !reviewed.insert(target).second) continue;
        conflicts::Snapshot incoming, existing;
        if (!conflicts::snapshot(src, incoming) || !conflicts::snapshot(target, existing)) continue;
        if (incoming.volume == existing.volume && incoming.index == existing.index) continue;
        matches.push_back({index, incoming, existing});
        rows->push_back({name, incoming.size, existing.size, incoming.modified, existing.modified});
    }
    const auto action = rows->empty() ? Decision::Cancel : job.askFiles(op.destination, rows);
    if (!rows->empty() && (action == Decision::Cancel || action == Decision::Merge))
        return Fail(ErrorCode::Cancelled, L"Cancelled.");
    size_t nextMatch = 0;
    std::array<std::optional<Decision>, 3> rules{};
    FileOp group;
    group.kind = op.kind;
    group.destination = op.destination;
    std::set<Path, LessPath> planned;
    auto flush = [&](bool replace) -> Result<void> {
        if (group.sources.empty()) return Ok();
        job.known = false;
        job.percent = 0;
        auto status = execute(group, job, owner, replace);
        group.sources.clear();
        group.newNames.clear();
        planned.clear();
        return status;
    };
    for (size_t index = 0; index < op.sources.size(); ++index) {
        if (job.cancel) return Fail(ErrorCode::Cancelled, L"Cancelled.");
        const auto& src = op.sources[index];
        const auto name = src.substr(src.find_last_of(L"\\/") + 1);
        if (name.empty()) return Fail(ErrorCode::InvalidArgument, L"Choose a file or folder.");
        const auto target = folder + name;
        const bool listed = nextMatch < matches.size() && matches[nextMatch].sourceIndex == index;
        Decision approved = Decision::Cancel;
        if (listed) {
            approved = fileDecision(action, rows->at(nextMatch));
            ++nextMatch;
            if (approved == Decision::Skip) { ++job.skipped; continue; }
            if (approved == Decision::Cancel) return Fail(ErrorCode::Cancelled, L"Cancelled.");
        }
        if (planned.contains(target)) {
            if (auto result = flush(false); !result.ok()) return result;
        }
        const DWORD existing = GetFileAttributesW(target.c_str());
        if (listed && existing == INVALID_FILE_ATTRIBUTES)
            return Fail(ErrorCode::IoError, L"Destination changed during review: " + target);
        if (existing == INVALID_FILE_ATTRIBUTES) {
            planned.insert(target);
            group.sources.push_back(src);
            continue; // Shell handles a destination that appeared later or is inaccessible.
        }
        if (auto result = flush(false); !result.ok()) return result;
        const DWORD source = GetFileAttributesW(src.c_str());
        if (source == INVALID_FILE_ATTRIBUTES) return Fail(ErrorCode::IoError, L"Cannot read " + src, GetLastError());
        const bool same = CompareStringOrdinal(src.c_str(), -1, target.c_str(), -1, TRUE) == CSTR_EQUAL;
        if (same && op.kind == FileOpKind::Move) { ++job.skipped; continue; }
        job.item(name);
        const bool directory = (source & FILE_ATTRIBUTE_DIRECTORY) != 0;
        const bool mixed = same || ((source ^ existing) & FILE_ATTRIBUTE_DIRECTORY) ||
                           ((source | existing) & FILE_ATTRIBUTE_REPARSE_POINT);
        const auto type = mixed ? Collision::Mixed : directory ? Collision::Folders : Collision::Files;
        auto& cached = rules[static_cast<size_t>(type)];
        Decision choice = Decision::Both;
        if (listed) {
            const auto& match = matches[nextMatch - 1];
            if (type != Collision::Files || !conflicts::unchanged(src, match.incoming) ||
                !conflicts::unchanged(target, match.existing))
                return Fail(ErrorCode::IoError, L"File changed during review: " + name);
            choice = approved;
        } else if (!same) {
            if (cached) choice = *cached;
            else {
                const auto reply = job.conflict(target, type);
                choice = reply.action;
                if (reply.remaining) cached = choice;
            }
        }
        if (choice == Decision::Cancel || job.cancel) return Fail(ErrorCode::Cancelled, L"Cancelled.");
        if (choice == Decision::Skip) { ++job.skipped; continue; }
        if (choice == Decision::Both) {
            for (size_t i = 2; ; ++i) {
                if (job.cancel) return Fail(ErrorCode::Cancelled, L"Cancelled.");
                const auto candidate = names::numbered(name, directory, i);
                if (names::problem(candidate)) return Fail(ErrorCode::InvalidArgument, L"Shorten the filename first.");
                if (GetFileAttributesW((folder + candidate).c_str()) != INVALID_FILE_ATTRIBUTES) continue;
                const auto err = GetLastError();
                if (err != ERROR_FILE_NOT_FOUND) return Fail(ErrorCode::IoError, L"Cannot check " + candidate, err);
                group.newNames.push_back(candidate);
                break;
            }
        }
        if (choice == Decision::Replace &&
            (GetFileAttributesW(target.c_str()) != existing || GetFileAttributesW(src.c_str()) != source))
            return Fail(ErrorCode::IoError, L"The conflicting item changed. Check the folder and try again.");
        group.sources.push_back(src);
        if (auto result = flush(type == Collision::Files && choice == Decision::Replace); !result.ok()) return result;
    }
    return flush(false);
}

} // namespace

void FileOps::run(const FileOp& op, OpJob& job, HWND owner)
{
    job.percent = 0;
    if (op.kind == FileOpKind::Zip || op.kind == FileOpKind::Extract) {
        job.result = runArchive(op, job);
    } else if (op.kind == FileOpKind::Eject) {
        job.cancellable = false;
        if (job.cancel || op.sources.empty() || op.sources.front().empty()) {
            job.result = Fail(ErrorCode::Cancelled, L"Cancelled.");
            return;
        }
        const DWORD code = ejectDrive(op.sources.front()[0]);
        if (code) {
            const bool busy = code == ERROR_ACCESS_DENIED || code == ERROR_SHARING_VIOLATION || code == ERROR_BUSY;
            job.result = Fail(ErrorCode::IoError, busy ? L"The drive is busy or access was denied. Close open files and try again."
                                                       : L"Windows could not eject the drive.", code);
        }
    } else if (job.conflict && (op.kind == FileOpKind::Copy || op.kind == FileOpKind::Move)) {
        job.result = transfer(op, job, owner);
    } else job.result = execute(op, job, owner);
}

} // namespace fc::platform
