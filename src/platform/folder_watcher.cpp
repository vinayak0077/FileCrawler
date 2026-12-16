#include "platform/folder_watcher.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "core/log.hpp"

namespace fc::platform {

namespace {

constexpr DWORD kDebounceMs = 300;     // quiet time after the last event
constexpr DWORD kMaxDelayMs = 2000;    // a constant stream still refreshes this often
constexpr DWORD kMinIntervalMs = 1000; // minimum time between two posts
constexpr DWORD kWatchedBytes = 16 * 1024;
constexpr DWORD kAboveBytes = 4 * 1024;
constexpr DWORD kWatchedFilter = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
                                 FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE;
constexpr DWORD kAboveFilter = FILE_NOTIFY_CHANGE_DIR_NAME; // only to see our folder renamed

struct Slot {
    HANDLE dir = INVALID_HANDLE_VALUE;
    HANDLE event = nullptr;
    OVERLAPPED overlapped{};
    bool pending = false;
};

HANDLE openFolder(const Path& folder)
{
    return CreateFileW(folder.c_str(), FILE_LIST_DIRECTORY,
                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                       FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
}

bool arm(Slot& slot, void* buffer, DWORD size, DWORD filter)
{
    ResetEvent(slot.event);
    slot.overlapped = OVERLAPPED{};
    slot.overlapped.hEvent = slot.event;
    slot.pending = ReadDirectoryChangesW(slot.dir, buffer, size, FALSE, filter, nullptr,
                                         &slot.overlapped, nullptr) != FALSE;
    return slot.pending;
}

void release(Slot& slot)
{
    if (slot.pending) {
        CancelIoEx(slot.dir, &slot.overlapped);
        DWORD bytes = 0;
        GetOverlappedResult(slot.dir, &slot.overlapped, &bytes, TRUE);
        slot.pending = false;
    }
    if (slot.dir != INVALID_HANDLE_VALUE) {
        CloseHandle(slot.dir);
        slot.dir = INVALID_HANDLE_VALUE;
    }
}

} // namespace

FolderWatcher::~FolderWatcher()
{
    stop();
}

void FolderWatcher::watch(Path folder, HWND target, UINT message, size_t id)
{
    if (!thread_.joinable()) {
        wakeEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (wakeEvent_ == nullptr) {
            return;
        }
        {
            const std::lock_guard lock(mutex_);
            quit_ = false;
        }
        thread_ = std::thread([this] { run(); });
    }
    {
        const std::lock_guard lock(mutex_);
        folder_ = std::move(folder);
        target_ = target;
        message_ = message;
        id_ = id;
        retarget_ = true;
    }
    SetEvent(wakeEvent_);
    CancelSynchronousIo(thread_.native_handle()); // frees the thread if it is stuck opening a slow share
}

void FolderWatcher::unwatch()
{
    if (thread_.joinable()) {
        watch({}, nullptr, 0, 0);
    }
}

void FolderWatcher::ignore(std::wstring name)
{
    const std::lock_guard lock(mutex_);
    ignored_.push_back(std::move(name));
}

void FolderWatcher::stop()
{
    if (!thread_.joinable()) {
        return;
    }
    {
        const std::lock_guard lock(mutex_);
        quit_ = true;
    }
    SetEvent(wakeEvent_);
    CancelSynchronousIo(thread_.native_handle());
    thread_.join();
    CloseHandle(wakeEvent_);
    wakeEvent_ = nullptr;
}

void FolderWatcher::run()
{
    Slot watched;
    Slot above; // the parent folder, watched only to notice our folder being renamed
    watched.event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    above.event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (watched.event == nullptr || above.event == nullptr) {
        if (watched.event != nullptr) {
            CloseHandle(watched.event);
        }
        if (above.event != nullptr) {
            CloseHandle(above.event);
        }
        return;
    }
    alignas(DWORD) BYTE watchedBuffer[kWatchedBytes];
    alignas(DWORD) BYTE aboveBuffer[kAboveBytes];

    HWND target = nullptr;
    UINT message = 0;
    size_t id = 0;
    std::wstring leaf; // name of the watched folder inside its parent
    bool dirty = false;
    ULONGLONG firstAt = 0;
    ULONGLONG lastAt = 0;
    ULONGLONG postedAt = 0;

    const auto post = [&](LPARAM gone) {
        PostMessageW(target, message, static_cast<WPARAM>(id), gone);
    };
    const auto markDirty = [&] {
        const ULONGLONG now = GetTickCount64();
        if (!dirty) {
            dirty = true;
            firstAt = now;
        }
        lastAt = now;
    };
    // The records are read in place; the only allocation is the TEMP log line.
    const auto anyVisible = [this](const BYTE* at) {
        const std::lock_guard lock(mutex_);
        bool visible = false;
        for (;;) {
            const auto* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(at);
            const int length = static_cast<int>(info->FileNameLength / sizeof(WCHAR));
            bool ignored = false;
            for (const std::wstring& name : ignored_) {
                if (CompareStringOrdinal(info->FileName, length, name.c_str(),
                                         static_cast<int>(name.size()), TRUE) == CSTR_EQUAL) {
                    ignored = true;
                    break;
                }
            }
            Log::info(L"watch: " + std::wstring(info->FileName, static_cast<size_t>(length)) +
                      L" action=" + std::to_wstring(info->Action) + (ignored ? L" (ignored)" : L"")); // TEMP
            visible = visible || !ignored;
            if (info->NextEntryOffset == 0) {
                return visible;
            }
            at += info->NextEntryOffset;
        }
    };
    const auto leafGone = [&leaf](const BYTE* at) {
        for (;;) {
            const auto* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(at);
            const int length = static_cast<int>(info->FileNameLength / sizeof(WCHAR));
            if ((info->Action == FILE_ACTION_REMOVED || info->Action == FILE_ACTION_RENAMED_OLD_NAME) &&
                CompareStringOrdinal(info->FileName, length, leaf.c_str(),
                                     static_cast<int>(leaf.size()), TRUE) == CSTR_EQUAL) {
                return true;
            }
            if (info->NextEntryOffset == 0) {
                return false;
            }
            at += info->NextEntryOffset;
        }
    };

    for (;;) {
        bool retarget = false;
        Path folder;
        {
            const std::lock_guard lock(mutex_);
            if (quit_) {
                break;
            }
            if (retarget_) {
                retarget_ = false;
                retarget = true;
                folder = std::move(folder_);
                target = target_;
                message = message_;
                id = id_;
            }
        }
        if (retarget) {
            release(watched);
            release(above);
            dirty = false;
            postedAt = 0;
            leaf.clear();
            if (!folder.empty()) {
                watched.dir = openFolder(folder);
                if (watched.dir != INVALID_HANDLE_VALUE &&
                    !arm(watched, watchedBuffer, kWatchedBytes, kWatchedFilter)) {
                    release(watched);
                }
                // The folder cannot report its own rename, so its parent is watched for that.
                const size_t end = folder.find_last_not_of(L"\\/");
                const size_t sep = end == Path::npos ? Path::npos : folder.find_last_of(L"\\/", end);
                if (watched.dir != INVALID_HANDLE_VALUE && sep != Path::npos) {
                    leaf = folder.substr(sep + 1, end - sep);
                    above.dir = openFolder(folder.substr(0, sep + 1));
                    if (above.dir != INVALID_HANDLE_VALUE &&
                        !arm(above, aboveBuffer, kAboveBytes, kAboveFilter)) {
                        release(above);
                    }
                }
            }
        }

        HANDLE handles[3] = {wakeEvent_, nullptr, nullptr};
        Slot* owners[3] = {nullptr, nullptr, nullptr};
        DWORD count = 1;
        if (watched.pending) {
            owners[count] = &watched;
            handles[count++] = watched.event;
        }
        if (above.pending) {
            owners[count] = &above;
            handles[count++] = above.event;
        }

        DWORD timeout = INFINITE; // idle: blocked, no timer
        ULONGLONG due = 0;
        if (dirty) {
            due = std::max(std::min<ULONGLONG>(lastAt + kDebounceMs, firstAt + kMaxDelayMs),
                           postedAt + kMinIntervalMs);
            const ULONGLONG now = GetTickCount64();
            timeout = due > now ? static_cast<DWORD>(due - now) : 0;
        }
        const DWORD waited = WaitForMultipleObjects(count, handles, FALSE, timeout);
        if (waited == WAIT_FAILED) {
            break;
        }
        if (waited == WAIT_TIMEOUT) {
            if (dirty && GetTickCount64() >= due) {
                post(0);
                dirty = false;
                postedAt = GetTickCount64();
            }
            continue;
        }
        const DWORD index = waited - WAIT_OBJECT_0;
        if (index == 0 || index >= count) {
            continue; // woken for a new target or for quit
        }

        Slot& slot = *owners[index];
        DWORD bytes = 0;
        const bool ok = GetOverlappedResult(slot.dir, &slot.overlapped, &bytes, FALSE) != FALSE;
        const DWORD error = ok ? ERROR_SUCCESS : GetLastError();
        slot.pending = false;
        const bool overflow = ok ? bytes == 0 : error == ERROR_NOTIFY_ENUM_DIR;

        if (&slot == &watched) {
            if (!ok && !overflow) { // deleted, unplugged
                release(watched);
                release(above);
                dirty = false;
                post(1);
                continue;
            }
            if (overflow || anyVisible(watchedBuffer)) {
                markDirty(); // an overflow just means one full refresh
            }
            if (!arm(watched, watchedBuffer, kWatchedBytes, kWatchedFilter)) {
                release(watched);
                release(above);
                dirty = false;
                post(1);
            }
        } else {
            if (!ok && !overflow) {
                release(above); // only the rename check is lost
                continue;
            }
            if (overflow) {
                markDirty(); // the refresh shows whether the folder is still there
            } else if (leafGone(aboveBuffer)) {
                release(watched);
                release(above);
                dirty = false;
                post(1);
                continue;
            }
            if (!arm(above, aboveBuffer, kAboveBytes, kAboveFilter)) {
                release(above);
            }
        }
    }

    release(watched);
    release(above);
    CloseHandle(watched.event);
    CloseHandle(above.event);
}

}  // namespace fc::platform