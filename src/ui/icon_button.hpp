#pragma once

#include <windows.h>

#include "core/result.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

// Owner-painted icon button (icon font glyph on a rounded hover pill).
// Sends WM_COMMAND(id, BN_CLICKED) to its parent, like a push button.
class IconButton {
public:
    IconButton() = default;
    ~IconButton();
    IconButton(const IconButton&) = delete;
    IconButton& operator=(const IconButton&) = delete;

    // glyph is an icon font code point; name is the accessible name (not drawn).
    Result<void> create(HWND parent, HINSTANCE instance, int id, wchar_t glyph, const wchar_t* name);
    HWND handle() const { return hwnd_; }
    void setBounds(int x, int y, int size);
    // Safe to call before create(): the theme is kept and used on first paint.
    void setTheme(const Theme& theme);

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void paint();
    void ensureFont(int dpi);
    void refresh();
    void setHot(bool hot);
    void setPressed(bool pressed);
    void click();

    HWND hwnd_ = nullptr;
    int id_ = 0;
    wchar_t glyph_ = 0;
    Theme theme_ = Theme::dark();
    HFONT font_ = nullptr;
    int fontDpi_ = 0;
    bool hot_ = false;
    bool pressed_ = false;
    bool focused_ = false;
    bool tracking_ = false;
};

} // namespace fc::ui