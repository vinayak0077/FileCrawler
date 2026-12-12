#include "ui/thumb_worker.hpp"

#include <utility>

#include "platform/messages.hpp"
#include "platform/thumbnail_job.hpp"

namespace fc::ui {

namespace {

constexpr size_t kMaxQueued = 64;
constexpr size_t kMaxKnown = 20000;

} // namespace

ThumbWorker::~ThumbWorker()
{
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
}

void ThumbWorker::start(HWND notify, int size)
{
    if (thread_.joinable()) {
        return;
    }
    notify_ = notify;
    size_ = size;
    thread_ = std::thread([this] { run(); });
}

void ThumbWorker::request(const Path& path, uint64_t modified)
{
    if (!thread_.joinable()) {
        return;
    }
    std::wstring key = path + L'|' + std::to_wstring(modified);
    {
        std::lock_guard lock(mutex_);
        if (known_.size() > kMaxKnown) {
            known_.clear();
        }
        if (!known_.insert(key).second) {
            return;
        }
        queue_.push_front(Request{path, modified, std::move(key)});
        while (queue_.size() > kMaxQueued) {
            known_.erase(queue_.back().key);
            queue_.pop_back();
        }
    }
    wake_.notify_one();
}

void ThumbWorker::run()
{
    const bool comReady = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    for (;;) {
        Request request;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return stop_ || !queue_.empty(); });
            if (stop_) {
                break;
            }
            request = std::move(queue_.front());
            queue_.pop_front();
        }

        auto image = platform::ThumbnailJob::make(request.path, size_);
        if (!image.ok()) {
            continue; // the key stays in known_, so this file is not retried
        }
        cache_.put(request.path, request.modified, std::move(image.value()));
        {
            std::lock_guard lock(mutex_);
            known_.erase(request.key);
        }
        if (!notifyPending_.exchange(true)) {
            PostMessageW(notify_, WM_FC_THUMB_READY, 0, 0);
        }
    }
    if (comReady) {
        CoUninitialize();
    }
}

} // namespace fc::ui