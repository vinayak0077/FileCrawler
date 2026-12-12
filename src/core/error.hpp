#pragma once

#include <string>

namespace fc {

enum class ErrorCode {
    Ok,
    NotFound,
    AccessDenied,
    IoError,
    Cancelled,
    InvalidArgument,
    Unsupported,
};

struct Error {
    ErrorCode code;
    std::wstring message;
    unsigned long win32 = 0;
};

} // namespace fc
