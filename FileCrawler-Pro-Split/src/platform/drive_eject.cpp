#include "platform/drive_eject.hpp"

#include <winioctl.h>
#include <memory>

namespace fc::platform {

DWORD ejectDrive(wchar_t letter) {
    if (letter >= L'a' && letter <= L'z') letter = static_cast<wchar_t>(letter - L'a' + L'A');
    if (letter < L'A' || letter > L'Z') return ERROR_INVALID_DRIVE;
    const wchar_t root[] = {letter, L':', L'\\', 0};
    const UINT type = GetDriveTypeW(root);
    if (type != DRIVE_REMOVABLE && type != DRIVE_CDROM) return ERROR_NOT_SUPPORTED;
    const wchar_t name[] = {L'\\', L'\\', L'.', L'\\', letter, L':', L'\0'};
    HANDLE volume = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (volume == INVALID_HANDLE_VALUE) return GetLastError();

    std::unique_ptr<void, decltype(&CloseHandle)> lock(volume, CloseHandle);
    DWORD ignored = 0;
    DWORD error = 0;
    // Never force a dismount of a busy volume.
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
    return error;
}

}  // namespace fc::platform
