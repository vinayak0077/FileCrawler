#pragma once

#include "core/mft_index.hpp"
#include "core/result.hpp"

namespace fc::platform {

class UsnReader {
public:
    // Needs an elevated process. Fails with AccessDenied otherwise, Unsupported if not NTFS.
    static Result<MftIndex> readVolume(wchar_t driveLetter);

    static bool isElevated();
};

}  // namespace fc::platform
