#pragma once

#include <windows.h>

#include <optional>
#include <string>

namespace fc::ui {

// Modal single-line text prompt. Returns nullopt if the user cancels.
std::optional<std::wstring> promptForText(HWND owner, const wchar_t* title, const wchar_t* label,
                                          const std::wstring& initial);

struct Theme;
std::optional<std::wstring> promptForText(HWND owner, const wchar_t* title, const wchar_t* label,
                                          const std::wstring& initial, const Theme& theme);

} // namespace fc::ui
