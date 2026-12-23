#include "platform/utf8.hpp"

#include <windows.h>

namespace fc::platform {

std::string Utf8::toUtf8(std::wstring_view text) {
    if (text.empty()) return {};
    const int wideLen = static_cast<int>(text.size());
    const int len = WideCharToMultiByte(CP_UTF8, 0, text.data(), wideLen, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), wideLen, out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring Utf8::fromUtf8(std::string_view text) {
    if (text.empty()) return {};
    const int narrowLen = static_cast<int>(text.size());
    const int len = MultiByteToWideChar(CP_UTF8, 0, text.data(), narrowLen, nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), narrowLen, out.data(), len);
    return out;
}

}  // namespace fc::platform
