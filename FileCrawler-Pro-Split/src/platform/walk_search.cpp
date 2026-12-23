#include "platform/walk_search.hpp"

#include <windows.h>

#include <cstdint>
#include <vector>

namespace fc::platform {

namespace {

Path joinPath(const Path& dir, const wchar_t* name) {
    Path result = dir;
    if (result.empty() || result.back() != L'\\') {
        result += L'\\';
    }
    result += name;
    return result;
}

void toLower(std::wstring& text) {
    if (!text.empty()) {
        CharLowerBuffW(text.data(), static_cast<DWORD>(text.size()));
    }
}

uint64_t combine(DWORD high, DWORD low) {
    return (static_cast<uint64_t>(high) << 32) | static_cast<uint64_t>(low);
}

bool isDotEntry(const wchar_t* name) {
    return name[0] == L'.' &&
           (name[1] == L'\0' || (name[1] == L'.' && name[2] == L'\0'));
}

}  // namespace

void WalkSearch::cancel() {
    cancel_.store(true);
}

void WalkSearch::search(Path root, std::wstring query,
                        std::function<void(const FileEntry&)> onHit) {
    if ((query.empty() && !filter_.active()) || root.empty() || !onHit) {
        return;
    }
    toLower(query);

    std::vector<Path> pending;
    pending.push_back(std::move(root));
    std::wstring lowered;

    while (!pending.empty()) {
        if (cancel_.load()) {
            return;
        }
        Path dir = std::move(pending.back());
        pending.pop_back();

        WIN32_FIND_DATAW data{};
        const Path pattern = joinPath(dir, L"*");
        HANDLE handle = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data,
                                         FindExSearchNameMatch, nullptr,
                                         FIND_FIRST_EX_LARGE_FETCH);
        if (handle == INVALID_HANDLE_VALUE && GetLastError() == ERROR_INVALID_PARAMETER)
            handle = FindFirstFileW(pattern.c_str(), &data);
        if (handle == INVALID_HANDLE_VALUE) {
            continue;
        }

        struct FindGuard { HANDLE h; ~FindGuard() { FindClose(h); } } guard{handle};
        do {
            if (cancel_.load()) {
                return;
            }
            if (isDotEntry(data.cFileName) ||
                (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
                continue;
            }

            const bool isDir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            Path fullPath = joinPath(dir, data.cFileName);

            bool nameMatches = true;
            if (!query.empty()) {
                lowered = data.cFileName;
                toLower(lowered);
                nameMatches = lowered.find(query) != std::wstring::npos;
            }
            if (nameMatches && filter_.acceptsName(data.cFileName, isDir)) {
                const uint64_t size = isDir ? 0 : combine(data.nFileSizeHigh, data.nFileSizeLow);
                const uint64_t modified = combine(data.ftLastWriteTime.dwHighDateTime,
                                                  data.ftLastWriteTime.dwLowDateTime);
                // The find data already holds size and date, so no extra I/O.
                if (filter_.acceptsStat(size, modified, isDir)) {
                    FileEntry entry;
                    entry.name = data.cFileName;
                    entry.path = fullPath;
                    entry.size = size;
                    entry.modified = modified;
                    entry.attributes = data.dwFileAttributes;
                    entry.isDirectory = isDir;
                    onHit(entry);
                }
            }
            if (isDir) {
                pending.push_back(std::move(fullPath));
            }
        } while (FindNextFileW(handle, &data));

    }
}

}  // namespace fc::platform
