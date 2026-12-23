#pragma once

#include "core/path.hpp"
#include "core/result.hpp"
#include "core/thumbnail_cache.hpp"

namespace fc::platform {

class ThumbnailJob {
public:
    // Blocking, worker only. WIC for images, Shell for other file types.
    static Result<ThumbnailImage> image(const Path& path, int size);
    static Result<ThumbnailImage> make(const Path& path, int size);
};

}  // namespace fc::platform
