#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "core/path.hpp"

namespace fc {

// Top-down 32-bit BGRA pixels, width * height * 4 bytes.
struct ThumbnailImage {
    int width = 0;
    int height = 0;
    bool hasAlpha = false;   // true when some pixels are transparent; pixels are then premultiplied
    std::vector<uint8_t> pixels;
};

// Thread-safe LRU cache keyed by path. An entry only matches while the file's modified time is unchanged.
class ThumbnailCache {
public:
    explicit ThumbnailCache(size_t maxEntries = 500, size_t maxBytes = 16 * 1024 * 1024)
        : maxEntries_(maxEntries), maxBytes_(maxBytes) {}
    size_t bytes() const { std::lock_guard guard(mutex_); return bytes_; }

    std::shared_ptr<const ThumbnailImage> find(const Path& path, uint64_t modified);
    void put(const Path& path, uint64_t modified, ThumbnailImage image);
    size_t size() const;
    void clear();

private:
    struct Entry {
        Path path;
        uint64_t modified = 0;
        std::shared_ptr<const ThumbnailImage> image;
    };

    mutable std::mutex mutex_;
    size_t maxEntries_, maxBytes_, bytes_ = 0;
    std::list<Entry> order_;   // front = most recently used
    std::unordered_map<Path, std::list<Entry>::iterator> map_;
};

}  // namespace fc
