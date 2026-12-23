#pragma once

#include "core/archive_policy.hpp"
#include <span>
#include <vector>

// A bounded envelope check before libarchive allocates its seekable ZIP index.
// Decoding, ZIP64 entry sizes, CRCs and compression remain libarchive's job.
namespace fc::archive_policy {
using Bytes = std::span<const unsigned char>;
inline uint64_t little(Bytes data, size_t offset, unsigned width = 4)
{
    uint64_t n = 0;
    for (unsigned i = 0; i < width; ++i) n |= uint64_t(data[offset + i]) << (i * 8);
    return n;
}

template<typename Read>
bool directory(uint64_t length, Read read)
{
    if (length < 22) return false;
    std::vector<unsigned char> tail(static_cast<size_t>(std::min<uint64_t>(length, 65535 + 22)));
    if (!read(length - tail.size(), tail)) return false;
    size_t pos = tail.size() - 22;
    while (little(tail, pos) != 0x06054b50 || pos + 22 + little(tail, pos + 20, 2) != tail.size()) {
        if (!pos) return false;
        --pos;
    }
    if (little(tail, pos + 4) != 0 || little(tail, pos + 8, 2) != little(tail, pos + 10, 2)) return false;
    uint64_t count = little(tail, pos + 10, 2);
    uint64_t size = little(tail, pos + 12), start = little(tail, pos + 16);
    uint64_t end = length - tail.size() + pos;
    if (count == 65535 || start == UINT32_MAX || size == UINT32_MAX) {
        std::vector<unsigned char> locator(20), wide(56);
        if (end < 76 || !read(end - 20, locator) || little(locator, 0) != 0x07064b50 ||
            little(locator, 4) != 0 || little(locator, 16) != 1) return false;
        const auto offset = little(locator, 8, 8);
        if (offset > end - 76 || !read(offset, wide) || little(wide, 0) != 0x06064b50 ||
            little(wide, 16, 8) != 0 || little(wide, 24, 8) != little(wide, 32, 8)) return false;
        end = offset;
        count = little(wide, 32, 8);
        size = little(wide, 40, 8);
        start = little(wide, 48, 8);
    }
    if (count > maxEntries || size > 16 * 1024 * 1024 || start > end || size != end - start) return false;
    std::vector<unsigned char> index(static_cast<size_t>(size));
    if (size && !read(start, index)) return false;
    size_t at = 0;
    for (uint64_t i = 0; i < count; ++i) {
        if (index.size() - at < 46 || little(index, at) != 0x02014b50) return false;
        const auto flags = little(index, at + 8, 2), method = little(index, at + 10, 2);
        const auto attrs = little(index, at + 38);
        const auto type = (attrs >> 16) & 0170000;
        if ((flags & 0x41) || (method != 0 && method != 8) || (attrs & 0x400) ||
            (type && type != 0100000 && type != 0040000)) return false;
        const size_t n = static_cast<size_t>(little(index, at + 28, 2));
        const auto next = at + 46 + n + little(index, at + 30, 2) + little(index, at + 32, 2);
        if (!n || n > 16384 || next > index.size()) return false;
        // Reject ambiguous raw names even when a Unicode extra field supplies another one.
        const std::string_view path(reinterpret_cast<const char*>(index.data() + at + 46), n);
        if (path.find('\0') != path.npos || path.find(':') != path.npos) return false;
        for (size_t first = 0; first < path.size();) {
            const auto slash = path.find_first_of("/\\", first);
            const auto part = path.substr(first, slash - first);
            if (part.empty() || part == "." || part == "..") return false;
            if (slash == path.npos) break;
            first = slash + 1;
        }
        at = static_cast<size_t>(next);
    }
    return at == index.size();
}
} // namespace fc::archive_policy
