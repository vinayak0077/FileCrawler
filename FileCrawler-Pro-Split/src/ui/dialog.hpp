#pragma once

#include "ui/theme.hpp"
#include <string>

namespace fc::ui::detail {

enum class DialogKind { Input, Information, Warning, Confirmation, Destructive };

// For input, value supplies the initial text and changes only on acceptance.
bool runDialog(HWND owner, const wchar_t* title, const wchar_t* text, const Theme& theme,
               DialogKind kind, std::wstring* value = nullptr);

} // namespace fc::ui::detail
