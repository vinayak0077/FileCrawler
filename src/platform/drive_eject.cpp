#include "platform/drive_eject.hpp"

#include <winioctl.h>

namespace fc::platform {

DWORD ejectDrive(wchar_t letter) {
    const wchar_t name[] = {L'\\', L'\\', L'.', L'\\', letter, L':', L'\0'};
    HANDLE volume = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (volume == INVALID_HANDLE_VALUE) return GetLastError();

    DWORD ignored = 0;
    DWORD error = 0;
    // shortcut: one lock attempt, no retry; open handles make it fail, which is reported as "busy".
    if (!DeviceIoControl(volume, FSCTL_LOCK_VOLUME, nullptr, 0, nullptr, 0, &ignored, nullptr)) {
        error = GetLastError();
    } else {
        PREVENT_MEDIA_REMOVAL allow{FALSE};
        if (!DeviceIoControl(volume, FSCTL_DISMOUNT_VOLUME, nullptr, 0, nullptr, 0, &ignored, nullptr) ||
            !DeviceIoControl(volume, IOCTL_STORAGE_MEDIA_REMOVAL, &allow, sizeof(allow), nullptr, 0, &ignored,
                             nullptr) ||
            !DeviceIoControl(volume, IOCTL_STORAGE_EJECT_MEDIA, nullptr, 0, nullptr, 0, &ignored, nullptr)) {
            error = GetLastError();
        }
    }
    CloseHandle(volume);  // also releases the lock
    return error;
}

}  // namespace fc::platform
