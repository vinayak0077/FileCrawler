#pragma once

#include <windows.h>

#include <functional>
#include <string>

#include "core/result.hpp"

namespace fc::ui {

// Modeless popup with a progress bar and a Cancel button. It appears only if the
// operation is still running after a short delay, so quick operations don't flash it.
class ProgressDialog {
public:
    ProgressDialog() = default;
    ~ProgressDialog();
    ProgressDialog(const ProgressDialog&) = delete;
    ProgressDialog& operator=(const ProgressDialog&) = delete;

    Result<void> create(HWND owner, HINSTANCE instance);
    void show(const std::wstring& text);
    void setPercent(unsigned percent);
    void hide();
    HWND handle() const { return hwnd_; }

    std::function<void()> onCancel;

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void requestCancel();

    HWND hwnd_ = nullptr;
    HWND label_ = nullptr;
    HWND bar_ = nullptr;
    HWND cancel_ = nullptr;
};

} // namespace fc::ui
