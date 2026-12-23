#pragma once
// Reads an image's width and height straight from the file header.
// No decoding, so it is fast. Supports PNG, JPEG, GIF, BMP and WebP.
// A width of 0 means "not an image we can read".

#include <cstdint>
#include <cwctype>
#include <fstream>
#include <string>
#include <vector>

namespace fc::platform {

struct ImageSize {
    uint32_t width = 0;
    uint32_t height = 0;
};

inline bool hasImageExtension(const std::wstring& name)
{
    const size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos) {
        return false;
    }
    std::wstring ext = name.substr(dot + 1);
    for (wchar_t& c : ext) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return ext == L"png" || ext == L"jpg" || ext == L"jpeg" || ext == L"gif" || ext == L"bmp" || ext == L"webp";
}

namespace detail {

inline uint32_t be16(const unsigned char* p) { return (uint32_t(p[0]) << 8) | p[1]; }
inline uint32_t be32(const unsigned char* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
inline uint32_t le16(const unsigned char* p) { return p[0] | (uint32_t(p[1]) << 8); }
inline uint32_t le24(const unsigned char* p) { return p[0] | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16); }
inline uint32_t le32(const unsigned char* p) { return le16(p) | (le16(p + 2) << 16); }

inline ImageSize jpegSize(std::ifstream& in)
{
    in.seekg(2, std::ios::beg); // skip FF D8
    for (int guard = 0; guard < 256; ++guard) {
        int c = in.get();
        while (in && c != 0xFF) {
            c = in.get();
        }
        int marker = in.get();
        while (in && marker == 0xFF) {
            marker = in.get(); // fill bytes
        }
        if (!in) {
            return {};
        }
        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
            continue; // markers with no length
        }
        unsigned char len[2];
        if (!in.read(reinterpret_cast<char*>(len), 2)) {
            return {};
        }
        const uint32_t length = be16(len);
        const bool isFrame = marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
        if (isFrame) {
            unsigned char f[5]; // precision, height(2), width(2)
            if (!in.read(reinterpret_cast<char*>(f), 5)) {
                return {};
            }
            return {be16(f + 3), be16(f + 1)};
        }
        if (length < 2) {
            return {};
        }
        in.seekg(static_cast<std::streamoff>(length) - 2, std::ios::cur);
    }
    return {};
}

} // namespace detail

inline ImageSize readImageSize(const std::wstring& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return {};
    }
    unsigned char h[32] = {};
    in.read(reinterpret_cast<char*>(h), sizeof(h));
    const std::streamsize got = in.gcount();
    if (got < 12) {
        return {};
    }

    // PNG
    if (got >= 24 && h[0] == 0x89 && h[1] == 'P' && h[2] == 'N' && h[3] == 'G') {
        return {detail::be32(h + 16), detail::be32(h + 20)};
    }
    // GIF
    if (h[0] == 'G' && h[1] == 'I' && h[2] == 'F') {
        return {detail::le16(h + 6), detail::le16(h + 8)};
    }
    // BMP
    if (got >= 26 && h[0] == 'B' && h[1] == 'M') {
        const uint32_t dib = detail::le32(h + 14);
        if (dib == 12) {
            return {detail::le16(h + 18), detail::le16(h + 20)};
        }
        const int32_t w = static_cast<int32_t>(detail::le32(h + 18));
        const int32_t ht = static_cast<int32_t>(detail::le32(h + 22));
        return {static_cast<uint32_t>(w < 0 ? -w : w), static_cast<uint32_t>(ht < 0 ? -ht : ht)};
    }
    // JPEG
    if (h[0] == 0xFF && h[1] == 0xD8) {
        return detail::jpegSize(in);
    }
    // WebP
    if (got >= 30 && h[0] == 'R' && h[1] == 'I' && h[2] == 'F' && h[3] == 'F' && h[8] == 'W' && h[9] == 'E' &&
        h[10] == 'B' && h[11] == 'P') {
        if (h[12] == 'V' && h[13] == 'P' && h[14] == '8' && h[15] == ' ') { // lossy
            return {detail::le16(h + 26) & 0x3FFF, detail::le16(h + 28) & 0x3FFF};
        }
        if (h[12] == 'V' && h[13] == 'P' && h[14] == '8' && h[15] == 'L') { // lossless
            const uint32_t w = 1 + (h[21] | ((h[22] & 0x3Fu) << 8));
            const uint32_t ht = 1 + ((h[22] >> 6) | (uint32_t(h[23]) << 2) | ((h[24] & 0xFu) << 10));
            return {w, ht};
        }
        if (h[12] == 'V' && h[13] == 'P' && h[14] == '8' && h[15] == 'X') { // extended
            return {1 + detail::le24(h + 24), 1 + detail::le24(h + 27)};
        }
    }
    return {};
}

} // namespace fc::platform