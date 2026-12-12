#pragma once

#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>

#include "core/path.hpp"
#include "core/thumbnail_cache.hpp"

namespace fc::ui {

// One background thread that fills a ThumbnailCache. The newest request is served first.
class ThumbWorker {
public:
    explicit ThumbWorker(ThumbnailCache& cache) : cache_(cache) {}
    ~ThumbWorker();

    ThumbWorker(const ThumbWorker&) = delete;
    ThumbWorker& operator=(const ThumbWorker&) = delete;

    // Starts the thread. notify gets WM_FC_THUMB_READY after new thumbnails are cached.
    void start(HWND notify, int size);
    // Ignored if the same path and time are already queued or have failed before.
    void request(const Path& path, uint64_t modified);
    // The UI thread calls this when it handles WM_FC_THUMB_READY, so the next batch posts again.
    void acknowledge() { notifyPending_ = false; }

private:
    struct Request {
        Path path;
        uint64_t modified = 0;
        std::wstring key;
    };

    void run();

    ThumbnailCache& cache_;
    HWND notify_ = nullptr;
    int size_ = 0;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Request> queue_;               // front = newest
    std::unordered_set<std::wstring> known_;  // queued or failed
    bool stop_ = false;
    std::atomic<bool> notifyPending_{false};
    std::thread thread_;
};

} // namespace fc::ui