#pragma once
#include "core/item_name.hpp"
#include <algorithm>
#include <cstdint>
#include <set>

namespace fc::archive_policy {
constexpr uint64_t GiB = 1024ull * 1024 * 1024;
constexpr uint64_t maxFile = 16 * GiB, maxTotal = 64 * GiB;
constexpr size_t maxEntries = 50000, maxDepth = 64, maxNames = 4 * 1024 * 1024;

// Return a portable, slash-separated relative member or an empty string on rejection.
inline std::wstring normalize(std::wstring name, bool directory)
{
    std::replace(name.begin(), name.end(), L'\\', L'/');
    if (directory && !name.empty() && name.back() == L'/') name.pop_back();
    if (name.empty() || name.size() > 4096) return {};
    size_t first = 0, depth = 0;
    for (;;) {
        size_t end = name.find(L'/', first);
        const auto piece = std::wstring_view(name).substr(first, end - first);
        if (++depth > maxDepth || names::problem(piece)) return {};
        if (end == name.npos) return name;
        first = end + 1;
    }
}

template<class Less>
struct Limits {
    std::set<std::wstring, Less> seen;
    uint64_t bytes = 0;
    size_t chars = 0;
    bool add(const std::wstring& name, uint64_t size)
    {
        if (name.empty() || seen.size() >= maxEntries || size > maxFile || size > maxTotal - bytes ||
            name.size() > maxNames - chars || !seen.insert(name).second) return false;
        bytes += size;
        chars += name.size();
        return true;
    }
};
} // namespace fc::archive_policy
