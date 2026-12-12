#pragma once

#include <functional>
#include <string>

#include "core/file_entry.hpp"
#include "core/path.hpp"

namespace fc {

class SearchEngine {
public:
    virtual ~SearchEngine() = default;

    // Blocking. Run on a worker thread. Calls onHit on the calling thread.
    virtual void search(Path root, std::wstring query,
                        std::function<void(const FileEntry&)> onHit) = 0;

    // Safe to call from any thread. Makes a running search return.
    virtual void cancel() = 0;
};

}  // namespace fc
