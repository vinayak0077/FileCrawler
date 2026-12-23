#pragma once

#include <windows.h>

#include <string>

#include "ui/theme.hpp"

namespace fc::ui {

class MessageDialog {
public:
    // Modal. Returns when the dialog is closed.
    static void show(HWND owner, const std::wstring& text, const Theme& theme, bool warning);
    // Cancel is the initial default. Close, Escape and failure also return false.
    static bool confirm(HWND owner, const std::wstring& text, const Theme& theme,
                        bool destructive = false);
};

} // namespace fc::ui
