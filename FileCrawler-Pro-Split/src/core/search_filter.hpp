#pragma once

#include <cstdint>
#include <cwctype>
#include <string>
#include <string_view>

namespace fc {

namespace detail {

inline bool iequals(std::wstring_view a, std::wstring_view b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) {
            return false;
        }
    }
    return true;
}

// All digits, at least one, no overflow.
inline bool parseNumber(std::wstring_view digits, uint64_t& out)
{
    if (digits.empty()) {
        return false;
    }
    uint64_t n = 0;
    for (const wchar_t c : digits) {
        if (c < L'0' || c > L'9') {
            return false;
        }
        const uint64_t digit = static_cast<uint64_t>(c - L'0');
        if (n > (UINT64_MAX - digit) / 10) {
            return false;
        }
        n = n * 10 + digit;
    }
    out = n;
    return true;
}

}  // namespace detail

// Query text like "ext:pdf size:>10mb date:7d type:folder report", parsed once per search.
// A token that is not a valid filter stays in the name text.
struct SearchFilter {
    enum class Kind { Any, File, Folder };

    std::wstring name;           // the remaining text; engines match it as a substring
    std::wstring ext;            // lowercase, no dot; empty = any
    Kind kind = Kind::Any;
    bool hasSize = false;
    bool sizeBigger = true;      // size:> (true) or size:< (false)
    uint64_t sizeBytes = 0;
    uint64_t modifiedAfter = 0;  // FILETIME ticks; 0 = any

    // True when size or date must be read (the index does not hold them).
    bool needsStat() const { return hasSize || modifiedAfter != 0; }
    bool active() const { return !ext.empty() || kind != Kind::Any || needsStat(); }

    // Cheap checks on the name and kind only.
    bool acceptsName(std::wstring_view fileName, bool isDirectory) const
    {
        if ((kind == Kind::Folder && !isDirectory) || (kind == Kind::File && isDirectory)) {
            return false;
        }
        if (ext.empty()) {
            return true;
        }
        const size_t dot = fileName.rfind(L'.');
        return !isDirectory && dot != std::wstring_view::npos &&
               detail::iequals(fileName.substr(dot + 1), ext);
    }

    // Size and date. A folder never matches a size filter.
    bool acceptsStat(uint64_t size, uint64_t modified, bool isDirectory) const
    {
        if (hasSize) {
            if (isDirectory || (sizeBigger ? size <= sizeBytes : size >= sizeBytes)) {
                return false;
            }
        }
        return modified >= modifiedAfter;
    }

    // nowTicks: current time as FILETIME ticks (a parameter, so the parser stays pure).
    static SearchFilter parse(std::wstring_view text, uint64_t nowTicks)
    {
        SearchFilter filter;
        size_t pos = 0;
        while (pos < text.size()) {
            while (pos < text.size() && text[pos] == L' ') {
                ++pos;
            }
            size_t end = pos;
            while (end < text.size() && text[end] != L' ') {
                ++end;
            }
            if (end == pos) {
                break;
            }
            const std::wstring_view token = text.substr(pos, end - pos);
            pos = end;
            if (!filter.consume(token, nowTicks)) {
                if (!filter.name.empty()) {
                    filter.name += L' ';
                }
                filter.name.append(token);
            }
        }
        return filter;
    }

private:
    bool consume(std::wstring_view token, uint64_t nowTicks)
    {
        const size_t colon = token.find(L':');
        if (colon == std::wstring_view::npos || colon + 1 == token.size()) {
            return false;
        }
        const std::wstring_view key = token.substr(0, colon);
        std::wstring_view value = token.substr(colon + 1);

        if (detail::iequals(key, L"ext")) {
            if (value.front() == L'.') {
                value.remove_prefix(1);
            }
            if (value.empty()) {
                return false;
            }
            ext.assign(value);
            for (wchar_t& c : ext) {
                c = static_cast<wchar_t>(std::towlower(c));
            }
            return true;
        }
        if (detail::iequals(key, L"type")) {
            if (detail::iequals(value, L"folder")) {
                kind = Kind::Folder;
            } else if (detail::iequals(value, L"file")) {
                kind = Kind::File;
            } else {
                return false;
            }
            return true;
        }
        if (detail::iequals(key, L"size")) {
            if (value.front() != L'>' && value.front() != L'<') {
                return false;
            }
            size_t i = 1;
            while (i < value.size() && value[i] >= L'0' && value[i] <= L'9') {
                ++i;
            }
            uint64_t bytes = 0;
            if (!detail::parseNumber(value.substr(1, i - 1), bytes)) {
                return false;
            }
            const std::wstring_view unit = value.substr(i);
            uint64_t factor = 0;
            if (unit.empty() || detail::iequals(unit, L"b")) {
                factor = 1;
            } else if (detail::iequals(unit, L"kb")) {
                factor = 1ull << 10;
            } else if (detail::iequals(unit, L"mb")) {
                factor = 1ull << 20;
            } else if (detail::iequals(unit, L"gb")) {
                factor = 1ull << 30;
            } else if (detail::iequals(unit, L"tb")) {
                factor = 1ull << 40;
            } else {
                return false;
            }
            if (bytes > UINT64_MAX / factor) {
                return false;
            }
            hasSize = true;
            sizeBigger = value.front() == L'>';
            sizeBytes = bytes * factor;
            return true;
        }
        if (detail::iequals(key, L"date")) {
            uint64_t days = 0;
            if (value.size() < 2 || (value.back() != L'd' && value.back() != L'D') ||
                !detail::parseNumber(value.substr(0, value.size() - 1), days) || days == 0 ||
                days > 1000000) {
                return false;
            }
            const uint64_t span = days * 864000000000ull;  // 1 day in 100 ns ticks
            modifiedAfter = nowTicks > span ? nowTicks - span : 1;
            return true;
        }
        return false;
    }
};

}  // namespace fc
