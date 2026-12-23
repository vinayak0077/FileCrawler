#include "platform/usn_reader.hpp"

#include <windows.h>
#include <winioctl.h>

#include <cstring>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <utility>
#include <vector>

namespace fc::platform {
namespace {

constexpr size_t kBufferBytes = 64 * 1024;

struct VolumeHandle {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ~VolumeHandle()
    {
        if (handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
};

}  // namespace

bool UsnReader::isElevated()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const bool ok = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size) != 0;
    CloseHandle(token);
    return ok && elevation.TokenIsElevated != 0;
}

Result<MftIndex> UsnReader::readVolume(wchar_t driveLetter, const std::atomic_bool* stop)
{
    const wchar_t drive = static_cast<wchar_t>(std::towupper(driveLetter));
    if (drive < L'A' || drive > L'Z') {
        return Fail(ErrorCode::InvalidArgument, L"Not a drive letter.");
    }

    const wchar_t rootPath[] = {drive, L':', L'\\', L'\0'};
    wchar_t fileSystem[MAX_PATH + 1] = {};
    if (!GetVolumeInformationW(rootPath, nullptr, 0, nullptr, nullptr, nullptr, fileSystem,
                               static_cast<DWORD>(std::size(fileSystem)))) {
        return Fail(ErrorCode::IoError, L"Cannot read the volume information.", GetLastError());
    }
    if (std::wcscmp(fileSystem, L"NTFS") != 0) {
        return Fail(ErrorCode::Unsupported, L"The volume is not NTFS.");
    }

    const wchar_t devicePath[] = {L'\\', L'\\', L'.', L'\\', drive, L':', L'\0'};
    VolumeHandle volume;
    volume.handle = CreateFileW(devicePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (volume.handle == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return Fail(error == ERROR_ACCESS_DENIED ? ErrorCode::AccessDenied : ErrorCode::IoError,
                    L"Cannot open the volume. Run FileCrawler as administrator.", error);
    }

    USN_JOURNAL_DATA_V0 journal{};
    DWORD bytes = 0;
    if (!DeviceIoControl(volume.handle, FSCTL_QUERY_USN_JOURNAL, nullptr, 0, &journal, sizeof(journal),
                         &bytes, nullptr)) {
        return Fail(ErrorCode::IoError, L"Cannot query the USN journal.", GetLastError());
    }

    MFT_ENUM_DATA_V0 request{};
    request.StartFileReferenceNumber = 0;
    request.LowUsn = 0;
    request.HighUsn = journal.NextUsn;

    MftIndex index;
    index.setDrive(drive);
    std::vector<BYTE> buffer(kBufferBytes);

    for (;;) {
        if (stop && stop->load()) return Fail(ErrorCode::Cancelled, L"Index build cancelled");
        bytes = 0;
        if (!DeviceIoControl(volume.handle, FSCTL_ENUM_USN_DATA, &request, sizeof(request), buffer.data(),
                             static_cast<DWORD>(buffer.size()), &bytes, nullptr)) {
            const DWORD error = GetLastError();
            if (error == ERROR_HANDLE_EOF) {
                break;
            }
            return Fail(ErrorCode::IoError, L"Reading the MFT failed.", error);
        }
        if (bytes <= sizeof(USN)) {
            break;
        }
        std::memcpy(&request.StartFileReferenceNumber, buffer.data(), sizeof(DWORDLONG));

        DWORD offset = static_cast<DWORD>(sizeof(USN));
        while (offset < bytes) {
            if (bytes - offset < offsetof(USN_RECORD_V2, FileName))
                return Fail(ErrorCode::IoError, L"Truncated volume record");
            const auto* usn = reinterpret_cast<const USN_RECORD_V2*>(buffer.data() + offset);
            if (usn->MajorVersion != 2 || usn->RecordLength > bytes - offset ||
                usn->RecordLength % 8 || usn->FileNameOffset < offsetof(USN_RECORD_V2, FileName) ||
                usn->FileNameOffset % 2 || usn->FileNameLength % 2 ||
                DWORD(usn->FileNameOffset) + usn->FileNameLength > usn->RecordLength)
                return Fail(ErrorCode::IoError, L"Invalid volume record");
            {
                const auto* name = reinterpret_cast<const wchar_t*>(buffer.data() + offset + usn->FileNameOffset);
                MftRecord record;
                record.ref = usn->FileReferenceNumber;
                record.parentRef = usn->ParentFileReferenceNumber;
                record.name.assign(name, usn->FileNameLength / sizeof(wchar_t));
                record.attributes = usn->FileAttributes;
                index.add(std::move(record));
            }
            offset += usn->RecordLength;
        }
    }
    return Ok(std::move(index));
}

}  // namespace fc::platform
