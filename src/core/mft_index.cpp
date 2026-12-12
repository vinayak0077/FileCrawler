#include "core/mft_index.hpp"

#include <cwctype>
#include <utility>

namespace fc {
namespace {

constexpr uint64_t kRecordMask = 0x0000FFFFFFFFFFFFull;   // low 48 bits; the top 16 are a sequence number
constexpr uint64_t kRootRecord = 5;
constexpr size_t kMaxDepth = 260;

bool isRoot(uint64_t ref)
{
    return (ref & kRecordMask) == kRootRecord;
}

}  // namespace

void MftIndex::reserve(size_t count)
{
    records_.reserve(count);
    lookup_.reserve(count);
}

void MftIndex::add(MftRecord record)
{
    lookup_.emplace(record.ref, records_.size());
    records_.push_back(std::move(record));
}

Path MftIndex::fullPath(size_t recordIndex) const
{
    if (recordIndex >= records_.size()) {
        return {};
    }

    std::vector<const std::wstring*> parts;
    const MftRecord* current = &records_[recordIndex];
    for (size_t depth = 0; depth < kMaxDepth; ++depth) {
        if (isRoot(current->ref)) {
            break;
        }
        parts.push_back(&current->name);
        if (isRoot(current->parentRef)) {
            break;
        }
        const auto parent = lookup_.find(current->parentRef);
        if (parent == lookup_.end()) {
            break;   // orphan: treat it as sitting in the root
        }
        current = &records_[parent->second];
    }

    Path path;
    if (drive_ != 0) {
        path.push_back(drive_);
        path.push_back(L':');
    }
    if (parts.empty()) {
        path.push_back(L'\\');
        return path;
    }
    for (auto part = parts.rbegin(); part != parts.rend(); ++part) {
        path.push_back(L'\\');
        path += **part;
    }
    return path;
}

std::vector<size_t> MftIndex::search(std::wstring_view query, size_t maxHits) const
{
    std::vector<size_t> hits;
    if (query.empty() || maxHits == 0) {
        return hits;
    }

    std::wstring needle(query);
    for (wchar_t& c : needle) {
        c = static_cast<wchar_t>(std::towlower(c));
    }

    std::wstring buffer;
    for (size_t i = 0; i < records_.size(); ++i) {
        const std::wstring& name = records_[i].name;
        if (name.size() < needle.size()) {
            continue;
        }
        buffer.assign(name);
        for (wchar_t& c : buffer) {
            c = static_cast<wchar_t>(std::towlower(c));
        }
        if (buffer.find(needle) != std::wstring::npos) {
            hits.push_back(i);
            if (hits.size() >= maxHits) {
                break;
            }
        }
    }
    return hits;
}

}  // namespace fc
