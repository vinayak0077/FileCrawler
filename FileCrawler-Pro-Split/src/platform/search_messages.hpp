#pragma once

#include <windows.h>

namespace fc {

// wParam = search id, lParam unused. SearchDispatch owns the batch.
inline constexpr UINT WM_FC_SEARCH_HITS = WM_APP + 3;

// wParam = record count, lParam unused. The application owns the error until join.
inline constexpr UINT WM_FC_INDEX_DONE = WM_APP + 4;

} // namespace fc
