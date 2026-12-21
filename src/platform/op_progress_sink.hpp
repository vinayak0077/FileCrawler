#pragma once

#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <atomic>
#include <cstdint>
#include <utility>

#include "core/op_job.hpp"
#include "platform/messages.hpp"

namespace fc::platform {

// Receives IFileOperation callbacks on the worker thread. Reports percent to the
// owner window and aborts the operation when job.cancel is set.
class OpProgressSink final : public IFileOperationProgressSink {
public:
    OpProgressSink(OpJob& job, HWND owner) : job_(job), owner_(owner) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override
    {
        if (object == nullptr) {
            return E_POINTER;
        }
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IFileOperationProgressSink)) {
            *object = static_cast<IFileOperationProgressSink*>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG remaining = --refs_;
        if (remaining == 0) {
            delete this;
        }
        return remaining;
    }

    HRESULT STDMETHODCALLTYPE StartOperations() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT hr) override { if (FAILED(hr) && !job_.failure) job_.failure = hr; return S_OK; }

    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD, IShellItem* item, LPCWSTR) override { return begin(item); }
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD, IShellItem* from, LPCWSTR, HRESULT hr, IShellItem* now) override { return record(hr, from, now); }
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD, IShellItem* item, IShellItem*, LPCWSTR) override { return begin(item); }
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD, IShellItem* from, IShellItem*, LPCWSTR, HRESULT hr, IShellItem* now) override { return record(hr, from, now); }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD, IShellItem* item, IShellItem*, LPCWSTR) override { return begin(item); }
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT hr, IShellItem* now) override { return record(hr, nullptr, now); }
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD, IShellItem* item) override { return begin(item); }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD, IShellItem* from, HRESULT hr, IShellItem* now) override { return record(hr, from, now); }
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return checkCancel(); }
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT hr, IShellItem* now) override { return record(hr, nullptr, now); }

    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT total, UINT soFar) override
    {
        if (total > 0) {
            const uint64_t percent = (static_cast<uint64_t>(soFar) * 100) / total;
            const uint32_t clamped = percent > 100 ? 100u : static_cast<uint32_t>(percent);
            job_.percent = clamped;
            job_.known = true;
            if (owner_) {
                const auto now = GetTickCount64();
                if (now - lastPost_ >= Transfers::interval) {
                    PostMessageW(owner_, WM_FC_PROGRESS, clamped, 0);
                    lastPost_ = now;
                }
            }
        }
        return checkCancel();
    }
    HRESULT STDMETHODCALLTYPE ResetTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PauseTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResumeTimer() override { return S_OK; }

private:
    // Never fails the operation. A permanent delete has no resulting item, so it records nothing.
    HRESULT record(HRESULT hr, IShellItem* from, IShellItem* now)
    {
        if (FAILED(hr) && !job_.failure) job_.failure = hr;
        if (hr == S_OK) ++job_.completed;
        if (FAILED(hr) || from == nullptr || now == nullptr) {
            return S_OK;
        }
        PWSTR path = nullptr;
        PIDLIST_ABSOLUTE pidl = nullptr;
        if (SUCCEEDED(from->GetDisplayName(SIGDN_FILESYSPATH, &path)) &&
            SUCCEEDED(SHGetIDListFromObject(now, &pidl))) {
            try {
                const auto* bytes = reinterpret_cast<const unsigned char*>(pidl);
                UndoItem item;
                item.from = path;
                item.now.assign(bytes, bytes + ILGetSize(pidl));
                job_.undo.push_back(std::move(item));
            } catch (...) { // out of memory: this item just can't be undone
            }
        }
        CoTaskMemFree(pidl);
        CoTaskMemFree(path);
        return S_OK;
    }

    HRESULT begin(IShellItem* item)
    {
        PWSTR text = nullptr;
        if (item && SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &text)) && text) {
            try { job_.item(text); } catch (...) {}
        }
        CoTaskMemFree(text);
        return checkCancel();
    }
    HRESULT checkCancel() const { return job_.cancel.load() ? E_ABORT : S_OK; }

    OpJob& job_;
    HWND owner_{};
    ULONGLONG lastPost_{};

    std::atomic<ULONG> refs_{1};
};

} // namespace fc::platform
