#pragma once

#include <string>
#include <string_view>

namespace fc::names {

inline size_t stemLength(std::wstring_view name, bool directory)
{
    const auto dot = name.rfind(L'.');
    return directory || dot == 0 || dot == name.npos ? name.size() : dot;
}

inline std::wstring numbered(std::wstring_view name, bool directory, size_t index)
{
    const auto split = stemLength(name, directory);
    return std::wstring(name.substr(0, split)) + L" (" + std::to_wstring(index) + L")" +
           std::wstring(name.substr(split));
}

inline std::wstring batchName(std::wstring_view base, std::wstring_view oldName, bool directory, size_t index)
{
    return numbered(base, true, index) + std::wstring(oldName.substr(stemLength(oldName, directory)));
}

// Return a specific correction for Windows shell names. The native edit counts UTF-16 units.
inline const wchar_t* problem(std::wstring_view name)
{
    if (name.empty()) return L"Enter a name.";
    if (name.size() > 255) return L"Shorten the name to 255 characters or fewer, including its extension.";
    if (name.back() == L'.' || name.back() == L' ') return L"Remove the trailing period or space.";
    for (wchar_t c : name) {
        if (c < 32 || std::wstring_view(L"\\/:*?\"<>|").find(c) != name.npos)
            return L"Remove control characters and any of these characters: \\ / : * ? \" < > |";
    }
    auto device = name.substr(0, name.find(L'.'));
    while (!device.empty() && device.back() == L' ') device.remove_suffix(1);
    if (device.size() < 3 || device.size() > 7) return nullptr;
    std::wstring key(device);
    for (auto& c : key) if (c >= L'a' && c <= L'z') c = static_cast<wchar_t>(c - L'a' + L'A');
    if (key == L"CON" || key == L"PRN" || key == L"AUX" || key == L"NUL" ||
        key == L"CONIN$" || key == L"CONOUT$" ||
        (key.size() == 4 && (key.starts_with(L"COM") || key.starts_with(L"LPT")) &&
         std::wstring_view(L"123456789\u00b9\u00b2\u00b3").find(key[3]) != name.npos))
        return L"Windows reserves that device name. Choose another name.";
    return nullptr;
}

} // namespace fc::names
