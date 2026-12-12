#pragma once

#include <windows.h>

#include <string>

#include "ui/theme.hpp"

namespace fc::ui {

// A themed replacement for MessageBoxW with a single OK button.
class MessageDialog {
public:
    // Modal. Returns when the dialog is closed.
    static void show(HWND owner, const std::wstring& text, const Theme& theme, bool warning);
};

} // namespace fc::ui
