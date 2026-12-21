#include "ui/thumb_worker.hpp"

#include <utility>

#include "platform/messages.hpp"
#include "platform/thumbnail_job.hpp"

namespace fc::ui {

namespace {

constexpr size_t kMaxQueued = 256;
constexpr size_t kMaxKnown = 512;

} // namespace

ThumbWorker::~ThumbWorker()
{
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) {
        CancelSynchronousIo(thread_.native_handle());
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
}

void ThumbWorker::reset()
{
    std::lock_guard lock(mutex_);
    ++generation_;
    queue_.clear();
    known_.clear();
}

bool ThumbWorker::request(const Path& path, uint64_t modified)
{
    if (!notify_) return false;
    if (!thread_.joinable()) thread_ = std::thread([this] { run(); });
    std::wstring key = path + L'|' + std::to_wstring(modified);
    {
        std::lock_guard lock(mutex_);
        if (known_.size() > kMaxKnown) {
            known_.clear();
            for (const auto& item : queue_) known_.insert(item.key);
        }
        if (known_.contains(key)) return true;
        if (queue_.size() >= kMaxQueued) return false;
        known_.insert(key);
        queue_.push_back(Request{path, modified, std::move(key), generation_});
    }
    wake_.notify_one();
    return true;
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
        {
            std::lock_guard lock(mutex_);
            if (stop_ || request.generation != generation_ || !image.ok()) continue;
            cache_.put(request.path, request.modified, std::move(image.value()));
            known_.erase(request.key);
        }
        if (!notifyPending_.exchange(true) && !PostMessageW(notify_, WM_FC_THUMB_READY, 0, 0))
            notifyPending_ = false;
    }
    if (comReady) {
        CoUninitialize();
    }
}

} // namespace fc::ui