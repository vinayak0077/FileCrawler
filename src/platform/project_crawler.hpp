#pragma once

#include <windows.h>

#include <string>

#include "core/path.hpp"

namespace fc::platform {

struct ProjectMap {
    std::wstring text;  // PROJECT_MAP.md, with CRLF line ends
    Path file;
    std::wstring error; // empty on success
};

// Runs project_crawler.py (next to the exe) on folder. Blocks, so call it off the UI thread.
ProjectMap buildProjectMap(const Path& folder);

bool copyToClipboard(HWND owner, const std::wstring& text);

} // namespace fc::platform
