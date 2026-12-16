#pragma once

#include <windows.h>

#include "core/file_entry.hpp"
#include "core/path.hpp"
#include "core/result.hpp"

struct IPreviewHandler;

namespace fc::ui {

class PreviewPane {
public:
    PreviewPane() = default;
    ~PreviewPane();

    PreviewPane(const PreviewPane&) = delete;
    PreviewPane& operator=(const PreviewPane&) = delete;

    Result<void> create(HWND parent, HINSTANCE instance);
    HWND handle() const { return hwnd_; }
    void setBounds(const RECT& bounds);
    void setVisible(bool visible);
    // The entry is copied. nullptr clears the pane.
    void setSelection(const FileEntry* entry);

private:
    enum class Mode { Empty, Image, Text, Info, Handler };

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    void refresh();
    bool loadImage(const Path& path);
    bool loadText(const Path& path);
    bool loadHandler();
    void unloadHandler();
    void onSettled();
    void releaseBitmap();
    void paint();

    HWND hwnd_ = nullptr;
    HWND edit_ = nullptr;
    HWND host_ = nullptr;  // child window that hosts the preview handler
    IPreviewHandler* handler_ = nullptr; // alive only while a handler preview is shown
    HFONT font_ = nullptr; // owned by the main window
    HBITMAP bitmap_ = nullptr;
    int bitmapWidth_ = 0;
    int bitmapHeight_ = 0;
    FileEntry entry_;
    bool hasEntry_ = false;
    bool visible_ = false;
    Mode mode_ = Mode::Empty;
};

} // namespace fc::ui
