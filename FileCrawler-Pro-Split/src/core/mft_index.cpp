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
}

void MftIndex::add(MftRecord record)
{
    if (record.attributes & kDirectoryAttribute) lookup_.emplace(record.ref, records_.size());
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

namespace {
wchar_t fold(wchar_t c)
{
    if (c >= L'A' && c <= L'Z') return static_cast<wchar_t>(c + 32);
    return c < 128 ? c : static_cast<wchar_t>(std::towlower(c));
}
}

void MftIndex::visit(std::wstring_view query, const std::atomic_bool& cancelled,
                     const std::function<bool(size_t)>& visitor) const
{
    std::wstring needle(query);
    for (auto& c : needle) c = fold(c);
    for (size_t i = 0; i < records_.size() && !cancelled.load(); ++i) {
        const auto& name = records_[i].name;
        if (needle.empty()) {
            if (!visitor(i)) break;
            continue;
        }
        if (name.size() < needle.size()) continue;
        for (size_t j = 0; j <= name.size() - needle.size(); ++j) {
            if (fold(name[j]) != needle.front()) continue;
            size_t k = 1;
            while (k < needle.size() && fold(name[j + k]) == needle[k]) ++k;
            if (k == needle.size()) {
                if (!visitor(i)) return;
                break;
            }
        }
    }
}

std::vector<size_t> MftIndex::search(std::wstring_view query, size_t maxHits) const
{
    std::vector<size_t> hits;
    if (query.empty() || !maxHits) return hits;
    const std::atomic_bool cancelled{false};
    visit(query, cancelled, [&](size_t i) {
        hits.push_back(i);
        return hits.size() < maxHits;
    });
    return hits;
}

}  // namespace fc
