#pragma once

#include <cstdint>
#include <string>

namespace fc {

struct FileEntry {
    std::wstring name;
    std::wstring path;
    uint64_t size = 0;
    uint64_t modified = 0; // FILETIME ticks (100 ns since 1601, UTC)
    uint64_t created = 0;  // same unit; 0 when the source has none
    uint64_t freeBytes = 0; // This PC rows only: free space; size holds the total
    uint32_t attributes = 0;
    uint8_t driveType = 0;  // This PC rows only: a GetDriveType() value; 0 = not a drive row
    bool isDirectory = false;
};

// GetDriveType() values: 2 removable, 4 remote, 5 CD-ROM, 6 RAM disk; anything else is a local disk.
inline const wchar_t* driveTypeName(uint8_t type)
{
    switch (type) {
    case 2: return L"Removable drive";
    case 4: return L"Network drive";
    case 5: return L"CD drive";
    case 6: return L"RAM disk";
    default: return L"Local disk";
    }
}

} // namespace fc
