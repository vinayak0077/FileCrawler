#pragma once

#include "core/path.hpp"
#include "core/result.hpp"
#include "core/thumbnail_cache.hpp"

namespace fc::platform {

class ThumbnailJob {
public:
    // Blocking: call from a worker. Fails with Unsupported when the shell has no thumbnail for the file.
    // size is the longest side in pixels; the shell keeps the aspect ratio.
    static Result<ThumbnailImage> make(const Path& path, int size);
};

}  // namespace fc::platform
