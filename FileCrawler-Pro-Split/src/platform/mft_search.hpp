#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <utility>

#include "core/mft_index.hpp"
#include "core/result.hpp"
#include "core/search.hpp"
#include "platform/walk_search.hpp"

namespace fc::platform {

// Holds the index of one drive. get() loads the cache file on first use (call it from a worker).
class MftIndexSlot {
public:
    explicit MftIndexSlot(wchar_t drive) : drive_(drive) {}

    std::shared_ptr<const MftIndex> get(const std::atomic_bool* cancel = nullptr);
    void set(std::shared_ptr<const MftIndex> index);
    bool ready() const { return ready_.load(); }   // never blocks

private:
    wchar_t drive_;
    std::mutex mutex_;
    std::shared_ptr<const MftIndex> index_;
    std::atomic<bool> ready_{false};
};

// Single use, like WalkSearch. Falls back to a walk when the index is missing or on another drive.
class MftSearch final : public SearchEngine {
public:
    explicit MftSearch(std::shared_ptr<MftIndexSlot> slot) : slot_(std::move(slot)) {}

    void search(Path root, std::wstring query,
                std::function<void(const FileEntry&)> onHit) override;
    void cancel() override;

    static Path cachePath(wchar_t drive);      // %LOCALAPPDATA%\FileCrawler\mft_X.fcmft
    static bool hasCache(wchar_t drive);
    static Result<void> saveCache(const MftIndex& index, const std::atomic_bool* stop = nullptr);

private:
    std::shared_ptr<MftIndexSlot> slot_;
    WalkSearch fallback_;
    std::atomic<bool> cancelled_{false};
};

}  // namespace fc::platform
