#include "platform/file_ops.hpp"

#include <shellapi.h>
#include <shobjidl.h>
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

HRESULT queueItems(IFileOperation* fileOp, const FileOp& op, IShellItem* destination)
{
    if (op.kind == FileOpKind::NewFolder) {
        return fileOp->NewItem(destination, FILE_ATTRIBUTE_DIRECTORY, op.newName.c_str(), nullptr,
                               nullptr);
    }
    for (const Path& source : op.sources) {
        ComPtr<IShellItem> item;
        HRESULT hr = SHCreateItemFromParsingName(source.c_str(), nullptr,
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
            hr = fileOp->RenameItem(item.Get(), op.newName.c_str(), nullptr);
            break;
        default:
            break;
        }
        if (FAILED(hr)) {
            return hr;
        }
        if (op.kind == FileOpKind::Rename) {
            break;
        }
    }
    return S_OK;
}

Result<void> execute(const FileOp& op, OpJob& job, HWND owner)
{
    const bool needsSources = op.kind != FileOpKind::NewFolder;
    const bool needsDestination = op.kind == FileOpKind::Copy || op.kind == FileOpKind::Move ||
                                  op.kind == FileOpKind::NewFolder;
    const bool needsName = op.kind == FileOpKind::Rename || op.kind == FileOpKind::NewFolder;
    if ((needsSources && op.sources.empty()) || (needsDestination && op.destination.empty()) ||
        (needsName && op.newName.empty())) {
        return Fail(ErrorCode::InvalidArgument, L"The file operation is incomplete");
    }

    ComScope com;
    if (!com.ok()) {
        return Fail(ErrorCode::IoError, L"COM initialization failed");
    }

    ComPtr<IFileOperation> fileOp;
    HRESULT hr = CoCreateInstance(__uuidof(FileOperation), nullptr, CLSCTX_ALL,
                                  IID_PPV_ARGS(fileOp.GetAddressOf()));
    if (FAILED(hr)) {
        return hresultError(hr, L"Cannot create the file operation");
    }

    // FOF_SILENT: our own ProgressDialog replaces the shell's. Conflict prompts still appear.
    DWORD flags = FOF_SILENT | FOFX_ADDUNDORECORD;
    if (op.kind == FileOpKind::Delete && op.toRecycleBin) {
        flags |= FOF_ALLOWUNDO;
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

    hr = queueItems(fileOp.Get(), op, destination.Get());
    BOOL aborted = FALSE;
    if (SUCCEEDED(hr)) {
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
