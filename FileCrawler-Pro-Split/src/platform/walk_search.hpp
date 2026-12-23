#pragma once

#include <atomic>

#include "core/search.hpp"

namespace fc::platform {

// Single use: create a new WalkSearch for each search.
class WalkSearch : public SearchEngine {
public:
    void search(Path root, std::wstring query,
                std::function<void(const FileEntry&)> onHit) override;
    void cancel() override;

private:
    std::atomic<bool> cancel_{false};
};

}  // namespace fc::platform
