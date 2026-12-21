#pragma once
#include "core/transfers.hpp"
#include "ui/theme.hpp"

namespace fc::ui {
bool archiveOptions(HWND owner, const Theme& theme, FileOp& op);
Choice reviewFiles(HWND owner, const Theme& theme, const Path& folder, ConflictFiles& rows);
Choice resolveConflict(HWND owner, const Theme& theme, const Path& path, Collision type);
}
