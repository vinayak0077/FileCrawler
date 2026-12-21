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

// One background thread that fills a ThumbnailCache. The visible range is served in display order.
class ThumbWorker {
public:
    explicit ThumbWorker(ThumbnailCache& cache) : cache_(cache) {}
    ~ThumbWorker();

    ThumbWorker(const ThumbWorker&) = delete;
    ThumbWorker& operator=(const ThumbWorker&) = delete;

    // Configures lazy startup. notify gets WM_FC_THUMB_READY after new thumbnails are cached.
    void start(HWND notify, int size);
    // Discard the previous viewport and invalidate its in-flight result.
    void reset();
    int pixelSize() const { return size_; }
    // False when the viewport queue has filled.
    bool request(const Path& path, uint64_t modified);
    // The UI thread calls this when it handles WM_FC_THUMB_READY, so the next batch posts again.
    void acknowledge() { notifyPending_ = false; }

private:
    struct Request {
        Path path;
        uint64_t modified = 0;
        std::wstring key;
        size_t generation;
    };

    void run();

    ThumbnailCache& cache_;
    HWND notify_ = nullptr;
    int size_ = 0;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Request> queue_;               // front = next visible row
    std::unordered_set<std::wstring> known_;  // queued or failed
    size_t generation_ = 0;
    bool stop_ = false;
    std::atomic<bool> notifyPending_{false};
    std::thread thread_;
};

} // namespace fc::ui