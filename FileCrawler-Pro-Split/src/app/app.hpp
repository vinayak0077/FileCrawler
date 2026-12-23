#pragma once

#include <windows.h>

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "core/file_entry.hpp"
#include "core/file_op.hpp"
#include "core/listing.hpp"
#include "core/op_job.hpp"
#include "core/path.hpp"
#include "core/result.hpp"
#include "core/search_dispatch.hpp"
#include "core/tab.hpp"
#include "core/workspace_state.hpp"
#include "platform/folder_watcher.hpp"
#include "platform/mft_search.hpp"
#include "ui/main_window.hpp"
#include "ui/progress_dialog.hpp"
#include "ui/theme.hpp"

namespace fc::app {

class App {
public:
    App() = default;
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    Result<void> start(HINSTANCE instance, int showCommand, const Path& folder = {});
    int run();
    void navigateTo(Path path);
    void setTheme(const ui::Theme& theme); // applies only; toggleTheme() also saves

private:
    struct RunningOp {
        FileOp op;
        OpJob job;
        bool preview = false;
        size_t serial = 0;
        Collision collision{};
        Path conflictPath;
        Choice answer;
        bool answered = false;
        std::wstring title;
        bool submitted = false;
        size_t skipped = 0;
        size_t load = 0;
        size_t search = 0;
    };

    // Asynchronous. onLoaded / onFailed run on the UI thread, only if the load is still the latest.
    void loadFolder(const Path& path, std::function<void()> onLoaded = {},
                    std::function<void()> onFailed = {});
    void finishLoad(size_t id, LPARAM data);
    void cancelLoad();
    void clearLoadingState();
    void refreshFolder();
    void reloadIfStale();
    void showListing(Tab& tab);
    void watchActiveFolder();
    void unwatchFolder();
    void folderChanged(size_t id, bool gone);
    void handleFolderGone();
    void resumeAfterMinimize();
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                       UINT_PTR id, DWORD_PTR data);
    static void CALLBACK loadingTimer(HWND hwnd, UINT message, UINT_PTR id, DWORD time);
    void goBack();
    void goForward();
    void goUp();
    void openEntry(const FileEntry& entry);
    void showContextMenu(POINT screen, const FileEntry* entry); // null entry = empty space
    void showBinMenu(POINT screen, const FileEntry* entry);     // Recycle Bin view only
    void binCommand(FileOpKind kind, bool all);                 // Restore / Purge; all = whole bin
    void showError(const std::wstring& message, unsigned long win32 = 0);
    std::wstring activeError_;
    std::wstring pendingError_;
    void updateNavigationState();
    void updateCommandState();
    void toggleTheme();

    void newTab(Path path);
    void closeTab(size_t index);
    void selectTab(size_t index);
    void nextTab();
    void rememberPage();
    void applyPage(Tab& tab);
    void initializeDefaults(Tab& tab);
    void captureWorkspace();
    void startWorkspace(const Path& requested, int showCommand);
    WorkspaceState workspace_;
    SortSpec defaultSort_{}, defaultDownloads_{};
    int defaultView_ = -1;
    bool restoreSession_ = false;
    bool captured_ = false;
    void showActiveTab();
    void finishNavigation();
    void refreshTabStrip();

    void copySelection(bool cut);
    void copyAsPath();
    void paste();
    void deleteSelection();
    void permanentDelete();
    void renameSelection();
    void commitRename(const Path& path, const std::wstring& name);
    void newFolder();
    void createItem(int id);
    int draftItem_ = 0;
    void beginCreate(bool directory, const std::wstring& initial, int item = 0);
    void commitCreate(const Path& folder, const std::wstring& name, bool directory);
    void runOperation(FileOp op, const wchar_t* text, bool preview = false, const char* starter = nullptr);
    void finishOperation();
    void undoLast();
    void redoLast();
    void dropFiles(std::vector<Path> paths, DWORD effect, const Path& destination);

    void startSearch(const std::wstring& query, bool committed);
    void addSearchHits(size_t id);
    void endSearch();
    void cancelSearch();
    void stopSearchWorker();
    std::unique_ptr<SearchEngine> makeSearchEngine(const Path& root);
    std::shared_ptr<platform::MftIndexSlot> indexSlot(wchar_t drive);
    void buildIndex();
    void finishIndexBuild(WPARAM count);
    void mapProject(); // runs Project Crawler on the current folder
    void finishProjectMap(LPARAM data);

    ui::MainWindow window_;
    ui::ProgressDialog progress_;
    TabSet tabs_;
    HACCEL accelerators_ = nullptr;
    HACCEL fileAccelerators_ = nullptr; // only translated while the file list has focus
    std::vector<Path> clipboard_;
    bool clipboardIsCut_ = false;
    std::vector<UndoItem> undo_; // last Delete/Rename/Move only; empty = nothing to undo
    FileOpKind undoKind_ = FileOpKind::Move;
    FileOp undoOp_; // destination and newName of the last undoable op
    FileOp redo_;   // what Redo replays; empty sources = nothing to redo
    std::unique_ptr<RunningOp> running_;
    size_t nextSerial_ = 0;
    bool closing_ = false;
    std::thread worker_;
    std::vector<std::wstring> recentQueries_;
    SearchDispatch searches_;
    size_t rendered_ = 0;
    ULONGLONG lastPaint_ = 0;
    std::unique_ptr<Error> indexFailure_;
    std::atomic_bool stopIndex_{false};
    Listing searchResults_;
    size_t searchId_ = 0;
    size_t loadId_ = 0;
    bool navigating_ = false; // a pending load that will change the history
    std::function<void()> onLoaded_;
    std::function<void()> onLoadFailed_;
    bool searchActive_ = false;
    bool isDark_ = true;
    std::map<wchar_t, std::shared_ptr<platform::MftIndexSlot>> indexSlots_;
    std::thread indexWorker_;
    bool indexBuilding_ = false;
    bool mapping_ = false;
    enum class Stale { None, Changed, Gone };
    platform::FolderWatcher watcher_;
    Path watchedPath_;
    size_t watchId_ = 0;
    Stale stale_ = Stale::None; // what happened to the folder while minimized
    bool renameDirty_ = false;  // a refresh was skipped while an in-place edit was open
    Path selectAfterLoad_; // selected once a load shows its folder, then cleared
};

} // namespace fc::app