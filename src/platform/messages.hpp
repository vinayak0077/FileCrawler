#pragma once

#include <windows.h>

namespace fc {

// Posted by workers to the main window. WM_FC_PROGRESS carries the percent in wParam.
inline constexpr UINT WM_FC_JOB_DONE = WM_APP + 1;
inline constexpr UINT WM_FC_PROGRESS = WM_APP + 2;
// Posted by ThumbWorker after it caches new thumbnails. No payload.
inline constexpr UINT WM_FC_THUMB_READY = WM_APP + 10;
// Posted by FolderWatcher. wParam = watch id, lParam = 1 if the folder is gone.
inline constexpr UINT WM_FC_FOLDER_CHANGED = WM_APP + 20;

inline constexpr UINT WM_FC_CONFLICT = WM_APP + 81;
inline constexpr UINT WM_FC_DROP_MENU = WM_APP + 82;
struct DropMenu { HMENU menu; POINT at; bool handled = false; };

} // namespace fc