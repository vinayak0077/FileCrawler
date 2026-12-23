#pragma once

#include <string_view>

namespace fc {

class Log {
public:
    static void info(std::wstring_view text);
    static void warn(std::wstring_view text);
    static void error(std::wstring_view text);

private:
    static void write(const wchar_t* level, std::wstring_view text);
};

} // namespace fc
