#pragma once

#include <windows.h>
#include <commctrl.h>

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/file_entry.hpp"
#include "core/listing.hpp"
#include "core/path.hpp"
#include "core/result.hpp"
#include "core/sort.hpp"
#include "core/thumbnail_cache.hpp"
#include "platform/drop_target.hpp"
#include "ui/theme.hpp"
#include "ui/backdrop.hpp"
#include "ui/thumb_worker.hpp"

namespace fc::ui {

// Pending: the rows still belong to the previous folder, so they are read-only.
// Loading: the rows are hidden behind a "Loading..." message.
enum class LoadState { Idle, Pending, Loading };

// Explorer's views, in menu and Ctrl+Shift+1..6 order.
enum class ViewMode { ExtraLarge, Large, Medium, Small, List, Details };

enum class GroupBy { None, Name, Modified, Type, Size };

class FileList {
public:
    void setPerformance(Performance p) {
        if (p.pro) hotRow_ = -1;
        backdrop_.configure(hwnd_,p);
    }
    void syncAnimation() { backdrop_.sync(hwnd_); }
    FileList() = default;
    FileList(const FileList&) = delete;
    FileList& operator=(const FileList&) = delete;

    Result<void> create(HWND parent, HINSTANCE instance);
    HWND handle() const { return hwnd_; }
    void setBounds(const RECT& bounds);
    void setTheme(const Theme& theme);
    void setViewMode(ViewMode mode);
    ViewMode viewMode() const { return mode_; }

    // Hidden items are dropped in setListing(); extensions are hidden in the shown name only.
    // The caller re-lists to apply a change.
    void setShowHidden(bool show) { showHidden_ = show; }
    void setShowExtensions(bool show) { showExtensions_ = show; }

    // Details columns, one bit per id: Name 0, Size 1, Modified 2, Type 3, Created 4, Dimensions 5.
    // Name is always on. Applies at once, no re-list needed. Dimensions is off by default.
    void setColumns(uint32_t mask);
    uint32_t columns() const { return columnMask_; }
    // The user changed the header's column checklist; the caller saves the mask.
    std::function<void(uint32_t)> onColumnsChanged;

    // Group headers are shown in Details only; the choice is kept while another view is active.
    void setGroup(GroupBy by, SortDirection direction);
    GroupBy groupBy() const { return group_; }
    SortDirection groupDirection() const { return groupDirection_; }

    void searchMessage(const wchar_t* message) { emptyMessage_ = message; }
    void setSearchResults(const Listing& listing);
    void setListing(const Listing& listing);
    SortSpec sortSpec() const { return sortSpec_; }
    // Updates the header arrows; rows are sorted by this spec on the next setListing().
    void setSortSpec(SortSpec spec);
    // Sorts the rows now, the same way a header click does.
    void applySort(SortSpec spec);
    int selectedCount() const
    {
        return loadState_ == LoadState::Idle ? static_cast<int>(ListView_GetSelectedCount(hwnd_)) : 0;
    }
    // While not Idle the rows cannot be opened, dragged or dropped on, and report no selection.
    // setListing() returns to Idle.
    void setLoadState(LoadState state);
    LoadState loadState() const { return loadState_; }
    // The user re-sorted (header click or applySort).
    std::function<void(SortSpec)> onSortChanged;

    std::vector<int> selectedIndices() const;
    std::vector<Path> selectedPaths() const;

    const Path& folder() const { return folder_; }
    int topIndex() const;
    std::wstring selectedName() const; // focused selected row, or empty
    // Scrolls to topIndex, then selects and reveals selectedName if it still exists.
    void restoreView(int topIndex, std::wstring_view selectedName);

    // Renames the only selected row in place. False if impossible (the caller falls back to the dialog).
    bool beginRename();
    // A draft lives only in the child edit until Enter. No synthetic file-list rows.
    bool beginCreate(const Path& folder, const std::wstring& initial, bool directory);
    void cancelEdit() { endRename(false, false); }
    std::function<void(const Path&, const std::wstring&, bool)> onCreate;
    std::function<bool()> canEdit;
    std::vector<FileEntry> selectedEntries() const;
    bool isRenaming() const { return edit_ != nullptr; }
    // The edit ended with a changed name. The path is the file's old path.
    std::function<void(const Path&, const std::wstring&)> onRename;
    // An in-place edit has ended (committed, cancelled, or closed because the row vanished).
    std::function<void()> onRenameEnded;

    // The parent forwards WM_NOTIFY here when hwndFrom == handle(). Returns true if handled.
    bool handleNotify(NMHDR* header, LRESULT& result);
    // The parent calls this on WM_FC_THUMB_READY.
    void onThumbnailsReady();

    std::function<void(const FileEntry&)> onActivate;
    std::function<void()> onUp;
    // Files dropped on the list. destination is the folder row under the cursor, or the current folder.
    std::function<void(std::vector<Path>, DWORD effect, const Path& destination)> onDropFiles;
    // A drag that started here has ended. effect is DROPEFFECT_NONE if it was cancelled.
    std::function<void(DWORD effect)> onDragFinished;
    // The only selected entry, or nullptr when none or several are selected. Valid during the call only.
    std::function<void(const FileEntry*)> onSelectionChanged;
    // F3 pressed in the list.
    std::function<void()> onTogglePreview;
    // Middle-click on a folder row. Valid during the call only.
    std::function<void(const FileEntry&)> onOpenInNewTab;
    // Right-click, Shift+F10 or the Menu key. Screen point; nullptr is empty space. Valid during the call only.
    std::function<void(POINT, const FileEntry*)> onContextMenu;
    // Mouse side buttons (XBUTTON1 / XBUTTON2).
    std::function<void()> onBack;
    std::function<void()> onForward;

private:
    Backdrop backdrop_;
    // Only a real WM_PAINT owns a region. Direct hot-item notifications do not.
    HRGN paintRegion_ = nullptr;
    bool redrawSuspended_ = false;
    void drawItem(const NMCUSTOMDRAW& draw);
    void animateFrame();
    bool composing_ = false;
    void paintTileGaps(HDC dc);
    static LRESULT CALLBACK subclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                         UINT_PTR subclassId, DWORD_PTR refData);
    void fillDispInfo(NMLVDISPINFOW& info);
    void sortBy(int column);
    void applyColumns(); // rebuilds the header from columnMask_
    int positionOf(int id) const; // header position of a column id, -1 if hidden
    void showColumnMenu(POINT screen);
    // read=false only looks in the cache. Reads the image header on a miss, never a whole file.
    std::wstring dimensionsText(const FileEntry& entry, bool read);
    void arrange(); // sorts entries_ and rebuilds the group header rows
    void regroup();
    bool isHeader(int row) const
    {
        return hasHeaders_ && row >= 0 && static_cast<size_t>(row) < entries_.size() &&
               entries_[static_cast<size_t>(row)].path.empty(); // no real entry has an empty path
    }
    std::wstring displayName(const FileEntry& entry) const; // entry.name stays the real name
    bool headerAtClient(POINT client) const;
    void deselectHeaders(int from, int to);
    void updateHeaderArrows();
    void activateSelected();
    bool showContextMenu(POINT screen); // false leaves WM_CONTEXTMENU to Windows
    int rowAtClient(POINT client) const;
    void activateAt(POINT client);
    void openInNewTabAt(POINT client);
    void beginDrag(int item);
    HBITMAP dragImage(SIZE& size) const; // 1-3 stacked type icons; the caller hands it to DragSource
    void releaseDropTarget();
    int folderRowAt(POINT screen) const;
    void setDropRow(int row);
    void requestThumbnails(int from, int to);
    void requestVisible();
    void drawThumbnail(const NMCUSTOMDRAW& draw, const RECT& icon); // centered in icon
    void notifySelection();
    int scale(int value) const { return MulDiv(value, dpi_, 96); }
    void drawRow(const NMCUSTOMDRAW& draw);
    void drawTile(const NMCUSTOMDRAW& draw); // one item in the views other than Details
    bool itemCell(int row, RECT& cell) const; // the whole area an item is drawn in
    const wchar_t* emptyMessage_ = L"This folder is empty";
    void drawMessage(HDC dc, const wchar_t* text, bool fill);
    void setHotRow(int row);
    void updateHotRow();
    void invalidateRow(int row);
    bool handleRenameMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result);
    static LRESULT CALLBACK editProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                     UINT_PTR subclassId, DWORD_PTR refData);
    void endRename(bool commit, bool restoreFocus);
    bool beginEdit(int row, const FileEntry& entry);
    void positionEdit();
    bool nameRect(int row, RECT& text) const; // same geometry as drawRow / drawTile
    bool editBox(int row, RECT& box) const;
    bool onNameText(int row, POINT client) const;
    static LRESULT CALLBACK headerProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                       UINT_PTR subclassId, DWORD_PTR refData);
    void paintHeader(HWND header);
    void setHeaderHot(HWND header, int item);

    HWND hwnd_ = nullptr;
    std::vector<FileEntry> entries_;
    SortSpec sortSpec_{};
    GroupBy group_ = GroupBy::None;
    SortDirection groupDirection_ = SortDirection::Asc;
    bool hasHeaders_ = false;
    bool showHidden_ = false;
    bool showExtensions_ = true;
    Path folder_;
    platform::DropTarget* dropTarget_ = nullptr;
    int dropRow_ = -1;
    bool dragging_ = false;
    int thumbSize_ = 0;
    Theme theme_ = Theme::dark();
    int dpi_ = 96;
    HIMAGELIST icons_ = nullptr; // drawn by drawRow; owned here
    ViewMode mode_ = ViewMode::Details;
    HIMAGELIST spacer_ = nullptr;    // sets the Details row height
    HIMAGELIST modeIcons_ = nullptr; // icons for the other views
    HIMAGELIST wideSpacer_ = nullptr; // sets the item size in Small icons and List
    int iconPx_ = 0;
    int nameWidth_ = 0; // Name column width in Details
    static constexpr int kMaxColumns = 6;
    uint32_t columnMask_ = 0x0F; // Name, Size, Modified, Type
    int cols_[kMaxColumns] = {}; // ids of the shown columns, in header order
    int colCount_ = 0;
    int colWidth_[kMaxColumns] = {}; // last width in px per id; 0 = default
    struct Dimensions {
        uint64_t modified; // a changed file is read again
        uint32_t width;    // 0 = not an image we can read
        uint32_t height;
    };
    std::unordered_map<std::wstring, Dimensions> dims_; // bounded by kDimsCacheMax
    HFONT uiFont_ = nullptr;
    HFONT chevronFont_ = nullptr;
    int hotRow_ = -1;
    int headerHot_ = -1;
    int headerPressed_ = -1;
    LoadState loadState_ = LoadState::Idle;
    std::wstring typed_; // type-ahead buffer
    ULONGLONG typedAt_ = 0;
    HWND edit_ = nullptr; // exists only while renaming
    HBRUSH editBrush_ = nullptr;
    int editRow_ = -1;
    int editLine_ = 0;
    int slowRow_ = -1; // row a slow-click may rename
    Path editPath_;
    std::wstring editOld_;
    bool creating_ = false;
    bool editDirectory_ = false;

    ThumbnailCache cache_;       // declared before worker_, so the worker stops first
    int thumbFirst_ = -1;
    ThumbWorker worker_{cache_};
};

} // namespace fc::ui