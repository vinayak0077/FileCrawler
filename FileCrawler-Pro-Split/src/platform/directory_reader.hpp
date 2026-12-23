#pragma once

#include "core/listing.hpp"
#include "core/path.hpp"
#include "core/result.hpp"

namespace fc::platform {

class DirectoryReader {
public:
    static fc::Result<fc::Listing> read(const fc::Path& folder);
};

} // namespace fc::platform
