#include "platform/directory_reader.hpp"
#include "platform/recycle_bin_reader.hpp"

#include <windows.h>

#include <utility>

namespace fc::platform {

namespace {

uint64_t combine(DWORD high, DWORD low)
{
    return (static_cast<uint64_t>(high) << 32) | low;
}

fc::Error mapError(DWORD code, const fc::Path& folder)
{
    ErrorCode errorCode = ErrorCode::IoError;
    switch (code) {
    case ERROR_ACCESS_DENIED:
        errorCode = ErrorCode::AccessDenied;
        break;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
        errorCode = ErrorCode::NotFound;
        break;
    default:
        break;
    }
    return Fail(errorCode, L"Cannot read folder: " + folder, code);
}

bool isExistingDirectory(const fc::Path& folder)
{
    const DWORD attributes = GetFileAttributesW(folder.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

} // namespace

// No reserve: Win32 has no cheap way to count entries before enumerating them.
fc::Result<fc::Listing> DirectoryReader::read(const fc::Path& folder)
{
    if (isRecycleBin(folder)) {
        return readRecycleBin();
    }
    if (folder.empty()) {
        return Fail(ErrorCode::InvalidArgument, L"Folder path is empty");
    }

    fc::Path base = folder;
    if (base.back() != L'\\' && base.back() != L'/') {
        base += L'\\';
    }
    const fc::Path pattern = base + L'*';

    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch,
                                   nullptr, FIND_FIRST_EX_LARGE_FETCH);

    fc::Listing listing;
    listing.folder = folder;

    if (find == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        // An empty drive root has no "." or "..", so the search finds nothing even though the folder exists.
        if (error == ERROR_FILE_NOT_FOUND && isExistingDirectory(folder)) {
            return Ok(std::move(listing));
        }
        return mapError(error, folder);
    }

    struct FindGuard { HANDLE handle; ~FindGuard() { FindClose(handle); } } guard{find};
    do {
        const std::wstring_view name = data.cFileName;
        if (name == L"." || name == L"..") {
            continue;
        }

        fc::FileEntry entry;
        entry.name = name;
        entry.path = base + entry.name;
        entry.size = combine(data.nFileSizeHigh, data.nFileSizeLow);
        entry.modified = combine(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime);
        entry.created = combine(data.ftCreationTime.dwHighDateTime, data.ftCreationTime.dwLowDateTime);
        entry.attributes = data.dwFileAttributes;
        entry.isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        listing.entries.push_back(std::move(entry));
    } while (FindNextFileW(find, &data));

    const DWORD lastError = GetLastError();
    if (lastError != ERROR_NO_MORE_FILES) {
        return mapError(lastError, folder);
    }
    return Ok(std::move(listing));
}

} // namespace fc::platform
