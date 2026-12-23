#include "ui/message_dialog.hpp"
#include "ui/dialog.hpp"

namespace fc::ui {

void MessageDialog::show(HWND owner, const std::wstring& text, const Theme& theme, bool warning)
{
    detail::runDialog(owner, L"FileCrawler", text.c_str(), theme,
                      warning ? detail::DialogKind::Warning : detail::DialogKind::Information);
}

bool MessageDialog::confirm(HWND owner, const std::wstring& text, const Theme& theme, bool destructive)
{
    return detail::runDialog(owner, L"FileCrawler", text.c_str(), theme,
                             destructive ? detail::DialogKind::Destructive : detail::DialogKind::Confirmation);
}

} // namespace fc::ui
