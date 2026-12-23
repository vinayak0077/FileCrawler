#pragma once
#include <windows.h>
#include <commctrl.h>
#include "core/op_job.hpp"
#include "ui/theme.hpp"

namespace fc::ui {

// All HWNDs belong to the host. job_ is detached before App releases the worker state.
class TransferPanel {
public:
    ~TransferPanel();
    bool create(HWND host, HWND bar);
    void layout(RECT bar, const Theme& theme);
    void begin(OpJob& job, std::wstring title, bool pausable);
    void finish(std::wstring outcome);
    void toggle();
    void refresh();
    void dismiss();
    bool key(const MSG& msg);
    int reserved() const { return visible_ ? width_ : 0; }
    void paint(HDC dc, RECT area, HFONT font) const;
    Transfers queue;

private:
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    void tick();
    void controls();
    void action();
    void draw(HDC dc);
    HWND host_{}, panel_{}, list_{}, cancel_{}, pause_{}, bar_{};
    HFONT font_{};
    Theme theme_ = Theme::dark();
    OpJob* job_{};
    RECT bounds_{};
    int width_{}, dpi_{};
    bool visible_{}, expanded_{}, pausable_{};
    ULONGLONG start_{};
    std::wstring title_, summary_, item_;
    int percent_ = -1;
};
} // namespace fc::ui
