#pragma once

#include <windows.h>

#include <functional>
#include <string>

#include "core/result.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

class SearchBox {
public:
    SearchBox() = default;
    SearchBox(const SearchBox&) = delete;
    SearchBox& operator=(const SearchBox&) = delete;
    ~SearchBox();

    Result<void> create(HWND parent, HINSTANCE instance);
    HWND handle() const { return hwnd_; }  // the inner EDIT: focus goes here
    void setBounds(const RECT& rect);      // positions the whole pill
    void setTheme(const Theme& theme);
    void setDpi(int dpi);
    std::wstring text() const;
    void clear();
    void stopTimer();
    std::function<void()> onChanged;
    std::function<void(std::wstring)> onLive;

    std::function<void(std::wstring)> onSearch;   // Enter pressed, text not empty
    std::function<void()> onCancel;               // Escape pressed (text is cleared first)

private:
    static LRESULT CALLBACK subclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    static LRESULT CALLBACK frameProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT onFrameMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void applyStyle();
    void layout();
    void paintFrame();
    void paintPlaceholder();
    bool closeVisible() const;
    void setHot(bool hot);

    HWND frame_ = nullptr;  // the pill
    HWND hwnd_ = nullptr;   // borderless EDIT inside the pill
    Theme theme_ = Theme::dark();
    Metrics m_{};
    int dpi_ = 96;
    HFONT font_ = nullptr;
    HFONT iconFont_ = nullptr;
    HBRUSH brush_ = nullptr;
    RECT searchRect_{};
    RECT closeRect_{};
    void changed();
    UINT_PTR timer_ = 0;
    UINT_PTR sequence_ = 0;
    bool composing_ = false;
    bool clearing_ = false;
    bool hot_ = false;
    bool pressed_ = false;
    bool tracking_ = false;
};

}  // namespace fc::ui