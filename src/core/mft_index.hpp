#pragma once

#include <atomic>
#include <functional>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/path.hpp"

namespace fc {

struct MftRecord {
    uint64_t ref = 0;
    uint64_t parentRef = 0;
    std::wstring name;
    uint32_t attributes = 0;

    bool operator==(const MftRecord&) const = default;
};

inline constexpr uint32_t kDirectoryAttribute = 0x10;   // same value as FILE_ATTRIBUTE_DIRECTORY

class MftIndex {
public:
    void setDrive(wchar_t drive) { drive_ = drive; }
    wchar_t drive() const { return drive_; }

    void reserve(size_t count);
    void add(MftRecord record);

    size_t size() const { return records_.size(); }
    const MftRecord& at(size_t index) const { return records_[index]; }
    bool isDirectory(size_t index) const { return (records_[index].attributes & kDirectoryAttribute) != 0; }

    // "C:\dir\file". Walks parents up to the root (record 5), at most 260 levels.
    Path fullPath(size_t recordIndex) const;

    // Empty query visits all records. Return false from the visitor to stop.
    void visit(std::wstring_view query, const std::atomic_bool& cancelled,
               const std::function<bool(size_t)>& visitor) const;

    // Case-insensitive substring match on names. Stops after maxHits.
    std::vector<size_t> search(std::wstring_view query, size_t maxHits) const;

    bool operator==(const MftIndex&) const = default;

private:
    wchar_t drive_ = 0;
    std::vector<MftRecord> records_;
    std::unordered_map<uint64_t, size_t> lookup_;
};

}  // namespace fc
