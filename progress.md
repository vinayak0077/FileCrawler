# FileCrawler Progress

Last updated: 2026-12-11

## Status

| Step | Part | Status |
|------|------|--------|
| 1 | 1A Project skeleton and CMake | Done |
| 1 | 1B Result and Error types | Done |
| 1 | 1C Logging | Done |
| 1 | 1D Test runner | Done |
| 2 | 2A DPI awareness and main window | Done |
| 2 | 2B Layout and resize | Done |
| 3 | 3A Core data types and sorting | Done |
| 3 | 3B DirectoryReader | Done |
| 3 | 3C Reader tests | Done |
| 4 | 4A FileList control shell | Done |
| 4 | 4B Sorting from column headers | Done |
| 4 | 4C Selection and keyboard basics | Done |
| 5 | 5A Navigator and history | Delivered, not yet verified |
| 5 | 5B Address bar | Delivered, not yet verified |
| 5 | 5C Wire navigation into the window | Delivered, not yet verified |
| 6 | 6A Tab state | Done |
| 6 | 6B TabStrip UI | Done |
| 6 | 6C Tabs wired into App | Done |
| 7 | 7A FileOp model and OpJob | Delivered, not yet verified |
| 7 | 7B IFileOperation executor | Delivered, not yet verified |
| 7 | 7C Progress and cancel | Delivered, not yet verified |
| 7 | 7D Operation dialog and wiring | Delivered, not yet verified |
| 8 | 8A OLE DragSource | Delivered, not yet verified |
| 8 | 8B DropTarget on the file list | Delivered, not yet verified |
| 8 | 8C Drag within list and to tabs | Delivered, not yet verified |
| 8 | 8D Drop onto TabStrip | Delivered, not yet verified |
| 9 | 9A SearchEngine and WalkSearch | Delivered, not yet verified |

## Pending

- **13B (measurements):** `docs/benchmarks.md` is a template. Specs, SSD and Windows 11 are filled in, plus bench rows (100k listing 55.2 ms warm, harness working set 6.1 MB). Still needed: FileCrawler cold start and 5-tab idle memory, all Explorer timings, search timings, an admin run for the MFT row. Do this after the full build compiles.

## File layout

```
FileCrawler/
├── CMakeLists.txt
├── context.md
├── progress.md
├── src/
│   ├── app/
│   │   ├── main.cpp            wWinMain: DPI, common controls, OLE, App
│   │   └── app.hpp / app.cpp   fc::app::App: tabs, navigation, file ops, drops, accelerators, message loop
│   ├── core/
│   │   ├── error.hpp           ErrorCode, Error
│   │   ├── result.hpp          Result<T>, Result<void>, Ok, Fail
│   │   ├── log.hpp / log.cpp   Log::info/warn/error
│   │   ├── path.hpp            using Path = std::wstring
│   │   ├── file_entry.hpp      FileEntry
│   │   ├── listing.hpp         Listing
│   │   ├── sort.hpp / sort.cpp SortColumn, SortDirection, SortSpec, sortEntries
│   │   ├── navigator.hpp / .cpp Navigator
│   │   ├── tab.hpp / tab.cpp   Tab, TabSet
│   │   ├── file_op.hpp         FileOpKind, FileOp
│   │   ├── op_job.hpp          OpJob
│   │   └── search.hpp          SearchEngine
│   ├── platform/
│   │   ├── directory_reader.hpp / .cpp   DirectoryReader::read
│   │   ├── messages.hpp                  WM_FC_JOB_DONE, WM_FC_PROGRESS
│   │   ├── file_ops.hpp / .cpp           FileOps::run (IFileOperation)
│   │   ├── op_progress_sink.hpp          OpProgressSink (progress + cancel)
│   │   ├── drag_source.hpp / .cpp        DragSource (IDropSource + IDataObject)
│   │   ├── drop_target.hpp / .cpp        DropTarget (IDropTarget)
│   │   └── walk_search.hpp / .cpp        WalkSearch (SearchEngine)
│   └── ui/
│       ├── layout.hpp          Layout, computeLayout
│       ├── main_window.hpp / .cpp  MainWindow
│       ├── file_list.hpp / .cpp    FileList (virtual ListView, drag and drop)
│       ├── address_bar.hpp / .cpp  AddressBar
│       ├── tab_strip.hpp / .cpp    TabStrip (owner-draw, drop target)
│       ├── progress_dialog.hpp / .cpp  ProgressDialog (modeless)
│       └── input_dialog.hpp / .cpp     promptForText (modal)
└── tests/
    ├── assert.hpp              FC_CHECK, FC_TEST
    ├── test_main.cpp
    ├── result_test.cpp
    ├── layout_test.cpp
    ├── sort_test.cpp
    ├── directory_reader_test.cpp
    ├── navigator_test.cpp
    ├── tabset_test.cpp
    └── file_op_test.cpp
```

## Public interfaces

```cpp
namespace fc {
enum class ErrorCode { Ok, NotFound, AccessDenied, IoError, Cancelled, InvalidArgument, Unsupported };
struct Error { ErrorCode code; std::wstring message; unsigned long win32 = 0; };

template <typename T> class Result;   // ok(), value(), error(); Result<void> specialization
Result<std::remove_cvref_t<T>> Ok(T&& value);
Result<void> Ok();
Error Fail(ErrorCode code, std::wstring message, unsigned long win32 = 0);

class Log { static void info/warn/error(std::wstring_view); };   // %TEMP%\FileCrawler.log + debugger

using Path = std::wstring;
struct FileEntry { std::wstring name, path; uint64_t size, modified; uint32_t attributes; bool isDirectory; };
struct Listing { Path folder; std::vector<FileEntry> entries; };

enum class SortColumn { Name, Size, Modified, Type };
enum class SortDirection { Asc, Desc };
struct SortSpec { SortColumn column; SortDirection direction; };
void sortEntries(std::vector<FileEntry>&, SortSpec);   // folders first, case-insensitive

class Navigator {
    void visit(Path); bool canBack() const; bool canForward() const;
    Path back(); Path forward(); Path current() const;
    static std::optional<Path> parent(const Path&);
};

struct Tab { Navigator navigator; Listing listing; SortSpec sort; std::wstring title; uint64_t id;
             Path currentPath() const; void setTitleFromPath(); };
class TabSet {
    Tab& add(Path);                       // appends, visits path, becomes active
    void close(size_t);                   // ignored if out of range or last tab
    Tab& active(); Tab& at(size_t); void setActive(size_t);
    size_t activeIndex() const; size_t count() const;
};

enum class FileOpKind { Copy, Move, Delete, Rename, NewFolder };
struct FileOp { FileOpKind kind; std::vector<Path> sources; Path destination;
                std::wstring newName; bool toRecycleBin = true; };
struct OpJob { std::atomic<bool> cancel; std::atomic<uint32_t> percent; Result<void> result; };

inline constexpr UINT WM_FC_JOB_DONE = WM_APP + 1;   // platform/messages.hpp, no payload
inline constexpr UINT WM_FC_PROGRESS = WM_APP + 2;   // wParam = percent

class SearchEngine {   // core/search.hpp
    virtual void search(Path root, std::wstring query, std::function<void(const FileEntry&)> onHit) = 0;
    virtual void cancel() = 0;
};
}

namespace fc::platform {
class WalkSearch : public SearchEngine {};   // blocking, worker thread; single use per search; skips reparse points
class DirectoryReader { static Result<Listing> read(const Path& folder); };
class FileOps { static void run(const FileOp&, OpJob&, HWND owner); };   // blocking, worker thread, sets job.result
class DragSource { static DWORD startDrag(const std::vector<Path>&); };  // returns effect performed
class DropTarget {
    static DropTarget* create();                         // refcount 1, caller Releases
    Result<void> attach(HWND); void detach(); void setDefaultEffect(DWORD);
    std::function<bool(POINT)> onOver;                   // screen point; false refuses the drop
    std::function<void()> onLeave;
    std::function<void(std::vector<Path>, DWORD effect, POINT screen)> onDrop;
};
}

namespace fc::ui {
struct Layout { RECT tabStripRect, addressBarRect, previewRect, listRect; };
Layout computeLayout(RECT client, bool previewVisible, int dpi);

inline constexpr int kCommandBack = 101, kCommandForward = 102, kCommandUp = 103,
    kCommandNewTab = 104, kCommandCloseTab = 105, kCommandNextTab = 106,
    kCommandCopy = 107, kCommandCut = 108, kCommandPaste = 109,
    kCommandDelete = 110, kCommandRename = 111, kCommandNewFolder = 112;

class MainWindow {
    Result<void> create(HINSTANCE); void show(int); HWND handle() const;
    FileList& fileList(); AddressBar& addressBar(); TabStrip& tabStrip();
    void setNavigationState(bool canBack, bool canForward, bool canUp);
    std::function<void(int)> onCommand;
    std::function<void(UINT, WPARAM, LPARAM)> onJobMessage;   // WM_FC_JOB_DONE, WM_FC_PROGRESS
};

class FileList {
    Result<void> create(HWND parent, HINSTANCE); HWND handle() const; void setBounds(const RECT&);
    void setListing(const Listing&); SortSpec sortSpec() const;
    void setSortSpec(SortSpec);           // header arrows now; rows re-sort on next setListing
    std::vector<int> selectedIndices() const; std::vector<Path> selectedPaths() const;
    bool handleNotify(NMHDR*, LRESULT&);
    std::function<void(const FileEntry&)> onActivate; std::function<void()> onUp;
    std::function<void(std::vector<Path>, DWORD effect, const Path& destination)> onDropFiles;
    std::function<void(DWORD effect)> onDragFinished;
};

class AddressBar {
    Result<void> create(HWND parent, HINSTANCE); HWND handle() const; void setBounds(const RECT&);
    void setPath(const Path&);
    std::function<void(Path)> onNavigate; std::function<void(std::wstring)> onError;
};

class TabStrip {
    Result<void> create(HWND parent, HINSTANCE); HWND handle() const; void setBounds(const RECT&);
    void setTabs(const std::vector<std::wstring>& titles, size_t active);
    std::function<void(size_t)> onSelect, onClose; std::function<void()> onNew;
    std::function<void(size_t, std::vector<Path>, DWORD)> onDropOnTab;
};

class ProgressDialog {
    Result<void> create(HWND owner, HINSTANCE); void show(const std::wstring&);
    void setPercent(unsigned); void hide(); std::function<void()> onCancel;
};

std::optional<std::wstring> promptForText(HWND owner, const wchar_t* title, const wchar_t* label,
                                          const std::wstring& initial);
}

namespace fc::app {
class App { Result<void> start(HINSTANCE, int); int run(); void navigateTo(Path); };
}
```

## Known shortcuts and deviations

- **Folder reads run on the UI thread.** `App::loadFolder` and the `AddressBar` existence check call the disk directly. File operations already run on a worker; folder reads still need the same treatment.
- **File data is stored more than once.** `FileList` and each `Tab` hold their own copy of the entries, which conflicts with the spec rule "store file data once". Revisit with shared listings.
- **Other tabs show stale listings after an operation.** Only the active tab reloads when an operation or drag finishes.
- **Case-insensitive sort folds ASCII only** (`towlower` in the C locale).
- **Sorting clears the selection.** Keep it by path if needed.
- **Address bar errors use a message box**, because no status area exists yet.
- **Ownership:** `MainWindow` owns `FileList`, `AddressBar`, `TabStrip` and the Back, Forward and Up buttons. `App` owns `MainWindow`, `ProgressDialog`, `TabSet`, the clipboard list and the worker thread.
- **Type column** shows the extension (`TXT File`), not the shell type name.
- **No long-path (`\\?\`) support** in `DirectoryReader` yet.
- **`TabSet::add` makes the new tab active.** Also added `TabSet::at` and `activeIndex`.
- **`App.hpp` was rebuilt from usage** in Part 6C, because the original was never pasted. Compare with your old copy if anything else lived in it.
- **`FileOps::run` returns void** and writes `job.result`. `WM_FC_JOB_DONE` carries no payload (the plan said a heap result in `lParam`); `App` reads `OpJob::result` after joining the worker.
- **`FOF_SILENT` is set**, so only our `ProgressDialog` shows. Conflict prompts still come from the shell. The dialog appears only if the operation runs longer than 300 ms.
- **Cancel granularity.** `OpProgressSink` returns `E_ABORT` from the Pre* hooks and `UpdateProgress`. Whether that stops one very large file mid-copy is unverified (Part 7C acceptance).
- **One operation at a time.** A paste, delete or drop while one runs is silently ignored.
- **Delete always uses the Recycle Bin.** No Shift+Delete for permanent delete yet.
- **File-op keys only work with the file list focused.** Ctrl+C, Ctrl+X, Ctrl+V, Delete, F2 and Ctrl+Shift+N use a second accelerator table so the address bar keeps its own editing keys.
- **`src/ui/input_dialog.*` and `src/platform/messages.hpp` were added** beyond the plan, for the F2 and new-folder prompts and the shared message ids.
- **`DropTarget` differs from the plan:** `onDrop` has a third `POINT` argument, `onOver` returns bool, and `setDefaultEffect` exists. Internal drags onto a folder row default to Move; all other drops default to Copy; Shift forces Move and Ctrl forces Copy.
- **Drops report Copy back to the source** even when we move the files ourselves, so a source such as Explorer never deletes the originals.
- **No auto-scroll while dragging** near the list edge.
- **Dropping onto the folder the files already live in** starts a copy and relies on the shell's conflict prompt.
- **Drag and drop needs `OleInitialize`** in `main.cpp`. If registration fails, a warning goes to the log and the list or tab strip runs without drop support.
- **`LVIS_DROPHILITED` on the virtual list** (folder-row highlight during a drag) is unverified.

## Build and test

Requires Build Tools for Visual Studio 2022 (Desktop development with C++) and CMake 3.25+.

```
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release
build\Release\FileCrawlerTests.exe   # per-test PASS/FAIL lines
build\Release\FileCrawler.exe
```

New files in `src/core`, `src/platform`, `src/ui` and `tests` are picked up automatically by the build; re-run `cmake -B build` after adding any. A new file in `src/app` has to be added to `CMakeLists.txt` by hand.

## Next

- Verify Step 5: browse `C:\` folder by folder; Back, Forward and Up work via the buttons and Alt+Left, Alt+Right and Alt+Up; Backspace goes up; Enter on a `.txt` file opens Notepad; a bad path in the address bar shows an error.
- Verify Step 7: copy, cut, paste, delete (lands in the Recycle Bin), rename and new folder all refresh the list; copy a 500 MB file and watch the percent rise, then cancel it.
- Verify Step 8: drag a file to the desktop (copies); drag from Explorer into the list (copies); drag onto a folder row (moves); drag onto another tab (copies into that tab's folder).
- Then Step 9.
