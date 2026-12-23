#pragma once
#include <windows.h>
#include "ui/ascii_scene.hpp"
#include "ui/theme.hpp"

namespace fc::ui {
class Backdrop {
public:
    static constexpr UINT_PTR timer = 0xF12;
    Backdrop() = default;
    Backdrop(const Backdrop&) = delete;
    Backdrop& operator=(const Backdrop&) = delete;
    ~Backdrop() { release(); }
    static constexpr UINT_PTR fadeTimer = 0xF13;
    void enter(HWND list);
    void advance(HWND list);
    void overlay(HWND list,HDC dc,COLORREF background);
    void configure(HWND list, Performance value);
    void sync(HWND list);
    void tick(HWND list);
    void prepare(HWND list, HDC dc, int dpi, const Theme& theme, int top);
    bool paint(HDC dc, RECT area) const;
    bool active() const { return options_.active(); }
private:
    void release();
    Performance options_;
    double time_ = 0, dx_=0, dy_=0;
    bool motion_=true;
    ULONGLONG fadeStart_=0;
    ULONGLONG last_ = 0;
    HDC buffer_ = nullptr;
    HFONT font_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    int width_=0, height_=0, cell_=0, top_=0;
    COLORREF bg_=0;
    bool dirty_=true;
    std::vector<Glyph> glyphs_;
};
}
