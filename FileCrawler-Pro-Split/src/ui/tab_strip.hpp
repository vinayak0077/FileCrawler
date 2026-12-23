#pragma once

#include <windows.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "core/path.hpp"
#include "core/result.hpp"
#include "platform/drop_target.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

class TabStrip {
public:
    Result<void> create(HWND parent, HINSTANCE instance);
    HWND handle() const { return hwnd_; }
    void setBounds(const RECT& bounds);
    void setTabs(const std::vector<std::wstring>& titles, size_t active);
    void setTheme(const Theme& theme);

    std::function<void(size_t)> onSelect;
    std::function<void(size_t)> onClose;
    std::function<void()> onNew;
    std::function<void(size_t index, std::vector<Path> paths, DWORD effect)> onDropOnTab;
    std::function<void(size_t from, size_t to)> onMove;
    std::function<void(size_t index)> onTearOff;

private:
    enum class HitKind { None, Tab, Close, New };
    struct Hit {
        HitKind kind = HitKind::None;
        size_t index = 0;
        bool operator==(const Hit&) const = default;
    };

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT onMessage(UINT msg, WPARAM wp, LPARAM lp);

    int dpi() const;
    int scale(int value) const;
    int tabWidth(const RECT& client) const;
    RECT tabRect(size_t index, const RECT& client) const;
    RECT closeRect(size_t index, const RECT& client) const;
    RECT newRect(const RECT& client) const;
    Hit hitTest(POINT pt) const;
    void invalidateHit(const Hit& hit);
    void setHot(const Hit& hit);
    void refreshHot();
    void onKey(WPARAM key);
    void ensureFonts();
    void releaseFonts();
    void paint();
    void paintTab(HDC dc, size_t index, const RECT& client);
    void paintNewButton(HDC dc, const RECT& client);
    size_t tabAtScreenPoint(POINT screen) const;
    void setDropTab(size_t index);
    void releaseDropTarget();
    void updateDrag(POINT pt);
    void paintInsertion(HDC dc, const RECT& client);

    static constexpr size_t kNoTab = static_cast<size_t>(-1);

    HWND hwnd_ = nullptr;
    Theme theme_ = Theme::light();
    std::vector<std::wstring> titles_;
    size_t active_ = 0;
    size_t dropTab_ = kNoTab;
    size_t focus_ = 0;  // titles_.size() means the new-tab button
    Hit hot_;
    Hit pressed_;
    POINT downPt_{};
    bool dragging_ = false;
    bool outside_ = false;          // dragged far above or below the strip
    size_t insert_ = kNoTab;        // slot the dragged tab would land in
    HFONT uiFont_ = nullptr;
    HFONT iconFont_ = nullptr;
    int fontDpi_ = 0;
    platform::DropTarget* dropTarget_ = nullptr;
};

}  // namespace fc::ui
