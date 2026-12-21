#pragma once
#include "core/search.hpp"
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace fc {

// One active search, one replaceable request and one unread batch.
// notify must enqueue a wake-up without dispatching synchronously.
class SearchDispatch {
public:
    struct Batch {
        std::vector<FileEntry> entries;
        bool done = false;
        bool limited = false;
        bool failed = false;
    };
    struct Request {
        size_t id;
        std::unique_ptr<SearchEngine> engine;
        Path root;
        std::wstring query;
        std::function<bool(size_t)> notify;
    };

    ~SearchDispatch() { shutdown(); }

    void submit(Request request)
    {
        std::lock_guard guard(lock_);
        if (stop_) return;
        reset();
        pending_ = std::move(request);
        if (!worker_.joinable()) worker_ = std::thread([this] { run(); });
        wake_.notify_all();
    }

    void cancel()
    {
        std::lock_guard guard(lock_);
        reset();
    }

    void shutdown()
    {
        {
            std::lock_guard guard(lock_);
            stop_ = true;
            reset();
        }
        if (worker_.joinable()) worker_.join();
    }

    std::optional<Batch> take(size_t id)
    {
        std::lock_guard guard(lock_);
        if (id != posted_) return {};
        auto result = std::exchange(output_, std::nullopt);
        wake_.notify_all();
        return result;
    }

private:
    void reset()
    {
        if (active_) active_->cancel();
        active_ = nullptr;
        pending_.reset();
        output_.reset();
        wake_.notify_all();
    }

    void execute(Request& job)
    {
        using Clock = std::chrono::steady_clock;
        auto last = Clock::now();
        Batch batch;
        size_t count = 0, chars = 0;
        auto publish = [&] {
            std::unique_lock guard(lock_);
            wake_.wait(guard, [&] { return active_ != job.engine.get() || !output_; });
            if (active_ != job.engine.get()) return;
            posted_ = job.id;
            output_ = std::move(batch);
            batch = {};
            if (!job.notify(posted_)) reset();
            last = Clock::now();
        };
        try {
            job.engine->search(std::move(job.root), std::move(job.query), [&](const FileEntry& e) {
                if (batch.limited) return;
                chars += e.path.size() + e.name.size();
                if (count == 10000 || chars > 8000000) {
                    batch.limited = true;
                    job.engine->cancel();
                    return;
                }
                ++count;
                batch.entries.push_back(e);
                if (count == 1 || batch.entries.size() == 128 ||
                    Clock::now() - last >= std::chrono::milliseconds(60)) publish();
            });
        } catch (...) {
            batch.failed = true;
        }
        batch.done = true;
        publish();
    }

    void run()
    {
        for (;;) {
            std::unique_lock guard(lock_);
            wake_.wait(guard, [&] { return stop_ || pending_; });
            if (stop_) return;
            auto job = std::move(*pending_);
            pending_.reset();
            active_ = job.engine.get();
            guard.unlock();
            execute(job);
            guard.lock();
            active_ = nullptr;
            guard.unlock();
        }
    }

    std::mutex lock_;
    std::condition_variable wake_;
    std::optional<Request> pending_;
    std::optional<Batch> output_;
    SearchEngine* active_ = nullptr;
    size_t posted_ = 0;
    bool stop_ = false;
    std::thread worker_;
};
}
