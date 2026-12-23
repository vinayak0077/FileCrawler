#pragma once

#include <windows.h>

#include <functional>
#include <future>

#include "core/result.hpp"
#include "ui/address_bar.hpp"
#include "ui/command_bar.hpp"
#include "ui/file_list.hpp"
#include "ui/icon_button.hpp"
#include "ui/layout.hpp"
#include "ui/notification.hpp"
#include <string>
#include "ui/preview_pane.hpp"
#include "ui/search_box.hpp"
#include "ui/sidebar.hpp"
#include "ui/status_bar.hpp"
#include "ui/tab_strip.hpp"
#include "ui/theme.hpp"

struct IContextMenu2;
struct IContextMenu3;

namespace fc::ui {

// WM_COMMAND ids shared by the toolbar buttons and the accelerators.
inline constexpr int kCommandBack = 101;
inline constexpr int kCommandForward = 102;
inline constexpr int kCommandUp = 103;
inline constexpr int kCommandNewTab = 104;
inline constexpr int kCommandCloseTab = 105;
inline constexpr int kCommandNextTab = 106;
inline constexpr int kCommandCopy = 107;
inline constexpr int kCommandCut = 108;
inline constexpr int kCommandPaste = 109;
inline constexpr int kCommandDelete = 110;
inline constexpr int kCommandRename = 111;
inline constexpr int kCommandNewFolder = 112;
inline constexpr int kCommandCancelSearch = 113;
inline constexpr int kCommandBuildIndex = 114;
inline constexpr int kCommandSettings = 115;
inline constexpr int kCommandCrawlerSettings = 116; // the ProjectCrawler row in Settings > Tools
inline constexpr int kCommandUndo = 117;
inline constexpr int kCommandSidebar = 132;
inline constexpr int kCommandOptionFirst = 130; // shared Settings choices
inline constexpr int kCommandOptionSecond = 131;
// Posted to the main window when the Project Crawler script has finished.
inline constexpr UINT kMapDoneMessage = WM_APP + 0x200;

class MainWindow {
public:
    MainWindow() = default;
    ~MainWindow();

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    Result<void> create(HINSTANCE instance);
    void show(int showCommand);
    const Theme& theme() const { return theme_; }
    void notify(const std::wstring& message);
    void dismissNotification() { notification_.dismiss(); }

    HWND handle() const { return hwnd_; }
    const Layout& layout() const { return layout_; }
    FileList& fileList() { return fileList_; }
    AddressBar& addressBar() { return addressBar_; }
    SearchBox& searchBox() { return searchBox_; }
    TabStrip& tabStrip() { return tabStrip_; }
    PreviewPane& previewPane() { return previewPane_; }
    CommandBar& commandBar() { return commandBar_; }
    Sidebar& sidebar() { return sidebar_; }
    StatusBar& statusBar() { return statusBar_; }

    void setNavigationState(bool canBack, bool canForward, bool canUp);
    void togglePreview();
    bool previewVisible() const { return previewVisible_; }
    void setSidebarCompact(bool compact);
    bool sidebarCompact() const { return compact_; }
    std::function<void(bool)> onSidebarModeChanged;
    // The settings page takes the place of the file list and preview pane.
    void setSettingsVisible(bool visible);
    bool settingsVisible() const { return settingsVisible_; }
    void setPerformance(Performance p);
    std::function<void(const Performance&)> onPerformanceChanged;
    bool paneKey(MSG& msg);
    void refreshPane();
    void paneOptions(bool hidden, bool extensions);
    std::function<void(const Path&)> onPanePaste;
    void showTools(); // opens Settings on its Tools section
    void applyWindowChrome(const Theme& theme);
    // ProjectCrawler option: also save the map in the mapped folder, not only copy it.
    void setCrawlerKeepsFile(bool keep) { crawlerKeepsFile_ = keep; }
    bool crawlerKeepsFile() const { return crawlerKeepsFile_; }
    // Set only while the shell's "more options" menu is open, so its menu messages reach it.
    void setShellMenu(IContextMenu2* menu2, IContextMenu3* menu3) { shellMenu2_ = menu2; shellMenu3_ = menu3; }

    std::function<void(int)> onCommand;
    std::function<void(bool)> onCrawlerKeepsFileChanged;
    // The file list selection changed (MainWindow owns FileList::onSelectionChanged for the preview).
    std::function<void()> onSelectionChanged;
    // WM_FC_JOB_DONE, WM_FC_PROGRESS and WM_FC_SEARCH_HITS posted by worker threads.
    std::function<void(UINT, WPARAM, LPARAM)> onJobMessage;

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void updateLayout();
    void styleSettingsButton();
    void showCrawlerPage(bool open);
    void paintSettings(HDC dc, const RECT& page) const;
    void drawToolButton(const DRAWITEMSTRUCT& item) const;
    void drawSettingsOption(const DRAWITEMSTRUCT& item) const;
    void updateFont();
    void applyDpi();
    void paintBackground(HDC dc);
    bool forwardShellMenu(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result) const;

    HWND hwnd_ = nullptr;
    IconButton sidebarButton_;
    bool compact_ = true;
    IconButton backButton_;
    IconButton forwardButton_;
    IconButton upButton_;
    IconButton settingsButton_; // fixed at the bottom of the sidebar
    RECT settingsStrip_{};
    HFONT font_ = nullptr;
    IContextMenu2* shellMenu2_ = nullptr; // not owned
    IContextMenu3* shellMenu3_ = nullptr; // not owned
    Theme theme_ = Theme::dark();
    Layout layout_{};
    bool previewVisible_ = false;
    bool settingsVisible_ = false;
    static constexpr int perfId = 7100;
    enum Control { PerformanceLink, Pro, Split, Glass, Fluid, Depth, Animate, Background, Fps, Pause,
                   Opacity, Speed, Size, ControlCount };
    HWND perf_[ControlCount]{};
    Performance performance_;
    bool acrylic_=false;
    bool performancePage_ = false;
    void refreshPerformance();
    void changePerformance(int control);
    void layoutPerformance(int dpi, LONG left, LONG right, LONG top, LONG bottom);
    void drawPerformance(const DRAWITEMSTRUCT& item) const;
    LRESULT drawSlider(const NMCUSTOMDRAW& draw) const;
    static constexpr int paneUpId=7200, paneRefreshId=7201, paneTimer=7202;
    FileList rightList_;
    AddressBar rightAddress_;
    IconButton paneUp_, paneRefresh_;
    bool paneCreated_=false, paneVisible_=false, paneFailed_=false;
    bool paneHidden_=false, paneExtensions_=true, reloadPane_=false;
    RECT paneRect_{};
    std::future<Result<Listing>> paneRead_;
    void openPaneFolder(Path path);
    void finishPaneRead();
    void layoutPane(RECT& list,int dpi);
    void paneCommand(int id);
    void stylePane();
    bool crawlerPage_ = false; // Settings > ProjectCrawler instead of the Tools list
    HWND toolButton_ = nullptr; // "ProjectCrawler" on the Tools list, "Back" on its page
    HWND firstOption_ = nullptr;
    HWND secondOption_ = nullptr;
    bool crawlerKeepsFile_ = false;
    TabStrip tabStrip_;
    AddressBar addressBar_;
    SearchBox searchBox_;
    FileList fileList_;
    PreviewPane previewPane_;
    CommandBar commandBar_;
    Sidebar sidebar_;
    StatusBar statusBar_;
    Notification notification_;
};

} // namespace fc::ui