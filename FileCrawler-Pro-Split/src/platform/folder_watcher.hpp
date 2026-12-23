#pragma once

#include <windows.h>

#include <cstddef>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/path.hpp"

namespace fc::platform {

// ONE worker thread for the whole app, created on the first watch() and re-targeted afterwards.
// It watches one folder (not its subfolders). On a burst of changes it posts `message` to `target`
// once, with wParam = id, lParam = 0. At most one post per second. If the folder is deleted or
// renamed it posts once with lParam = 1 and watches nothing until the next watch().
// A folder that cannot be opened (virtual location) is ignored silently.
class FolderWatcher {
public:
    FolderWatcher() = default;
    ~FolderWatcher();
    FolderWatcher(const FolderWatcher&) = delete;
    FolderWatcher& operator=(const FolderWatcher&) = delete;

    void watch(Path folder, HWND target, UINT message, size_t id);
    void unwatch();
    void ignore(std::wstring name); // events for this file name alone never cause a refresh
    void stop();                    // ends and joins the thread

private:
    void run();

    std::thread thread_;
    HANDLE wakeEvent_ = nullptr;
    std::mutex mutex_;
    Path folder_;
    HWND target_ = nullptr;
    UINT message_ = 0;
    size_t id_ = 0;
    bool retarget_ = false;
    bool quit_ = false;
    std::vector<std::wstring> ignored_;
};

}  // namespace fc::platform
