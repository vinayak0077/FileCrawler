#include "platform/mft_search.hpp"

#include <windows.h>

#include <cwctype>
#include <unordered_set>
#include <utility>

#include "core/mft_cache.hpp"

namespace fc::platform {
namespace {

Path cacheFolder()
{
    wchar_t buffer[MAX_PATH] = {};
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        length = GetTempPathW(MAX_PATH, buffer);
        if (length == 0 || length >= MAX_PATH) {
            return {};
        }
    }
    Path folder(buffer, length);
    while (!folder.empty() && folder.back() == L'\\') {
        folder.pop_back();
    }
    return folder + L"\\FileCrawler";
}

wchar_t upper(wchar_t c)
{
    return static_cast<wchar_t>(std::towupper(c));
}

bool isUnder(const Path& path, const Path& folder)
{
    if (path.size() <= folder.size() || path[folder.size()] != L'\\') {
        return false;
    }
    return CompareStringOrdinal(path.data(), static_cast<int>(folder.size()), folder.data(),
                                static_cast<int>(folder.size()), TRUE) == CSTR_EQUAL;
}

uint64_t combine(DWORD high, DWORD low)
{
    return (static_cast<uint64_t>(high) << 32) | static_cast<uint64_t>(low);
}

}  // namespace

std::shared_ptr<const MftIndex> MftIndexSlot::get(const std::atomic_bool* cancel)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    if (!index_) {
        auto loaded = MftCache::load(MftSearch::cachePath(drive_), cancel);
        if (loaded.ok() && loaded.value().drive() == drive_) {
            index_ = std::make_shared<const MftIndex>(std::move(loaded.value()));
            ready_.store(true);
        }
    }
    return index_;
}

void MftIndexSlot::set(std::shared_ptr<const MftIndex> index)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    index_ = std::move(index);
    ready_.store(index_ != nullptr);
}

Path MftSearch::cachePath(wchar_t drive)
{
    const Path folder = cacheFolder();
    if (folder.empty()) {
        return {};
    }
    return folder + L"\\mft_" + std::wstring(1, upper(drive)) + L".fcmft";
}

bool MftSearch::hasCache(wchar_t drive)
{
    const Path file = cachePath(drive);
    if (file.empty()) {
        return false;
    }
    const DWORD attributes = GetFileAttributesW(file.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

Result<void> MftSearch::saveCache(const MftIndex& index, const std::atomic_bool* stop)
{
    const Path folder = cacheFolder();
    if (folder.empty()) {
        return Fail(ErrorCode::IoError, L"No folder for the index file.");
    }
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return Fail(ErrorCode::IoError, L"Cannot create " + folder, GetLastError());
    }
    return MftCache::save(index, cachePath(index.drive()), stop);
}

void MftSearch::cancel()
{
    cancelled_.store(true);
    fallback_.cancel();
}

void MftSearch::search(Path root, std::wstring query, std::function<void(const FileEntry&)> onHit)
{
    if ((query.empty() && !filter_.active()) || !onHit || cancelled_.load()) {
        return;
    }

    const std::shared_ptr<const MftIndex> index = slot_->get(&cancelled_);
    if (!index || root.size() < 2 || root[1] != L':' || upper(root[0]) != index->drive()) {
        fallback_.setFilter(filter_);
        fallback_.search(std::move(root), std::move(query), std::move(onHit));
        return;
    }

    Path folder = root;
    while (!folder.empty() && folder.back() == L'\\') {
        folder.pop_back();
    }

    // Verify snapshot candidates, then reconcile new names on this explicit search only.
    std::unordered_set<Path> seen;
    size_t chars = 0;
    const auto emit = [&](size_t i) {
        const MftRecord& record = index->at(i);
        const bool isDir = index->isDirectory(i);
        if (!filter_.acceptsName(record.name, isDir)) {
            return;
        }
        Path path = index->fullPath(i);
        if (!isUnder(path, folder)) {
            return;
        }
        // Normalize the root spelling to match the walk even for differently cased drive letters.
        path.replace(0, folder.size(), folder);
        FileEntry entry;
        entry.name = record.name;
        entry.attributes = record.attributes;
        entry.isDirectory = isDir;
        {
            WIN32_FIND_DATAW data{};
            const HANDLE found = FindFirstFileExW(path.c_str(), FindExInfoBasic, &data,
                                                   FindExSearchNameMatch, nullptr, 0);
            if (found == INVALID_HANDLE_VALUE) return;
            FindClose(found);
            if (record.name != data.cFileName) return;
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
                ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != isDir) return;
            entry.attributes = data.dwFileAttributes;
            entry.size = isDir ? 0 : combine(data.nFileSizeHigh, data.nFileSizeLow);
            entry.modified = combine(data.ftLastWriteTime.dwHighDateTime,
                                     data.ftLastWriteTime.dwLowDateTime);
            if (!filter_.acceptsStat(entry.size, entry.modified, isDir)) {
                return;
            }
        }
        if (!seen.insert(path).second) return;
        chars += path.size();
        entry.path = std::move(path);
        onHit(entry);
    };

    index->visit(query, cancelled_, [&](size_t i) {
        emit(i);
        return seen.size() < 10000 && chars < 4000000;
    });
    if (cancelled_) return;
    fallback_.setFilter(filter_);
    fallback_.search(std::move(root), std::move(query), [&](const FileEntry& entry) {
        if (!seen.contains(entry.path)) onHit(entry);
    });
}

}  // namespace fc::platform
