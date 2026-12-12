#pragma once

#include <cstdint>
#include <string>

namespace fc {

struct FileEntry {
    std::wstring name;
    std::wstring path;
    uint64_t size = 0;
    uint64_t modified = 0; // FILETIME ticks (100 ns since 1601, UTC)
    uint32_t attributes = 0;
    bool isDirectory = false;
};

} // namespace fc
