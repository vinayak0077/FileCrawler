#pragma once

#include <atomic>
#include <memory>
#include <condition_variable>
#include <functional>
#include <mutex>
#include "core/transfers.hpp"
#include <cstdint>
#include <vector>

#include "core/file_op.hpp"
#include "core/result.hpp"

namespace fc {

// A running FileOp. The worker writes percent and result; the UI sets cancel.
// Read result only after the job has reported WM_FC_JOB_DONE.
struct OpJob {
    std::atomic<bool> cancel{false};
    std::atomic<uint32_t> percent{0};
    std::atomic<bool> known{false};
    std::atomic<bool> cancellable{true};
    std::atomic<bool> paused{false};
    std::mutex lock;
    std::condition_variable wake;
    Path current;
    uint64_t bytes = 0, total = 0;
    size_t skipped = 0, completed = 0, replaced = 0;
    unsigned long failure = 0;
    std::function<Choice(const Path&, Collision)> conflict;

    // Published under the existing conflict handshake. Both sides retain a
    // reference so closing the owner cannot invalidate a live modal review.
    std::shared_ptr<ConflictFiles> review;
    Decision askFiles(const Path& folder, const std::shared_ptr<ConflictFiles>& rows)
    {
        if (!conflict || cancel || rows->empty()) return Decision::Cancel;
        {
            std::lock_guard guard(lock);
            review = rows;
        }
        const auto answer = conflict(folder, Collision::Files);
        std::lock_guard guard(lock);
        review.reset();
        return cancel ? Decision::Cancel : answer.action;
    }

    void item(Path name)
    {
        std::lock_guard guard(lock);
        current = std::move(name);
    }
    void advance(uint64_t done, uint64_t size)
    {
        std::lock_guard guard(lock);
        bytes = done;
        total = size;
        if (size) {
            percent = static_cast<uint32_t>(done * 100 / size);
            known = true;
        }
    }
    void stop()
    {
        { std::lock_guard guard(lock); cancel = true; }
        wake.notify_all();
    }
    void togglePause()
    {
        { std::lock_guard guard(lock); paused = !paused.load(); }
        wake.notify_all();
    }
    bool proceed()
    {
        if (paused) {
            std::unique_lock guard(lock);
            wake.wait(guard, [this] { return !paused || cancel; });
        }
        return !cancel;
    }
    Result<void> result = Ok();
    Path created; // NewFile: full path the worker created; read after JOB_DONE
    std::vector<UndoItem> undo; // worker appends each successful Delete/Rename/Move; read after JOB_DONE
};

} // namespace fc
