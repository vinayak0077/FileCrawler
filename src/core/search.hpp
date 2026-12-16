#pragma once

#include <functional>
#include <string>
#include <utility>

#include "core/file_entry.hpp"
#include "core/path.hpp"
#include "core/search_filter.hpp"

namespace fc {

class SearchEngine {
public:
    virtual ~SearchEngine() = default;

    // Call before search(). The query given to search() is the filter's name text.
    void setFilter(SearchFilter filter) { filter_ = std::move(filter); }

    // Blocking. Run on a worker thread. Calls onHit on the calling thread.
    // An empty query is allowed when the filter is active.
    virtual void search(Path root, std::wstring query,
                        std::function<void(const FileEntry&)> onHit) = 0;

    // Safe to call from any thread. Makes a running search return.
    virtual void cancel() = 0;

protected:
    SearchFilter filter_;
};

}  // namespace fc
