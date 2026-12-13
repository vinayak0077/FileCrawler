#pragma once

#include <windows.h>

#include <functional>
#include <string>
#include <vector>

#include "core/path.hpp"
#include "core/result.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

class Sidebar {
public:
    Sidebar() = default;
    ~Sidebar();
    Sidebar(const Sidebar&) = delete;
    Sidebar& operator=(const Sidebar&) = delete;

    Result<void> create(HWND parent, HINSTANCE instance);
    void setBounds(const RECT& bounds);
    void setTheme(const Theme& theme);
    void setDpi(int dpi);
    void setCurrentPath(const fc::Path& path); // highlights the matching item
    void refreshDrives();                      // re-enumerates drives
    void setPins(const std::wstring& joined);  // call after create()
    void pin(const fc::Path& path);
    std::function<void(const std::wstring&)> onPinsChanged;
    HWND handle() const { return hwnd_; }

    std::function<void(const fc::Path&)> onNavigate;

private:
    struct Item {
        bool isHeader;
        std::wstring label;
        fc::Path path;
        HICON icon;
        const wchar_t* iconName = nullptr; // IconPack name, so icons can be reloaded when the DPI changes
    };

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void paint(HDC dc, const RECT& clip);
    void buildQuickAccess();
    void appendDrives();
    void destroyIcons(size_t from);
    void reloadIcons();
    void updateFonts();
    void updateSelection();
    RECT rowRect(int index) const;
    int hitTest(int x, int y) const;
    int maxScroll() const;
    void setScroll(int value);
    void ensureVisible(int index);
    void setHot(int index);
    void invalidateItem(int index);
    void moveFocus(int direction);
    void navigateTo(int index);
    bool addPin(const fc::Path& path);
    void rebuildPins();
    void savePins();
    void unpinMenu(LPARAM lParam);

    HWND hwnd_ = nullptr;
    Theme theme_ = Theme::dark();
    int dpi_ = 96;
    Metrics metrics_ = scaledMetrics(96);
    HFONT uiFont_ = nullptr;
    HFONT headerFont_ = nullptr;
    std::vector<Item> items_;
    size_t quickCount_ = 0;
    size_t knownCount_ = 0;
    std::vector<fc::Path> pins_;
    fc::Path currentPath_;
    int selected_ = -1;
    int hot_ = -1;
    int pressed_ = -1;
    int focus_ = -1;
    int scrollY_ = 0;
    bool tracking_ = false;
};

} // namespace fc::ui