#include "core/thumbnail_cache.hpp"

#include <utility>

namespace fc {

std::shared_ptr<const ThumbnailImage> ThumbnailCache::find(const Path& path, uint64_t modified)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto found = map_.find(path);
    if (found == map_.end()) {
        return nullptr;
    }
    if (found->second->modified != modified) {
        bytes_ -= found->second->image->pixels.capacity();
        order_.erase(found->second);   // the file changed: the old thumbnail is stale
        map_.erase(found);
        return nullptr;
    }
    order_.splice(order_.begin(), order_, found->second);
    return found->second->image;
}

void ThumbnailCache::put(const Path& path, uint64_t modified, ThumbnailImage image)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    if (const auto existing = map_.find(path); existing != map_.end()) {
        bytes_ -= existing->second->image->pixels.capacity();
        order_.erase(existing->second);
        map_.erase(existing);
    }
    if (!maxEntries_ || image.pixels.capacity() > maxBytes_) return;
    order_.push_front(Entry{path, modified, std::make_shared<const ThumbnailImage>(std::move(image))});
    bytes_ += order_.front().image->pixels.capacity();
    map_[path] = order_.begin();

    while (order_.size() > maxEntries_ || bytes_ > maxBytes_) {
        bytes_ -= order_.back().image->pixels.capacity();
        map_.erase(order_.back().path);
        order_.pop_back();
    }
}

size_t ThumbnailCache::size() const
{
    const std::lock_guard<std::mutex> lock(mutex_);
    return order_.size();
}

void ThumbnailCache::clear()
{
    const std::lock_guard<std::mutex> lock(mutex_);
    bytes_ = 0;
    map_.clear();
    order_.clear();
}

}  // namespace fc
