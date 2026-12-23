#pragma once

#include <string>
#include <string_view>

namespace fc::platform {

class Utf8 {
public:
    static std::string toUtf8(std::wstring_view text);
    static std::wstring fromUtf8(std::string_view text);
};

}  // namespace fc::platform
