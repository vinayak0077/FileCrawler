#include "platform/mft_search.hpp"

#include <windows.h>

#include <cwctype>
#include <limits>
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
    for (size_t i = 0; i < folder.size(); ++i) {
        if (upper(path[i]) != upper(folder[i])) {
            return false;
        }
    }
    return true;
}

}  // namespace

std::shared_ptr<const MftIndex> MftIndexSlot::get()
{
    const std::lock_guard<std::mutex> lock(mutex_);
    if (!index_) {
        auto loaded = MftCache::load(MftSearch::cachePath(drive_));
        if (loaded.ok()) {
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

Result<void> MftSearch::saveCache(const MftIndex& index)
{
    const Path folder = cacheFolder();
    if (folder.empty()) {
        return Fail(ErrorCode::IoError, L"No folder for the index file.");
    }
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return Fail(ErrorCode::IoError, L"Cannot create " + folder, GetLastError());
    }
    return MftCache::save(index, cachePath(index.drive()));
}

void MftSearch::cancel()
{
    cancelled_.store(true);
    fallback_.cancel();
}

void MftSearch::search(Path root, std::wstring query, std::function<void(const FileEntry&)> onHit)
{
    if (query.empty() || !onHit || cancelled_.load()) {
        return;
    }

    const std::shared_ptr<const MftIndex> index = slot_->get();
    if (!index || root.size() < 2 || root[1] != L':' || upper(root[0]) != index->drive()) {
        fallback_.search(std::move(root), std::move(query), std::move(onHit));
        return;
    }

    Path folder = root;
    while (!folder.empty() && folder.back() == L'\\') {
        folder.pop_back();
    }

    for (const size_t i : index->search(query, std::numeric_limits<size_t>::max())) {
        if (cancelled_.load()) {
            return;
        }
        Path path = index->fullPath(i);
        if (!isUnder(path, folder)) {
            continue;
        }
        const MftRecord& record = index->at(i);
        FileEntry entry;
        entry.name = record.name;
        entry.path = std::move(path);
        entry.size = 0;
        entry.modified = 0;
        entry.attributes = record.attributes;
        entry.isDirectory = index->isDirectory(i);
        onHit(entry);
    }
}

}  // namespace fc::platform
