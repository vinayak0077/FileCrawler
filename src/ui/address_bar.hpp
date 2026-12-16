#pragma once

#include <windows.h>

#include <functional>
#include <string>
#include <vector>

#include "core/path.hpp"
#include "core/result.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

// Shows the path as clickable breadcrumbs; switches to an edit box for typing.
class AddressBar {
public:
    AddressBar() = default;
    ~AddressBar();
    AddressBar(const AddressBar&) = delete;
    AddressBar& operator=(const AddressBar&) = delete;

    Result<void> create(HWND parent, HINSTANCE instance);
    HWND handle() const { return hwnd_; }
    void setBounds(const RECT& bounds);
    void setPath(const Path& path);
    void setTheme(const Theme& theme);
    // Colors for the edit box. Returns nullptr if unthemed.
    HBRUSH ctlColor(HDC dc) const;
    // Shows the text path with everything selected (click on empty space, Ctrl+L, Alt+D).
    void beginEdit();

    std::function<void(Path)> onNavigate;
    std::function<void(std::wstring)> onError;

private:
    struct Crumb {
        std::wstring label;
        Path path;
        RECT rect{}; // empty while collapsed into "..."
    };
    static constexpr int kNone = -1;     // empty space
    static constexpr int kOverflow = -2; // the "..." button
    static constexpr int kIdle = -3;     // no mouse button down

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK editProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                     UINT_PTR subclassId, DWORD_PTR refData);
    LRESULT onMessage(UINT message, WPARAM wParam, LPARAM lParam);
    int scale(int value) const;
    bool editing() const;
    void leaveEdit();
    void submit();
    void layout();
    void paint();
    int hitTest(POINT point) const;
    void setHot(int hot);
    void showOverflowMenu();
    static LRESULT CALLBACK suggestProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    void scheduleSuggest();
    void showSuggest();
    void closeSuggest();
    void moveSuggest(int delta);
    void acceptSuggest();
    void paintSuggest();
    bool suggestOpen() const { return !items_.empty(); }

    HWND hwnd_ = nullptr;
    HWND edit_ = nullptr;
    Theme theme_ = Theme::dark();
    HBRUSH brush_ = nullptr;
    HFONT font_ = nullptr; // owned by the main window (WM_SETFONT)
    HFONT chevronFont_ = nullptr;
    int chevronDpi_ = 0;
    Path path_;
    std::vector<Crumb> crumbs_;
    size_t firstVisible_ = 0;
    RECT overflowRect_{};
    int hot_ = kNone;
    int pressed_ = kIdle;
    bool reportingError_ = false; // keeps the edit box open behind the message box
    HWND suggest_ = nullptr; // popup list, created on first use; never takes focus
    std::vector<std::wstring> items_; // non-empty only while the list is shown
    std::wstring suggestParent_;      // the typed parent, unexpanded, kept for completion
    int suggestSel_ = -1;
};

} // namespace fc::ui
