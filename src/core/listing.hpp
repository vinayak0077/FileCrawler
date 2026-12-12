#pragma once

#include <vector>

#include "core/file_entry.hpp"
#include "core/path.hpp"

namespace fc {

struct Listing {
    Path folder;
    std::vector<FileEntry> entries;
};

} // namespace fc
