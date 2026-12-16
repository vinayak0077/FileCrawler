#pragma once

#include <windows.h>

#include <string>

#include "core/path.hpp"

namespace fc::platform {

struct ProjectMap {
    Path file;          // <folder name>_MAP.md
    std::wstring error; // empty on success
};

// Runs project_crawler.py (next to the exe) on folder. Blocks, so call it off the UI thread.
// The map goes into the folder if keepInFolder, otherwise into the Temp folder.
ProjectMap buildProjectMap(const Path& folder, bool keepInFolder);

bool copyToClipboard(HWND owner, const std::wstring& text);

// Puts the file itself on the clipboard, as Explorer's Copy does.
bool copyFileToClipboard(HWND owner, const Path& file);

} // namespace fc::platform
