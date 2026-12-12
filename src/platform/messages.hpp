#pragma once

#include <windows.h>

namespace fc {

// Posted by workers to the main window. WM_FC_PROGRESS carries the percent in wParam.
inline constexpr UINT WM_FC_JOB_DONE = WM_APP + 1;
inline constexpr UINT WM_FC_PROGRESS = WM_APP + 2;
// Posted by ThumbWorker after it caches new thumbnails. No payload.
inline constexpr UINT WM_FC_THUMB_READY = WM_APP + 10;

} // namespace fc