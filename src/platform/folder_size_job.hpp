#pragma once

#include <windows.h>

#include <atomic>
#include <thread>

#include "core/path.hpp"

namespace fc::platform {

// Sums file sizes under a folder on a worker thread. On completion it posts `message` to
// `target` with lParam = a heap-allocated uint64_t total; the receiver deletes it.
// Nothing is posted if the job is stopped first.
class FolderSizeJob {
public:
    FolderSizeJob() = default;
    ~FolderSizeJob();
    FolderSizeJob(const FolderSizeJob&) = delete;
    FolderSizeJob& operator=(const FolderSizeJob&) = delete;

    void start(Path folder, HWND target, UINT message);
    void stop();

private:
    void run(Path folder, HWND target, UINT message);

    std::thread thread_;
    std::atomic<bool> cancel_{false};
};

}  // namespace fc::platform
