#pragma once

#include <windows.h>

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "core/result.hpp"
#include "core/sort.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

// Self-painted command bar: one focusable window, buttons tracked by index.
class CommandBar {
public:
    enum class Command { NewFolder, Cut, Copy, Paste, Rename, Delete };

    CommandBar() = default;
    ~CommandBar();
    CommandBar(const CommandBar&) = delete;
    CommandBar& operator=(const CommandBar&) = delete;

    Result<void> create(HWND parent, HINSTANCE instance);
    void setBounds(const RECT& bounds);
    void setTheme(const Theme& theme);
    void setDpi(int dpi);
    void setEnabled(Command command, bool enabled);
    void setSortSpec(fc::SortSpec spec); // marks the current choice in the Sort menu
    void setViewMode(int mode) { viewMode_ = mode; } // marks the current choice in the View menu
    void setGroup(int by, int direction) // marks the current choice in the Group by submenu
    {
        groupBy_ = by;
        groupDirection_ = direction;
    }
    void setShowOptions(bool hidden, bool extensions) // marks the toggles in the View menu
    {
        showHidden_ = hidden;
        showExtensions_ = extensions;
    }
    HWND handle() const { return hwnd_; }

    void setCrawlerBusy(bool busy); // the logo turns teal while Project Crawler runs

    static HMENU makeNewMenu();
    int showNewMenu();
    int showMenu(HMENU menu, POINT screen); // themed popup; destroys the menu, returns the chosen id

    // Items use ids base+1..base+6; pass (id - base) to the matching apply call.
    void appendViewItems(HMENU menu, UINT base) const;
    void appendSortItems(HMENU menu, UINT base) const;
    void applyView(int choice);
    void applySort(int choice);

    std::function<void(Command)> onCommand;
    std::function<void(fc::SortSpec)> onSort;
    std::function<void(int)> onView; // a ui::ViewMode value
    std::function<void(int, int)> onGroup; // a ui::GroupBy value and a SortDirection value
    std::function<void(bool, bool)> onShowOptions; // new hidden-items and file-name-extensions state
    // The Project Crawler logo at the right end. A click is reported only once no second click follows.
    std::function<void()> onCrawlerClick;
    std::function<void()> onCrawlerDoubleClick;

private:
    static constexpr int kButtonCount = 9; // the six commands, Sort, View, then Project Crawler

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void layoutButtons();
    void paint(HDC dc) const;
    int hitTest(POINT point) const;
    void invalidateButton(int index) const;
    void setHot(int index);
    bool moveFocus(int step);
    void activate(int index);
    void showSortMenu();
    void showViewMenu();
    void appendGroupMenu(HMENU menu) const;
    void applyGroup(int id);
    void applyShow(int id);
    int trackMenu(HMENU menu, int button); // shows a popup in theme colors, returns the chosen id
    void measureMenuItem(MEASUREITEMSTRUCT& item) const;
    void drawMenuItem(const DRAWITEMSTRUCT& item) const;
    void paintMenuFrame(HWND popup) const;
    void loadCrawlerIcons(int dpi);
    void startFade();
    void stepFade();
    void drawCrawlerIcon(HDC dc, const RECT& button) const;

    HWND hwnd_ = nullptr;
    HWND tooltip_ = nullptr;
    HFONT uiFont_ = nullptr;
    HFONT iconFont_ = nullptr;
    HICON crawlerIcon_ = nullptr;
    HICON crawlerActiveIcon_ = nullptr;
    bool crawlerClickPending_ = false;
    bool crawlerBusy_ = false;
    float fade_ = 0.0f; // 0 is the grey logo, 1 the teal one
    ULONGLONG fadeTick_ = 0;
    Theme theme_ = Theme::dark();
    Metrics metrics_ = scaledMetrics(96);
    fc::SortSpec sortSpec_{};
    int viewMode_ = 5; // Details
    int groupBy_ = 0;  // None
    int groupDirection_ = 0; // Ascending
    bool showHidden_ = false;
    bool showExtensions_ = true;
    std::vector<std::wstring> menuText_; // labels of the popup now open
    std::array<RECT, kButtonCount> rects_{};
    std::array<bool, kButtonCount> enabled_{true, true, true, true, true, true, true, true, true};
    std::array<int, 2> dividerX_{};
    int hot_ = -1;
    int pressed_ = -1;
    int focused_ = 0;
    bool iconsOnly_ = false;
};

} // namespace fc::ui
