#pragma once

#include <windows.h>

#include "core/path.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

class PropertiesDialog {
public:
    // Shows a modal dialog for one file or folder. Returns when the dialog is closed.
    static void show(HWND owner, const Path& path, const Theme& theme = Theme::dark());
};

}  // namespace fc::ui
