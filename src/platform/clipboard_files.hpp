#pragma once

#include <windows.h>

#include <vector>

#include "core/path.hpp"

namespace fc::platform {

// Puts files on the Windows clipboard (CF_HDROP + Preferred DropEffect), so other apps can paste them.
bool setClipboardFiles(HWND owner, const std::vector<Path>& paths, bool cut);
// Reads files from the Windows clipboard. cut is true if the source asked for a move.
bool getClipboardFiles(HWND owner, std::vector<Path>& paths, bool& cut);
// Empties the clipboard, only if it currently holds files.
void clearClipboardFiles(HWND owner, DWORD expectedSequence = 0);

} // namespace fc::platform