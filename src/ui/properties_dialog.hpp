#pragma once

#include <windows.h>

#include "core/path.hpp"

namespace fc::ui {

class PropertiesDialog {
public:
    // Shows a modal dialog for one file or folder. Returns when the dialog is closed.
    static void show(HWND owner, const Path& path);
};

}  // namespace fc::ui
