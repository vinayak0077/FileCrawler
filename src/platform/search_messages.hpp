#pragma once

#include <windows.h>

namespace fc {

// wParam = search id, lParam = heap-allocated std::vector<FileEntry>* (receiver deletes it).
inline constexpr UINT WM_FC_SEARCH_HITS = WM_APP + 3;

// wParam = record count, lParam = heap-allocated Error* (null on success; receiver deletes it).
inline constexpr UINT WM_FC_INDEX_DONE = WM_APP + 4;

} // namespace fc
