#include <windows.h>

#include <cstdint>
#include <string>
#include <utility>

#include "platform/this_pc_reader.hpp"

namespace fc::platform {

fc::Result<fc::Listing> readThisPc()
{
    // Thread-scoped: an empty reader or disc fails at once instead of raising an "insert a disk" dialog.
    struct ErrorMode {
        DWORD previous = 0;
        bool changed = SetThreadErrorMode(SEM_FAILCRITICALERRORS, &previous) != FALSE;
        ~ErrorMode() { if (changed) SetThreadErrorMode(previous, nullptr); }
    } mode;

    fc::Listing listing;
    listing.folder = kThisPcPath;
    const DWORD mask = GetLogicalDrives();
    if (!mask) return Fail(ErrorCode::IoError, L"Cannot enumerate drives", GetLastError());
    for (int i = 0; i < 26; ++i) {
        if (!(mask & (1u << i))) {
            continue;
        }
        const wchar_t letter = static_cast<wchar_t>(L'A' + i);
        const fc::Path root{letter, L':', L'\\'};
        const UINT type = GetDriveTypeW(root.c_str());
        if (type == DRIVE_UNKNOWN || type == DRIVE_NO_ROOT_DIR) {
            continue;
        }
        fc::FileEntry entry;
        entry.path = root;
        entry.isDirectory = true;
        entry.driveType = static_cast<uint8_t>(type);
        // VIRTUAL: no thumbnail, no drag, no rename (same as the Recycle Bin rows).
        entry.attributes = FILE_ATTRIBUTE_VIRTUAL | FILE_ATTRIBUTE_DIRECTORY;

        std::wstring label;
        // Floppies spin up and network drives can wait out a long timeout: list them without asking for space.
        const bool query = type != DRIVE_REMOTE && !(type == DRIVE_REMOVABLE && i < 2);
        if (query) {
            ULARGE_INTEGER avail{};
            ULARGE_INTEGER total{};
            ULARGE_INTEGER free{};
            if (!GetDiskFreeSpaceExW(root.c_str(), &avail, &total, &free)) {
                continue; // not ready: empty card reader or disc
            }
            entry.size = total.QuadPart;
            entry.freeBytes = avail.QuadPart;
            wchar_t volume[MAX_PATH + 1]{};
            if (GetVolumeInformationW(root.c_str(), volume, MAX_PATH + 1, nullptr, nullptr, nullptr, nullptr, 0)) {
                label = volume;
            }
        }
        entry.name = label.empty() ? std::wstring(fc::driveTypeName(entry.driveType)) : label;
        entry.name += L" (";
        entry.name += letter;
        entry.name += L":)";
        listing.entries.push_back(std::move(entry));
    }
    return Ok(std::move(listing));
}

} // namespace fc::platform
