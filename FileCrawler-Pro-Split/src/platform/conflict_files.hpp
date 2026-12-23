#pragma once
#include "core/transfers.hpp"
#include <windows.h>

namespace fc::platform::conflicts {
inline uint64_t pair64(DWORD high, DWORD low)
{
    return (static_cast<uint64_t>(high) << 32) | low;
}
struct Snapshot {
    uint64_t size{}, modified{}, index{}, created{};
    DWORD volume{}, attributes{};
    bool operator==(const Snapshot&) const = default;
};

// Query the item itself. Never follow a symlink when approving a replacement.
inline bool snapshot(const Path& path, Snapshot& result)
{
    HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION data{};
    const BOOL ok = GetFileInformationByHandle(file, &data);
    CloseHandle(file);
    if (!ok || (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return false;
    result = {pair64(data.nFileSizeHigh, data.nFileSizeLow),
              pair64(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime),
              pair64(data.nFileIndexHigh, data.nFileIndexLow),
              pair64(data.ftCreationTime.dwHighDateTime, data.ftCreationTime.dwLowDateTime),
              data.dwVolumeSerialNumber, data.dwFileAttributes};
    return true;
}
inline bool unchanged(const Path& path, const Snapshot& expected)
{
    Snapshot now;
    return snapshot(path, now) && now == expected;
}
} // namespace fc::platform::conflicts
