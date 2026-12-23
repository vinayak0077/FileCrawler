#pragma once

#include <windows.h>

namespace fc::platform {

// Locks, dismounts and ejects the removable volume "<letter>:". Returns 0 on success, else the Win32 error.
// A failed lock (ERROR_ACCESS_DENIED, ERROR_SHARING_VIOLATION, ERROR_BUSY) means the drive is in use.
DWORD ejectDrive(wchar_t letter);

}  // namespace fc::platform
