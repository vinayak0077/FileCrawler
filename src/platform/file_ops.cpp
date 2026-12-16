#include "platform/file_ops.hpp"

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

HRESULT queueItems(IFileOperation* fileOp, const FileOp& op, IShellItem* destination)
{
    if (op.kind == FileOpKind::NewFolder) {
        return fileOp->NewItem(destination, FILE_ATTRIBUTE_DIRECTORY, op.newName.c_str(), nullptr,
                               nullptr);
    }
    for (size_t i = 0; i < op.sources.size(); ++i) {
        ComPtr<IShellItem> item;
        HRESULT hr = SHCreateItemFromParsingName(op.sources[i].c_str(), nullptr,
                                                 IID_PPV_ARGS(item.GetAddressOf()));
        if (FAILED(hr)) {
            return hr;
        }
        switch (op.kind) {
        case FileOpKind::Copy:
            hr = fileOp->CopyItem(item.Get(), destination, nullptr, nullptr);
            break;
        case FileOpKind::Move:
            hr = fileOp->MoveItem(item.Get(), destination, nullptr, nullptr);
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
HRESULT queueUndo(IFileOperation* fileOp, const FileOp& op, size_t& skipped)
{
    size_t queued = 0;
    for (const UndoItem& entry : op.undo) {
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
HRESULT binItems(const std::vector<Path>& wanted, std::vector<ComPtr<IShellItem>>& out)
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
    while (items->Next(1, item.ReleaseAndGetAddressOf(), nullptr) == S_OK) {
        if (wanted.empty() || isWantedBinItem(item.Get(), wanted)) {
            out.push_back(item);
        }
    }
    return S_OK;
}

// The shell's own "undelete" verb on the bin items (empty sources = all). Conflict prompts are the shell's.
Result<void> restoreFromBin(const FileOp& op, OpJob& job, HWND owner)
{
    std::vector<ComPtr<IShellItem>> items;
    HRESULT hr = binItems(op.sources, items);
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
        hr = menu->InvokeCommand(reinterpret_cast<CMINVOKECOMMANDINFO*>(&info));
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

Result<void> emptyBin(OpJob& job, HWND owner)
{
    const HRESULT hr = SHEmptyRecycleBinW(owner, nullptr,
                                          SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND);
    if (FAILED(hr)) {
        return hresultError(hr, L"Cannot empty the Recycle Bin");
    }
    job.percent = 100;
    return Ok();
}

// Queues the chosen bin items for permanent deletion. S_FALSE when none could be found.
HRESULT queuePurge(IFileOperation* fileOp, const FileOp& op, size_t& skipped)
{
    std::vector<ComPtr<IShellItem>> items;
    HRESULT hr = binItems(op.sources, items);
    if (FAILED(hr)) {
        return hr;
    }
    skipped = op.sources.size() > items.size() ? op.sources.size() - items.size() : 0;
    for (const ComPtr<IShellItem>& item : items) {
        hr = fileOp->DeleteItem(item.Get(), nullptr);
        if (FAILED(hr)) {
            return hr;
        }
    }
    return items.empty() ? S_FALSE : S_OK;
}

Result<void> execute(const FileOp& op, OpJob& job, HWND owner)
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

    // FOF_SILENT: our own ProgressDialog replaces the shell's. Conflict prompts still appear.
    DWORD flags = FOF_SILENT | FOFX_ADDUNDORECORD;
    if ((op.kind == FileOpKind::Delete && op.toRecycleBin) ||
        (op.kind == FileOpKind::Undo && op.undoOf == FileOpKind::NewFile)) {
        flags |= FOF_ALLOWUNDO;
    }
    if (op.kind == FileOpKind::Purge || (op.kind == FileOpKind::Delete && !op.toRecycleBin)) {
        flags |= FOF_NOCONFIRMATION; // the app already asked
    }
    fileOp->SetOperationFlags(flags);
    fileOp->SetOwnerWindow(owner);

    ComPtr<IShellItem> destination;
    if (needsDestination) {
        hr = SHCreateItemFromParsingName(op.destination.c_str(), nullptr,
                                         IID_PPV_ARGS(destination.GetAddressOf()));
        if (FAILED(hr)) {
            return hresultError(hr, L"Cannot open the destination folder");
        }
    }

    ComPtr<IFileOperationProgressSink> sink;
    sink.Attach(new OpProgressSink(job, owner));
    DWORD cookie = 0;
    const bool advised = SUCCEEDED(fileOp->Advise(sink.Get(), &cookie));

    size_t skipped = 0;
    if (op.kind == FileOpKind::NewFile) {
        job.created = uniquePath(op.destination, op.newName);
        const std::wstring name = job.created.substr(job.created.find_last_of(L'\\') + 1);
        hr = fileOp->NewItem(destination.Get(), FILE_ATTRIBUTE_NORMAL, name.c_str(), nullptr, nullptr);
    } else {
        hr = op.kind == FileOpKind::Undo    ? queueUndo(fileOp.Get(), op, skipped)
             : op.kind == FileOpKind::Purge ? queuePurge(fileOp.Get(), op, skipped)
                                            : queueItems(fileOp.Get(), op, destination.Get());
    }
    BOOL aborted = FALSE;
    if (hr == S_OK) { // S_FALSE: nothing could be queued
        hr = fileOp->PerformOperations();
        fileOp->GetAnyOperationsAborted(&aborted);
    }
    if (advised) {
        fileOp->Unadvise(cookie);
    }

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

} // namespace

void FileOps::run(const FileOp& op, OpJob& job, HWND owner)
{
    job.percent = 0;
    job.result = execute(op, job, owner);
}

} // namespace fc::platform
