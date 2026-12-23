#include "ui/input_dialog.hpp"
#include "ui/dialog.hpp"

namespace fc::ui {

std::optional<std::wstring> promptForText(HWND owner, const wchar_t* title, const wchar_t* label,
                                          const std::wstring& initial)
{
    return promptForText(owner, title, label, initial, Theme::dark());
}

std::optional<std::wstring> promptForText(HWND owner, const wchar_t* title, const wchar_t* label,
                                          const std::wstring& initial, const Theme& theme)
{
    std::wstring result = initial;
    if (!detail::runDialog(owner, title, label, theme, detail::DialogKind::Input, &result)) {
        return std::nullopt;
    }
    return result;
}

} // namespace fc::ui
