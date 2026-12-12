#pragma once

#include <windows.h>

namespace fc::ui {

// The monochrome icon set: assets/icons/<size>/<name>.png, next to the exe (or in a parent folder of it,
// which is handy for build/Debug layouts).
class IconPack {
public:
    // Picks the smallest packed size that is at least pixelSize. Returns nullptr when the file is missing
    // or cannot be decoded, so callers can fall back to a shell icon. The caller owns the icon (DestroyIcon).
    static HICON load(const wchar_t* name, int pixelSize);
};

} // namespace fc::ui
