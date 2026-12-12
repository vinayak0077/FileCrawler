# FileCrawler: Master Plan

A lightweight Windows file manager written in C++20 using the Win32 API.
This document is the single source of truth across sessions. Paste the **Session Header** and the **Progress** section into the start of every new Claude chat.

---

## How to Use This Plan (Free Plan Rules)

1. **One Part per chat.** Start a new chat for each Part. Long chats hit the free-plan length limit and Claude loses earlier details.
2. **Start every chat with the Session Header** (below) followed by the current **Progress** block. This keeps names, folders, and decisions consistent.
3. **Each prompt asks for at most ~250 lines of code across at most 3 files.** This keeps each reply within the free-plan output limit. If Claude is cut off, reply with `continue from file N` rather than restarting.
4. **Build and test locally after every Part.** Paste any compiler errors back into the same chat before moving on.
5. **At the end of each session**, paste the last line of the prompt below ("Update the progress block") so Claude gives you the new Progress block to save here.
6. **Never skip a Part.** Later Parts depend on the types and names defined earlier.

---

## Session Header (paste at the top of every new chat)

```
PROJECT: FileCrawler, a lightweight Windows file manager.
LANGUAGE: C++20. Compiler: MSVC (Visual Studio 2022 Build Tools). Build: CMake 3.25+.
PLATFORM: Win32 + COM only. No Qt, no .NET, no Electron.
THIRD PARTY: none unless a Part explicitly allows it.
Use only the Terminology and Conventions in the plan. Do not invent new names for existing things.
If a file is needed from an earlier Part, I will paste it.
Keep each reply under ~250 lines of code across at most 3 files. Write complete files, not snippets.

SPECS
- C++20, MSVC, CMake. Win32 and COM only. No third-party libraries.
- Core code: no exceptions, no windows.h, returns fc::Result<T>.
- Speed rules:
  - Never create one UI object per file. Use the virtual ListView (LVS_OWNERDATA).
  - Anything that touches disk runs on a worker thread, never on the UI thread.
  - UI thread never waits on I/O. Target: no UI pause over 16 ms.
  - Thumbnails and sizes are lazy and cached.
  - Avoid per-row heap allocations in list callbacks.
- Memory rules:
  - Store file data once. Views reference indices, not copies.
  - Release cached data when it's no longer needed.
- Thread rules:
  - Only the UI thread touches controls. Workers post messages (WM_FC_JOB_DONE, WM_FC_PROGRESS).
- Naming and layout: follow the Conventions in the plan exactly.
- Done means: it compiles in Release with no warnings at /W4, the Part's acceptance check passes, and the output is listed in interfaces.md.
```

---

## Terminology (the shared vocabulary)

Use these exact names in every prompt and every file.

| Term | Meaning |
|---|---|
| **FileCrawler** | The application as a whole. |
| **fc** | C++ namespace for all project code. |
| **Core layer** (`src/core/`) | Pure logic with no Win32 UI calls. Listing, sorting, search, settings model. |
| **Platform layer** (`src/platform/`) | Thin wrappers around Win32, COM, and shell calls. The only layer allowed to call raw Win32 for files, the registry, or the MFT. |
| **UI layer** (`src/ui/`) | Windows, controls, the ListView, the tab strip, the address bar, menus, and dialogs. |
| **App layer** (`src/app/`) | `WinMain`, startup, wiring the layers together. |
| **Result<T>** | Our error type (`fc::Result<T>`). Holds either a value or an `Error`. Core code does not throw exceptions. |
| **Error** | Struct with `code` (enum `ErrorCode`), `message` (`std::wstring`), and `win32` (`DWORD`, optional). |
| **Path** | `std::wstring` with a full absolute path. Always wide (UTF-16). Use `fc::Path` alias for it. |
| **FileEntry** | One item in a folder: `name`, `path`, `size` (`uint64_t`), `modified` (`uint64_t` FILETIME), `attributes` (`DWORD`), `isDirectory` (`bool`). |
| **Listing** | The result of reading one folder: `std::vector<FileEntry>` plus the folder `Path`. |
| **DirectoryReader** | Platform component that enumerates a folder into a `Listing`. |
| **SortSpec** | Which column to sort by (`SortColumn`), direction (`SortDirection`), and whether folders are grouped first (`foldersFirst`, default true). |
| **DefaultSort** | The `SortSpec` a folder opens with before the user clicks a header. Downloads: Modified, newest first, folders not grouped. Every other folder: Name ascending, folders first. Returned by `defaultSortFor`. |
| **FileList** | The UI control that shows a `Listing`. A native `SysListView32` in **virtual mode** (`LVS_OWNERDATA`), so it only asks for rows it displays. |
| **Tab** | One browsing context: its current `Path`, `Listing`, back/forward history, and `SortSpec`. |
| **TabStrip** | The UI row of tabs above the file list. |
| **Navigator** | Core component that owns a Tab's history and handles back, forward, and up. |
| **AddressBar** | The editable path field. |
| **FileOp** | A single file operation request: `Copy`, `Move`, `Delete`, `Rename`, `NewFolder`. |
| **OpJob** | A running FileOp. Has progress, a cancel flag, and a final status. |
| **Job** | Any background task (listing, search, thumbnail, size calculation). Runs on a worker thread and reports back to the UI thread by posting a message. |
| **WM_FC_JOB_DONE** | Custom window message (`WM_APP + 1`). Sent from a worker to the UI thread when a Job finishes. `lParam` points to a heap-allocated result. |
| **WM_FC_PROGRESS** | Custom window message (`WM_APP + 2`) for progress updates. |
| **DragSource** | Implements `IDropSource` and `IDataObject` (`CF_HDROP`) for dragging files out. |
| **DropTarget** | Implements `IDropTarget` for dropping files in. Registered on the FileList and the TabStrip. |
| **SearchEngine** | Core component that finds files by name within a root `Path`. Has a `Cancel()` method. |
| **WalkSearch** | Fallback search: recursive directory walk. Works on any drive. |
| **MftIndex** | In-memory list of every file on an NTFS volume, built from the Master File Table. Needs admin rights. |
| **UsnReader** | Platform component that reads the MFT with `FSCTL_ENUM_USN_DATA` to build an `MftIndex`. |
| **ThumbnailCache** | In-memory and on-disk cache of thumbnail bitmaps, keyed by path and last-modified time. |
| **ThumbnailJob** | Background Job that produces one thumbnail via `IShellItemImageFactory`. |
| **PreviewPane** | Right-side panel showing an image or the first lines of a text file. |
| **ViewerWindow** | The built-in viewer: one reusable top-level window that shows an image, video, PDF, or text file full size and steps through the folder with the arrow keys. |
| **ViewerKind** | Core enum `Image`, `Video`, `Pdf`, `Text`, `Other`. Chosen from the file extension by `viewerKindFor`. |
| **IViewerView** | Small interface each viewer page implements (`ImageView`, `VideoView`, `PdfView`, `TextView`). `ViewerWindow` hosts one at a time. |
| **Settings** | Key/value store in `%APPDATA%\FileCrawler\settings.ini`. UTF-8 on disk, UTF-16 in memory. |
| **SettingDef** | One entry in the table of every setting: key, type, default, label, page. The Settings file, the SettingsWindow, and the app all read this one table. |
| **SettingsWindow** | The window where the user changes settings. Opens with Ctrl+, now and from a Settings button later. |
| **Theme** | Colors used by the UI: `Light` or `Dark`. |
| **Benchmark** | A timed test. Results go into `docs/benchmarks.md`. |

### Naming Conventions

- **Types:** `PascalCase` (`FileEntry`, `DirectoryReader`).
- **Functions and methods:** `camelCase` (`readDirectory`, `setSortSpec`).
- **Member variables:** `camelCase_` with trailing underscore (`entries_`, `cancelFlag_`).
- **Constants and enum values:** `kPascalCase` for constants (`kMaxPathLength`). Enum class values use `PascalCase` (`ErrorCode::NotFound`).
- **Files:** `snake_case.hpp` and `snake_case.cpp`, one class per file pair where practical.
- **Include guards:** `#pragma once`.
- **Strings:** `std::wstring` in code. UTF-8 only at file I/O boundaries for settings.
- **Headers:** `#include <windows.h>` only in `src/platform/` and `src/ui/`. Core headers must not include `windows.h`.
- **Unicode:** Build with `UNICODE` and `_UNICODE` defined. Use the `W` function variants.
- **Errors:** Return `fc::Result<T>`. Do not throw from core code.
- **Threads:** Workers never touch UI controls. They post `WM_FC_JOB_DONE` or `WM_FC_PROGRESS` with `PostMessageW`.

### Folder Layout (target)

```
FileCrawler/
  CMakeLists.txt
  src/
    core/        (Result, Error, Path, FileEntry, Listing, SortSpec, Navigator, Tab, Settings model, SettingDef, ViewerKind)
    platform/    (DirectoryReader, FileOps, DragSource, DropTarget, UsnReader, ThumbnailJob, Registry)
    ui/          (MainWindow, FileList, TabStrip, AddressBar, PreviewPane, ViewerWindow, SettingsWindow, Dialogs, Theme)
    app/         (main.cpp, App)
  tests/         (core unit tests, a simple test runner, no framework)
  docs/          (benchmarks.md, notes)
```

---

## Technical Decisions (locked)

| Decision | Choice | Reason |
|---|---|---|
| Language | C++20 | Mature Win32/COM support, low overhead. |
| Compiler | MSVC 2022 | Best Win32 and COM integration. |
| Build | CMake | Simple project file, works with VS. |
| UI | Native Win32 controls | Smallest footprint. No webview. |
| List control | `SysListView32` with `LVS_OWNERDATA` | Virtualized by the OS. Cheap for 100k+ rows. |
| Directory reading | `FindFirstFileExW`, `FIND_FIRST_EX_LARGE_FETCH` | Fastest standard enumeration. |
| File operations | `IFileOperation` | Gives progress, cancel, undo through the Recycle Bin, and conflict dialogs. |
| Drag and drop | OLE (`SHDoDragDrop`, `RegisterDragDrop`) | Works with Explorer and other apps. |
| Thumbnails | `IShellItemImageFactory` | Uses the system's own handlers. Done in background. |
| Fast search | NTFS MFT via `FSCTL_ENUM_USN_DATA` | Near-instant filename search. Needs admin. |
| Fallback search | Recursive walk on a worker thread | Works for any drive or non-NTFS folders. |
| Settings format | INI, UTF-8 | Human-readable, zero dependencies. |
| Tests | Plain executable with a tiny assert macro | No framework to install. |
| Default sort | Downloads: Modified, newest first, folders not grouped. All other folders: Name ascending, folders first. | Chosen by the project owner. Applies to the Downloads folder itself (see Open Decisions). |
| Viewer: images | WIC (`IWICImagingFactory`) | Built into Windows. Already used by the PreviewPane. |
| Viewer: video | Media Foundation `IMFMediaEngine` | Built into Windows, no codecs bundled. Plays only what this machine has codecs for. |
| Viewer: PDF | `Windows.Data.Pdf` through C++/WinRT headers from the Windows SDK | PROPOSED, not locked. Needs the owner's OK (see Open Decisions). |
| Viewer: text | Read-only `EDIT` control | No new dependency. Shows the first part of large files. |

Rust was considered and not chosen. Do not suggest switching languages mid-project.

---

## Benchmark Targets (to validate at the end)

- Cold start to first window: under 150 ms on a typical SSD machine (compare with Explorer).
- Listing a 100,000-file folder to first paint: under 300 ms.
- Idle memory with 5 tabs open: under 40 MB (target 10x less than Explorer with extensions loaded).
- Filename search across a 1 million-file NTFS volume (MFT): under 200 ms per query after index is built.
- Binary size (stripped, Release): under 5 MB.

Record actual numbers in `docs/benchmarks.md` (Step 13). Do not claim "100x" unless measured.

---

## Open Decisions (answer before the Part named)

1. **PDF viewer (before Part 11G).** The Session Header says "Win32 + COM only, no third-party libraries". The only PDF renderer built into Windows is `Windows.Data.Pdf`, a WinRT API, reached from C++ through C++/WinRT headers that ship with the Windows SDK (not third-party, not .NET). Approve it, or drop Part 11G and let PDFs open in the default app.
2. **Settings button placement (before Part 12F).** Tell Claude where it goes (command bar, bottom of the sidebar, right end of the tab strip, or elsewhere). Until then Ctrl+, opens the SettingsWindow.
3. **Downloads sort rule (before Part 4E).** Written as applying to the Downloads folder itself. Subfolders of Downloads use the normal rule (Name ascending, folders first). Change this if you want the rule to cover them.
4. **Which files open in the built-in viewer (before Part 11I).** Proposed defaults on Enter or double-click: images, videos, and PDFs open in the viewer, text files open in the default app. Space always opens the viewer. Change in Settings.
5. **Viewer as its own window (before Part 11D).** Proposed: one reusable top-level window. The alternative is an overlay inside the main window. Say so now if you prefer the overlay, because it changes Part 11D.

---

# The Steps

Each Step has Parts. Each Part has a **Goal**, the **Files** it produces, a **Prompt** to paste into Claude, and an **Acceptance check** that proves it works.

---

## STEP 1: Foundation

### Part 1A: Project skeleton and CMake
**Goal:** Empty project that compiles in Release and Debug.
**Files:** `CMakeLists.txt`, `src/app/main.cpp`
**Prompt:**
> Using the Session Header and Terminology from my plan, create `CMakeLists.txt` for the FileCrawler project. Target name `FileCrawler`, C++20, MSVC, define `UNICODE` and `_UNICODE`, link `user32`, `gdi32`, `ole32`, `shell32`, `comctl32`, `shlwapi`. Add `/W4` and `/permissive-`. Use `src/app/main.cpp` with an empty `wWinMain` that returns 0. Keep the output under 80 lines.
**Acceptance:** `cmake -B build && cmake --build build --config Release` succeeds and produces `FileCrawler.exe`.

### Part 1B: Result and Error types
**Goal:** The shared error type used everywhere.
**Files:** `src/core/result.hpp`, `src/core/error.hpp`
**Prompt:**
> Create `src/core/error.hpp` with `namespace fc`, an `enum class ErrorCode { Ok, NotFound, AccessDenied, IoError, Cancelled, InvalidArgument, Unsupported }` and `struct Error { ErrorCode code; std::wstring message; unsigned long win32 = 0; }`. Create `src/core/result.hpp` with `template<typename T> class Result` that holds either `T` or `Error` (use `std::variant`). Provide `ok()`, `value()`, `error()`, factory helpers `Ok(T)` and `Fail(ErrorCode, std::wstring, DWORD = 0)` that do not include `windows.h` (use `unsigned long` instead). Also provide a `Result<void>` specialization. Keep it under 150 lines total.
**Acceptance:** A small `tests/result_test.cpp` (written in Part 1D) passes.

### Part 1C: Logging
**Goal:** A tiny logger for debugging.
**Files:** `src/core/log.hpp`, `src/core/log.cpp`
**Prompt:**
> Create `fc::Log` in `src/core/log.hpp` and `log.cpp`. Provide `void info(std::wstring_view)`, `void warn(...)`, `void error(...)`. Write to `%TEMP%\FileCrawler.log` and `OutputDebugStringW`. Use a mutex. Timestamp each line with `GetLocalTime`. No `windows.h` in the header: use a `.cpp`-only include. Under 100 lines total.
**Acceptance:** A call to `fc::Log::info(L"hello")` writes a timestamped line to the log file and the debug output.

### Part 1D: Test runner
**Goal:** Tests run from the command line without a framework.
**Files:** `tests/test_main.cpp`, `tests/assert.hpp`, and an update to `CMakeLists.txt`
**Prompt:**
> Create `tests/assert.hpp` with `FC_CHECK(expr)` that records failures in a global counter and prints file and line. Create `tests/test_main.cpp` with `main()` that runs registered tests and returns nonzero on failure. Add a `FileCrawlerTests` executable target in CMake that builds `tests/*.cpp` and `src/core/*.cpp`. Add one trivial test in `tests/result_test.cpp` that checks `Ok(5).value() == 5`. Under 120 lines total across the files.
**Acceptance:** `ctest` or running `FileCrawlerTests.exe` reports all tests passed.

### Step 1 Exit Criteria
- Both executables build. The log file is written. Tests pass.

---

## STEP 2: Main Window and Message Loop

### Part 2A: DPI awareness and main window
**Goal:** A blank window that scales correctly on high-DPI screens.
**Files:** `src/ui/main_window.hpp`, `src/ui/main_window.cpp`, update `src/app/main.cpp`
**Prompt:**
> Using the Terminology, create `fc::ui::MainWindow` in `src/ui/main_window.hpp/.cpp`. In `main.cpp`, call `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)` at startup, initialize COM with `OleInitialize(nullptr)`, create the `MainWindow`, show it, and run the message loop. Use a `WNDCLASSEXW` registered once. The window has a title "FileCrawler" and default size 1100x700. Handle `WM_DESTROY` with `PostQuitMessage`. Provide `HWND handle() const`. Keep it under 150 lines total.
**Acceptance:** A blank window opens and closes cleanly. No leaks reported by the debugger.

### Part 2B: Layout and resize
**Goal:** Child areas that resize with the window.
**Files:** `src/ui/main_window.cpp` (update), `src/ui/layout.hpp`
**Prompt:**
> Add to `MainWindow` a layout method that reserves regions: `tabStripRect` (top 28 px), `addressBarRect` (next 26 px), `previewRect` (right 300 px, hidden for now), and `listRect` (the rest). Put the calculation in `src/ui/layout.hpp` as a pure function `computeLayout(RECT client, bool previewVisible, int dpi)` returning a struct of RECTs, so it can be unit tested. Handle `WM_SIZE` by recomputing. Scale the constants by DPI. Under 120 lines.
**Acceptance:** A unit test in `tests/layout_test.cpp` checks the rectangles for 1100x700 at 96 DPI.

### Step 2 Exit Criteria
- Window resizes, DPI changes are handled, layout is unit tested.

---

## STEP 3: Directory Model (Core and Platform)

### Part 3A: Core data types
**Goal:** FileEntry, Listing, and SortSpec with no Win32 dependency.
**Files:** `src/core/file_entry.hpp`, `src/core/listing.hpp`, `src/core/sort.hpp`
**Prompt:**
> Using the Terminology exactly, create `src/core/file_entry.hpp` with `struct FileEntry` (fields: `std::wstring name`, `std::wstring path`, `uint64_t size`, `uint64_t modified`, `uint32_t attributes`, `bool isDirectory`). Use `uint32_t` instead of `DWORD`. Create `src/core/listing.hpp` with `struct Listing { Path folder; std::vector<FileEntry> entries; }` and `using Path = std::wstring;` in `src/core/path.hpp`. Create `src/core/sort.hpp` with `enum class SortColumn { Name, Size, Modified, Type }`, `enum class SortDirection { Asc, Desc }`, `struct SortSpec`, and a function `void sortEntries(std::vector<FileEntry>&, SortSpec)` that puts folders first, then sorts with a case-insensitive comparison. Implement in `sort.cpp`. Under 200 lines total.
**Acceptance:** Tests in `tests/sort_test.cpp` check folders-first and case-insensitive name order.

### Part 3B: DirectoryReader (Platform)
**Goal:** Read a folder fast.
**Files:** `src/platform/directory_reader.hpp`, `src/platform/directory_reader.cpp`
**Prompt:**
> Create `fc::platform::DirectoryReader` with `static fc::Result<fc::Listing> read(const fc::Path& folder)`. Use `FindFirstFileExW` with `FindExInfoBasic` and `FIND_FIRST_EX_LARGE_FETCH`. Skip `.` and `..`. Convert `FILETIME` to a `uint64_t`. Map `ERROR_ACCESS_DENIED` to `ErrorCode::AccessDenied` and `ERROR_FILE_NOT_FOUND` / `ERROR_PATH_NOT_FOUND` to `NotFound`. Reserve the vector using a count from a first pass only if cheap; otherwise skip. Under 150 lines.
**Acceptance:** Reading `C:\Windows` returns entries; reading a missing path returns `NotFound`.

### Part 3C: Tests for the reader
**Goal:** Confirm behavior on known folders.
**Files:** `tests/directory_reader_test.cpp`
**Prompt:**
> Write `tests/directory_reader_test.cpp` with tests: (1) reading a temp folder that you create with three files returns exactly three entries; (2) reading a missing path returns `ErrorCode::NotFound`; (3) entries contain no `.` or `..`. Use `GetTempPathW` and a unique subfolder. Under 100 lines.
**Acceptance:** All directory tests pass in `FileCrawlerTests.exe`.

### Step 3 Exit Criteria
- A `Listing` can be read from disk and sorted. Tests pass.

---

## STEP 4: Virtual File List

### Part 4A: FileList control shell
**Goal:** A native ListView in virtual mode with columns.
**Files:** `src/ui/file_list.hpp`, `src/ui/file_list.cpp`
**Prompt:**
> Create `fc::ui::FileList` that creates a `SysListView32` child with `LVS_REPORT | LVS_OWNERDATA | LVS_SHOWSELALWAYS`. Add columns Name (300), Size (90, right aligned), Modified (150), Type (100). Provide `void setListing(const fc::Listing&)` that stores a copy of the entries and calls `ListView_SetItemCountEx(hwnd, count, LVSICF_NOSCROLL)`. Handle `LVN_GETDISPINFO` to fill text from the stored entries. Format sizes in KB/MB/GB and dates as local time. Under 200 lines.
**Acceptance:** Calling `setListing` with 100,000 synthetic entries displays instantly and scrolls smoothly.

### Part 4B: Sorting from column headers
**Goal:** Click a header to sort.
**Files:** `src/ui/file_list.cpp` (update)
**Prompt:**
> In `FileList`, handle `LVN_COLUMNCLICK`. Toggle `SortDirection` if the same column is clicked again, otherwise set `Asc`. Call `sortEntries` from Part 3A and refresh with `InvalidateRect`. Store the current `SortSpec` and expose `SortSpec sortSpec() const`. Keep the header arrow updated with `HDF_SORTUP` / `HDF_SORTDOWN`. Under 80 lines of change.
**Acceptance:** Clicking headers sorts correctly and arrows update.

### Part 4C: Selection and keyboard basics
**Goal:** Selection, Enter to open, and Backspace to go up (the handlers are stubs).
**Files:** `src/ui/file_list.cpp` (update), `src/ui/file_list.hpp` (update)
**Prompt:**
> In `FileList`, add `std::vector<int> selectedIndices() const` and `std::vector<fc::Path> selectedPaths() const`. Handle `WM_KEYDOWN` for `VK_RETURN` (call an `onActivate` callback of type `std::function<void(const fc::FileEntry&)>`), `VK_BACK` (call an `onUp` callback), and `Ctrl+A` for select all. Enable `LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER` via `LVM_SETEXTENDEDLISTVIEWSTYLE`. Under 120 lines of change.
**Acceptance:** Selecting rows and pressing Enter triggers the callback with the right entry.

### Part 4D: Default sort rule (core)
**Goal:** A pure function that says how a folder should be sorted when the user has not chosen.
**Files:** `src/core/sort.hpp` (update), `src/core/sort.cpp` (update), `tests/sort_test.cpp` (update)
**Prompt:**
> In `src/core/sort.hpp`, add `bool foldersFirst = true;` to `SortSpec`. Update `sortEntries` so that when `foldersFirst` is true folders come first (as now), and when it is false folders and files are sorted together by the chosen column. Ties always break by name, ascending, case-insensitive. Add `SortSpec defaultSortFor(const Path& folder, const Path& downloadsFolder)`: if `folder` equals `downloadsFolder` (case-insensitive, ignoring one trailing backslash) return Modified, Desc, `foldersFirst = false`; otherwise return Name, Asc, `foldersFirst = true`. An empty `downloadsFolder` never matches. No `windows.h` in core. Add tests for: Downloads mixes folders and files newest first; another folder lists folders first then files by name; a trailing backslash or different letter case still matches; an empty `downloadsFolder` never matches. Under 120 lines.
**Acceptance:** The new tests pass and the old sort tests still pass.

### Part 4E: Apply the default sort when a folder opens
**Goal:** Opening Downloads shows the newest items first. Opening any other folder shows folders first, by name.
**Files:** `src/platform/known_folders.hpp`, `src/platform/known_folders.cpp`, `src/app/app.cpp` (update)
**Prompt:**
> Add `fc::platform::downloadsFolder()` (uses `SHGetKnownFolderPath(FOLDERID_Downloads)` and frees with `CoTaskMemFree`; returns an empty `Path` on failure). Call it once at startup and keep the result. In `App`, every time a tab shows a folder: if the user has not clicked a column header for that folder earlier in this session, use `defaultSortFor(folder, downloadsPath)`; otherwise use the remembered `SortSpec` for that folder (a `std::map` keyed by lowercase path, in memory only). Sort the listing with that spec before it is shown, and call `FileList::setSortSpec` so the header arrow shows the right column and direction (add `setSortSpec` as a public method if it does not exist; keep it under 30 lines). A header click keeps the folder's `foldersFirst` value, so Downloads stays ungrouped. Under 120 lines of change.
**Acceptance:** Downloads opens with files and folders mixed, newest first, with the arrow on Modified. Any other folder opens with folders first and Name ascending. Clicking a header in Downloads re-sorts without grouping folders. Leaving a folder and coming back keeps the header choice you made there.

### Step 4 Exit Criteria
- A 100k-row listing displays and sorts without lag.
- Downloads opens newest first with folders not grouped. Every other folder opens by name with folders first.

---

## STEP 5: Navigation

### Part 5A: Core Navigator and history
**Goal:** Back, forward, and up logic with no UI.
**Files:** `src/core/navigator.hpp`, `src/core/navigator.cpp`
**Prompt:**
> Create `fc::Navigator` in core. It holds a `std::vector<Path> history_` and an index. Methods: `void visit(Path)` (drops forward history), `bool canBack()`, `bool canForward()`, `Path back()`, `Path forward()`, `Path current()`, and a static `std::optional<Path> parent(const Path&)` that returns the parent folder (handles drive roots like `C:\`, returns nullopt for the root). No `windows.h`. Under 130 lines.
**Acceptance:** Tests in `tests/navigator_test.cpp` cover visit, back, forward, and `parent("C:\\Users\\x")` returning `C:\Users`.

### Part 5B: Address bar
**Goal:** Type a path and press Enter to go there.
**Files:** `src/ui/address_bar.hpp`, `src/ui/address_bar.cpp`
**Prompt:**
> Create `fc::ui::AddressBar` as an `EDIT` control with `ES_AUTOHSCROLL`. Provide `setPath(const fc::Path&)`. On Enter, call an `onNavigate(Path)` callback after trimming whitespace and checking the folder exists with `GetFileAttributesW`. If it doesn't exist, show a message in the status area via an `onError(std::wstring)` callback. Under 100 lines.
**Acceptance:** Typing `C:\Windows` and pressing Enter triggers navigation; a bad path triggers the error callback.

### Part 5C: Wire navigation into the window
**Goal:** Back, Forward, Up buttons and keys, and opening folders.
**Files:** `src/ui/main_window.cpp` (update), `src/app/app.hpp`, `src/app/app.cpp`
**Prompt:**
> Create `fc::app::App` that owns a `Navigator`, `DirectoryReader`, `MainWindow`, `FileList`, and `AddressBar`. Implement `navigateTo(Path)`: calls `Navigator::visit`, reads the listing with `DirectoryReader`, passes it to `FileList::setListing`, and updates `AddressBar::setPath`. On read failure, show a message box with the error. Wire `onActivate`: folders navigate, files open with `ShellExecuteExW` verb `open`. Wire `onUp` to `Navigator::parent`. Add Alt+Left, Alt+Right, and Alt+Up accelerators. Under 200 lines.
**Acceptance:** You can browse C:\ folder by folder, go back, go forward, go up, and open a .txt file in Notepad.

### Step 5 Exit Criteria
- Basic single-tab file browser works end to end.

---

## STEP 6: Tabs

### Part 6A: Tab state
**Goal:** Multiple tabs' state in core.
**Files:** `src/core/tab.hpp`, `src/core/tab.cpp`
**Prompt:**
> Create `fc::Tab` in core. It holds a `Navigator navigator`, a `Listing listing`, a `SortSpec sort`, a `std::wstring title` derived from the folder's last segment (or the drive for roots), and a `uint64_t id`. Provide `Path currentPath()` and `void setTitleFromPath()`. Create `fc::TabSet` with `Tab& add(Path)`, `void close(size_t)`, `Tab& active()`, `void setActive(size_t)`, and `size_t count()`. Keep the active index valid after close. Under 150 lines.
**Acceptance:** Tests in `tests/tabset_test.cpp` for add, close the active tab, and close the last tab (must keep at least one tab).

### Part 6B: TabStrip UI
**Goal:** Visible, clickable tabs.
**Files:** `src/ui/tab_strip.hpp`, `src/ui/tab_strip.cpp`
**Prompt:**
> Create `fc::ui::TabStrip` as a custom-drawn owner-draw control. Accept `setTabs(const std::vector<std::wstring>& titles, size_t active)`. Draw tabs with `DrawTextW` and a close "x" at the right of each tab. Callbacks: `onSelect(size_t)`, `onClose(size_t)`. Add a "+" button at the end that calls `onNew()`. Use `WM_PAINT` with a memory DC to reduce flicker. Under 200 lines.
**Acceptance:** Tabs draw correctly and clicks call the right callbacks.

### Part 6C: Tabs wired into App
**Goal:** Ctrl+T, Ctrl+W, and tab switching.
**Files:** `src/app/app.cpp` (update)
**Prompt:**
> Update `App` to own a `TabSet`. Each tab keeps its own listing. On tab switch, call `FileList::setListing` with the active tab's listing and restore `SortSpec`. Add Ctrl+T (new tab at the current folder), Ctrl+W (close tab), and Ctrl+Tab (next tab). Under 120 lines of change.
**Acceptance:** Opening three tabs, switching, and closing them keeps each tab's folder and sort.

### Step 6 Exit Criteria
- Multi-tab browsing works with independent state.

---

## STEP 7: File Operations

### Part 7A: FileOp model and OpJob (core)
**Goal:** Describe operations without doing them.
**Files:** `src/core/file_op.hpp`, `src/core/op_job.hpp`
**Prompt:**
> Create `fc::FileOpKind { Copy, Move, Delete, Rename, NewFolder }` and `struct FileOp { FileOpKind kind; std::vector<Path> sources; Path destination; std::wstring newName; bool toRecycleBin = true; }` in `file_op.hpp`. Create `struct OpJob` in `op_job.hpp` with `std::atomic<bool> cancel`, `std::atomic<uint32_t> percent`, and `Result<void> result`. Include only standard headers. Under 80 lines.
**Acceptance:** Compiles in `FileCrawlerTests` with a small check that a `FileOp` can be constructed.

### Part 7B: IFileOperation executor (platform)
**Goal:** Run copy, move, and delete with progress and conflict prompts.
**Files:** `src/platform/file_ops.hpp`, `src/platform/file_ops.cpp`
**Prompt:**
> Create `fc::platform::FileOps::run(const fc::FileOp&, fc::OpJob&, HWND owner)` using `IFileOperation` (`CoCreateInstance(CLSID_FileOperation)`). Set flags `FOF_ALLOWUNDO` when `toRecycleBin` is true for Delete, `FOFX_ADDUNDORECORD`, and `FOF_NOCONFIRMATIONS` off so conflict dialogs appear. For each source, create an `IShellItem` with `SHCreateItemFromParsingName`. Queue Copy, Move, Delete, Rename, or NewFolder (`IFileOperation::NewItem`). Call `PerformOperations` and map `HRESULT` failures to `Error`. Set `job.result`. Under 200 lines.
**Acceptance:** Copying a file from a temp folder to another temp folder works; Delete sends the file to the Recycle Bin.

### Part 7C: Progress and cancel
**Goal:** Progress reporting that doesn't freeze the UI.
**Files:** `src/platform/file_ops.cpp` (update), `src/platform/op_progress_sink.hpp`
**Prompt:**
> Implement `IFileOperationProgressSink` in `op_progress_sink.hpp` as `OpProgressSink`. On `UpdateProgress`, compute the percent and store it in `job.percent`, and post `WM_FC_PROGRESS` to the owner window. Check `job.cancel` in `PreCopyItem` and similar hooks; if set, call `IFileOperation::...` to stop (return `E_ABORT`). Under 150 lines.
**Acceptance:** Copying a 500 MB file shows increasing percent and cancel stops the copy.

### Part 7D: Operation dialog and wiring
**Goal:** Ctrl+C, Ctrl+X, Ctrl+V, Delete, F2, Ctrl+Shift+N call FileOps on a worker thread.
**Files:** `src/ui/progress_dialog.hpp`, `src/ui/progress_dialog.cpp`, `src/app/app.cpp` (update)
**Prompt:**
> Create a small modeless progress dialog (`fc::ui::ProgressDialog`) with a progress bar and Cancel button, shown during an operation. In `App`, implement clipboard handling for Ctrl+C and Ctrl+X using a private list of paths and a flag for move versus copy, and Ctrl+V pasting into the current folder. Delete and F2 (rename, with an input box) and Ctrl+Shift+N (new folder). Run `FileOps::run` on a `std::thread` and post `WM_FC_JOB_DONE` when finished. After the job, refresh the listing. Under 220 lines total.
**Acceptance:** Copy, cut, paste, delete, rename, and new folder all work and refresh the list.

### Step 7 Exit Criteria
- All basic file operations work with progress and cancel.

---

## STEP 8: Drag and Drop

### Part 8A: OLE initialization and DragSource
**Goal:** Dragging files out of FileCrawler to Explorer or the desktop.
**Files:** `src/platform/drag_source.hpp`, `src/platform/drag_source.cpp`
**Prompt:**
> Create `fc::platform::DragSource` implementing `IDropSource` and `IDataObject` (for `CF_HDROP` only). Constructor takes `std::vector<Path>`. Build an `HDROP` via `GlobalAlloc` with a `DROPFILES` header and a double-null-terminated list. `GetData` returns it for `CF_HDROP` and `TYMED_HGLOBAL`. `QueryGetData` supports the same. Implement `QueryContinueDrag` (Escape cancels) and `GiveFeedback` returning `DRAGDROP_S_USEDEFAULTCURSORS`. Provide a `static DWORD startDrag(const std::vector<Path>&)` that calls `SHDoDragDrop` with `DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK`. Use `IUnknown` ref counting. Under 220 lines.
**Acceptance:** Dragging a file from FileCrawler onto the desktop copies it.

### Part 8B: DropTarget on the file list
**Goal:** Dropping files into the current folder.
**Files:** `src/platform/drop_target.hpp`, `src/platform/drop_target.cpp`, `src/ui/file_list.cpp` (update)
**Prompt:**
> Create `fc::platform::DropTarget` implementing `IDropTarget`. On `DragEnter`, check for `CF_HDROP`. Set `*pdwEffect` to `DROPEFFECT_COPY` by default, `DROPEFFECT_MOVE` when Shift is held, and `DROPEFFECT_NONE` if there is no CF_HDROP. Store the source paths on enter. On `Drop`, call a callback `onDrop(std::vector<Path>, DWORD effect)`. In `FileList`, register the target with `RegisterDragDrop` after creating the window, and call `RevokeDragDrop` on destroy. Under 180 lines of change.
**Acceptance:** Dragging files from Explorer onto the FileCrawler list copies them into the current folder.

### Part 8C: Drag within the list and to tabs
**Goal:** Internal drags start a file operation, and drops onto a folder tab move into that folder.
**Files:** `src/ui/file_list.cpp` (update), `src/app/app.cpp` (update)
**Prompt:**
> In `FileList`, handle `LVN_BEGINDRAG` to collect selected paths and call `DragSource::startDrag`. Route `DropTarget::onDrop` to `App`, which creates a `FileOp` (Copy or Move based on effect) and runs it via `FileOps` on a worker. Drops onto a folder row in the list use that folder as the destination. Under 150 lines of change.
**Acceptance:** Dragging a file onto a folder in the list moves it into that folder; dragging to the empty area copies into the current folder.

### Part 8D: Drop onto TabStrip
**Goal:** Dropping a file on a tab (not yet implemented in TabStrip).
**Files:** `src/ui/tab_strip.cpp` (update)
**Prompt:**
> Register a `DropTarget` on `TabStrip`. When a drop lands over a tab, call `onDropOnTab(size_t index, std::vector<Path>, DWORD effect)`. Show the tab highlighted during `DragOver`. Under 80 lines of change.
**Acceptance:** Dropping a file on another tab copies it into that tab's folder.

### Step 8 Exit Criteria
- Drag and drop works within the app, to Explorer, and onto tabs.

---

## STEP 9: Filename Search (Walk Fallback)

### Part 9A: SearchEngine interface and WalkSearch
**Goal:** Search by filename on any folder, cancellable.
**Files:** `src/core/search.hpp`, `src/platform/walk_search.hpp`, `src/platform/walk_search.cpp`
**Prompt:**
> Create `fc::SearchEngine` as an abstract interface in `src/core/search.hpp` with `virtual void search(Path root, std::wstring query, std::function<void(const FileEntry&)> onHit) = 0;` and `virtual void cancel() = 0;` and a `virtual ~SearchEngine() = default;`. Create `fc::platform::WalkSearch : SearchEngine` that does an iterative (stack-based, not recursive) walk with `FindFirstFileExW`, matches the query as a case-insensitive substring, and checks a `std::atomic<bool>` cancel flag between entries. Skip reparse points. Under 180 lines.
**Acceptance:** Searching `C:\Windows` for "notepad" finds `notepad.exe` and returns quickly; cancel stops the walk.

### Part 9B: Search UI
**Goal:** A search box that streams results into the list.
**Files:** `src/ui/search_box.hpp`, `src/ui/search_box.cpp`, `src/app/app.cpp` (update)
**Prompt:**
> Create `fc::ui::SearchBox` (an `EDIT` control with a placeholder hint "Search this folder"). On Enter, call `onSearch(query)`. In `App`, run the search on a worker thread, post hits in batches of 200 via `WM_FC_PROGRESS` with a heap-allocated vector, and display them in `FileList` as a temporary listing titled "Search results". Escape cancels and restores the folder listing. Under 200 lines total.
**Acceptance:** Searching a large folder shows results as they arrive; Escape restores the folder view.

### Step 9 Exit Criteria
- Filename search works on any folder, streams results, and can be cancelled.

---

## STEP 10: MFT Index Engine (Fast Search)

### Part 10A: Read the MFT
**Goal:** Build a flat list of all files on an NTFS volume.
**Files:** `src/platform/usn_reader.hpp`, `src/platform/usn_reader.cpp`
**Prompt:**
> Create `fc::platform::UsnReader::readVolume(wchar_t driveLetter)` returning `Result<MftIndex>`. Open `\\.\X:` with `CreateFileW` (requires admin; return `AccessDenied` otherwise). Check the filesystem is NTFS with `GetVolumeInformationW`. Call `FSCTL_QUERY_USN_JOURNAL`, then loop `FSCTL_ENUM_USN_DATA` with an `MFT_ENUM_DATA_V0` buffer (64 KB). For each `USN_RECORD_V2`, record the file reference number, parent reference number, name (wide), attributes, and whether it is a directory. Return the index. Under 200 lines.
**Acceptance:** Running as admin on C: returns more than 100,000 records on a typical drive.

### Part 10B: Build full paths
**Goal:** Turn parent references into full paths.
**Files:** `src/core/mft_index.hpp`, `src/core/mft_index.cpp`
**Prompt:**
> Create `fc::MftIndex` in core (no Win32 headers). It stores records as `struct MftRecord { uint64_t ref; uint64_t parentRef; std::wstring name; uint32_t attributes; }` in a vector, plus an `unordered_map<uint64_t, size_t>` for lookup. Provide `Path fullPath(size_t recordIndex)` that walks parents up to the root (ref of the root is 5) with a depth limit of 260. Provide `std::vector<size_t> search(std::wstring_view query, size_t maxHits)` doing case-insensitive substring match. Use `std::wstring` lowercasing via `std::towlower`. Under 200 lines.
**Acceptance:** Tests with a synthetic 3-level index produce the expected full path and search hits.

### Part 10C: Cache the index on disk
**Goal:** Avoid rebuilding the MFT on every launch.
**Files:** `src/core/mft_cache.hpp`, `src/core/mft_cache.cpp`
**Prompt:**
> Create `fc::MftCache::save(const MftIndex&, Path file)` and `load(Path file)` using a simple binary format: magic `FCMFT1`, record count, then each record with length-prefixed wide strings. Use `std::ofstream` and `std::ifstream` in binary mode. Return `Result`. Under 150 lines.
**Acceptance:** Save then load returns an identical index (test in `tests/mft_cache_test.cpp`).

### Part 10D: Connect MFT search to the UI
**Goal:** Use MFT when available, WalkSearch otherwise.
**Files:** `src/platform/mft_search.hpp`, `src/platform/mft_search.cpp`, `src/app/app.cpp` (update)
**Prompt:**
> Create `fc::platform::MftSearch : SearchEngine` that searches the cached `MftIndex` for the root's volume, filters hits to the root's prefix, and calls `onHit` with `FileEntry` values filled from `MftIndex` (size and dates may be zero; fill them lazily only for visible items later). In `App`, if the root's drive has a cached index and the user is admin, use `MftSearch`; otherwise use `WalkSearch`. Add a "Build index" menu action that calls `UsnReader` and `MftCache::save` on a worker. Under 200 lines total.
**Acceptance:** On a 1 million-file NTFS drive, a search returns in under 200 ms after indexing.

### Step 10 Exit Criteria
- Near-instant filename search on NTFS when admin, with fallback elsewhere.

---

## STEP 11: Thumbnails, Preview Pane, and Viewer

### Part 11A: ThumbnailJob and ThumbnailCache
**Goal:** Background thumbnails with a cache.
**Files:** `src/platform/thumbnail_job.hpp`, `src/platform/thumbnail_job.cpp`, `src/core/thumbnail_cache.hpp`
**Prompt:**
> Create `fc::ThumbnailCache` in core: an LRU map from `Path` plus last-modified time to an opaque `std::vector<uint8_t>` of pixel data, with a max of 500 entries. Create `fc::platform::ThumbnailJob::make(const Path&, int size)` that uses `SHCreateItemFromParsingName` and `IShellItemImageFactory::GetImage` with `SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK`, converts the `HBITMAP` to a 32-bit DIB byte array, and deletes the `HBITMAP`. Call `CoInitializeEx(COINIT_APARTMENTTHREADED)` on the worker. Under 180 lines total.
**Acceptance:** A `.jpg` produces a 96x96 pixel buffer in a test.

### Part 11B: Lazy thumbnails in FileList
**Goal:** Thumbnails appear for visible image rows only.
**Files:** `src/ui/file_list.cpp` (update), `src/ui/thumb_worker.hpp`, `src/ui/thumb_worker.cpp`
**Prompt:**
> Create `fc::ui::ThumbWorker` with a single background thread and a queue of paths. `FileList` requests thumbnails for rows in `LVN_ODCACHEHINT` (visible range) and shows a placeholder icon until ready. When a thumbnail is ready, the worker posts `WM_FC_JOB_DONE` with the path, and `FileList` invalidates that row. Use `LVS_EX_...` with a small image list. Under 200 lines total.
**Acceptance:** Scrolling a folder of images fills thumbnails without blocking the UI.

### Part 11C: PreviewPane
**Goal:** Show the selected image or the start of a text file.
**Files:** `src/ui/preview_pane.hpp`, `src/ui/preview_pane.cpp`
**Prompt:**
> Create `fc::ui::PreviewPane` as a child window that shows: for image extensions (`.png .jpg .jpeg .bmp .gif`), the image scaled to fit using WIC (`IWICImagingFactory`, `CreateDecoderFromFilename`); for text extensions (`.txt .md .cpp .h .log .ini .json`), the first 16 KB shown in a read-only multiline `EDIT`; for others, the name, size, and type. Provide `setSelection(const FileEntry*)`. Connect to `FileList` selection changes. Make the pane toggleable with F3 (update `computeLayout`). Under 220 lines total.
**Acceptance:** Selecting a PNG shows it scaled; selecting a .txt shows its first lines; F3 toggles the pane.

### Part 11D: ViewerWindow shell and file-type routing
**Goal:** One reusable viewer window that picks the right view for each file and steps through the folder.
**Files:** `src/core/viewer_kind.hpp`, `src/ui/viewer_window.hpp`, `src/ui/viewer_window.cpp`
**Prompt:**
> In core, add `enum class ViewerKind { Image, Video, Pdf, Text, Other }` and `ViewerKind viewerKindFor(const FileEntry&)`, chosen by extension, case-insensitive. Image: png jpg jpeg bmp gif tif tiff webp ico. Video: mp4 mkv avi mov wmv webm m4v. Pdf: pdf. Text: txt md log ini json xml csv c cpp h hpp cs py js ts html css yaml yml. Everything else, and every folder, is Other. Add a few asserts for it to an existing test file. In the UI, add `fc::ui::IViewerView` (`bool open(const Path&)`, `void resize(const RECT&)`, `void close()`) and `fc::ui::ViewerWindow`: one resizable top-level window, themed with `Theme`, reused for every file. `void show(const std::vector<FileEntry>& siblings, size_t index)` receives the folder's entries in the FileList's current sort order. Title shows the file name and "3 of 27". Left and Right arrows go to the previous and next file whose kind is not Other. Esc closes. F11 toggles full screen. This Part supplies only a placeholder view that prints the name and kind. Under 220 lines.
**Acceptance:** `show` on a mixed folder opens one window. Arrow keys skip files of kind Other. Opening a second file reuses the same window. Esc closes it.

### Part 11E: Image view (WIC)
**Goal:** View an image full size with zoom and pan.
**Files:** `src/ui/image_view.hpp`, `src/ui/image_view.cpp`, `src/ui/zoom_pan.hpp`
**Prompt:**
> Create `fc::ui::ImageView : IViewerView`. Decode on a worker thread with WIC (`CreateDecoderFromFilename`, convert to `GUID_WICPixelFormat32bppPBGRA`) and post `WM_FC_JOB_DONE` with the heap-allocated bitmap; the UI thread never decodes. If either side is over 8192 px, shrink while decoding with `IWICBitmapScaler`. Put the zoom and pan math in `zoom_pan.hpp` so the PDF view can reuse it. Behaviour: fit to window by default; mouse wheel zooms around the cursor; dragging pans; key `0` fits, key `1` shows 100 percent; `R` rotates the view 90 degrees (the file is never changed). GIF shows its first frame only. While an image is shown, decode the next file in the direction of travel on the worker. Paint with a double-buffered memory DC. A file that cannot be decoded shows a message instead of crashing. Under 240 lines.
**Acceptance:** A 4000x3000 JPG opens without freezing the UI. Wheel zoom and drag pan work. Left and Right switch images. A corrupt image shows a message.

### Part 11F: Video view (Media Foundation)
**Goal:** Play a video inside the viewer.
**Files:** `src/ui/video_view.hpp`, `src/ui/video_view.cpp`
**Prompt:**
> Create `fc::ui::VideoView : IViewerView` using `IMFMediaEngine` created through `IMFMediaEngineClassFactory`. Pass the view's `HWND` as `MF_MEDIA_ENGINE_PLAYBACK_HWND` so the engine renders to the window itself with no Direct3D code. If window mode turns out to be unreliable on this machine, fall back to `TransferVideoFrame` into a DIB and note it under Known Issues. Call `MFStartup` on the first video only and `MFShutdown` when the viewer closes, so idle memory is not affected. Keys: Space plays or pauses, Shift+Left and Shift+Right seek 5 seconds, Up and Down change the volume, `M` mutes (plain Left and Right still change file). Draw a seek bar and a time label at the bottom with the `Theme` colors and hide them after 2 seconds without mouse movement. If the engine reports an error, show "This video cannot be played here" with an "Open with default app" button that calls `ShellExecuteW`. Closing the viewer stops playback and sound at once. Under 250 lines.
**Acceptance:** An mp4 plays with sound. Seeking, volume, and mute work. Closing the viewer stops the audio immediately. A file Windows cannot decode shows the message and does not hang. Working set after closing the viewer returns close to its earlier value (check in Task Manager).

### Part 11G: PDF view (needs approval, see Open Decisions)
**Goal:** Read a PDF inside the viewer.
**Files:** `src/ui/pdf_view.hpp`, `src/ui/pdf_view.cpp`
**Prompt:**
> Only run this Part if the owner approved `Windows.Data.Pdf`. Create `fc::ui::PdfView : IViewerView` using `Windows.Data.Pdf` through C++/WinRT (`PdfDocument::LoadFromFileAsync`, `PdfPage::RenderToStreamAsync`). Render one page at a time to a bitmap on a worker thread at the window's DPI scale and show it with the zoom and pan code from `zoom_pan.hpp`. Page Up and Page Down change page, Home and End go to the first and last page, and a label shows "Page 3 / 12". Keep at most 3 rendered pages in memory. A password-protected file shows "This PDF needs a password" (no password entry yet). Left and Right still change file. Under 240 lines.
**Acceptance:** A multi-page PDF opens and pages turn without freezing the UI. Zoom works. A protected PDF shows the message. `dumpbin /dependents` on the exe lists no DLLs outside Windows.

### Part 11H: Text and fallback view
**Goal:** Read text files and show an info card for everything else.
**Files:** `src/ui/text_view.hpp`, `src/ui/text_view.cpp`
**Prompt:**
> Create `fc::ui::TextView : IViewerView`. For kind Text: read on a worker, detect the encoding (UTF-8 BOM, UTF-16 BOM, else valid UTF-8, else the system ANSI code page), and show it in a read-only multiline `EDIT` in a monospace font, raising the limit with `EM_SETLIMITTEXT`. Show only the first 2 MB; if the file is larger, add a last line "Showing the first 2 MB of 48 MB" with the real sizes. Key `W` toggles word wrap. For kind Other: show a card with a large icon, name, size, type, and modified date, plus an "Open with default app" button. Under 200 lines.
**Acceptance:** UTF-8 and UTF-16 source files show correct characters. A 50 MB log opens instantly and shows the first 2 MB with the footer line. A .zip shows the card and the button works.

### Part 11I: Open the viewer from the file list
**Goal:** Space and Enter open the viewer.
**Files:** `src/ui/file_list.cpp` (update), `src/app/app.cpp` (update)
**Prompt:**
> Add an `onQuickView` callback to `FileList`, called on Space for the focused file. In `App`, call `ViewerWindow::show(listing.entries, index)` with the entries in the current sort order. For Enter and double-click on a file, check the setting `viewer.open.<kind>` (`image`, `video`, `pdf`, `text`): if true, open it in the viewer, otherwise use `ShellExecuteW` as now. Shift+Enter always uses the default app. Until Part 12A exists, use a constant table of defaults: image, video, and pdf true, text false. Register the views by kind (`ImageView`, `VideoView`, `PdfView`, `TextView`) and skip any view that is not built yet. Under 120 lines of change.
**Acceptance:** Space on a photo opens the viewer. Enter on an mp4 plays it in the viewer. Shift+Enter opens the default app. Enter on a .txt opens the default app.

### Step 11 Exit Criteria
- Thumbnails load lazily and the preview pane works.
- Images, videos, PDFs (if approved), and text files open in the built-in viewer. With the viewer closed, idle memory is unchanged.

---

## STEP 12: Settings, Themes, and Properties

### Part 12A: Settings store
**Goal:** Read and write settings with defaults.
**Files:** `src/core/settings.hpp`, `src/core/settings.cpp`
**Prompt:**
> Create `fc::Settings` in core with `std::map<std::wstring, std::wstring>`, `get(key, default)`, `set(key, value)`, `static Result<Settings> load(Path file)` and `Result<void> save(Path file)`. The file is UTF-8 `key=value` lines; convert with `WideCharToMultiByte` inside the platform layer (provide `fc::platform::Utf8` helpers in `src/platform/utf8.hpp`). Ignore blank lines and `#` comments. Under 150 lines.
**Acceptance:** Round-trip test writes and reads back the same values including non-ASCII text.

### Part 12B: Themes
**Goal:** Light and dark colors applied to the UI.
**Files:** `src/ui/theme.hpp`, `src/ui/theme.cpp`
**Prompt:**
> Create `fc::ui::Theme` with `COLORREF background, text, selection, accent, tabActive, tabInactive` and two static instances `Theme::light()` and `Theme::dark()`. Provide `static Theme fromSetting(std::wstring_view)`. Apply to `FileList` (`LVM_SETBKCOLOR`, `LVM_SETTEXTCOLOR`, `LVM_SETTEXTBKCOLOR`), `TabStrip`, and `AddressBar`. Read the theme from `Settings` key `theme` on startup. Under 150 lines.
**Acceptance:** Changing `theme=dark` in settings.ini and restarting changes the colors.
**Note:** `Theme::dark()` is the near-black palette (background `#0A0A0C`, surface `#111114`, accent teal `#14B8A6`), not the original navy-gray.

### Settings Contents (reference for Parts 12D to 12F)

What the SettingsWindow holds. Every row is one `SettingDef`. "Live" means it takes effect as soon as it changes; "Restart" means the next launch.

| Page | Setting | Key | Values (default first) | Takes effect |
|---|---|---|---|---|
| General | Start with | `startup.mode` | home, lastsession, folder | Restart |
| General | Start folder (used when "folder") | `startup.folder` | a path, empty | Restart |
| General | Show hidden files | `view.showHidden` | off, on | Live (re-list) |
| General | Show protected system files | `view.showSystem` | off, on | Live (re-list) |
| General | Show file extensions | `view.showExtensions` | on, off | Live |
| General | Delete sends to Recycle Bin | `delete.useRecycleBin` | on, off | Live |
| General | Ask before deleting | `confirm.delete` | on, off | Live |
| General | Show preview pane at start | `preview.visible` | off, on | Restart |
| Appearance | Theme | `theme` | dark (the black theme), light, system | Live |
| Appearance | Accent color | `accent` | teal, blue, violet, orange, green, red | Live |
| Appearance | Row height | `list.density` | normal, compact, comfortable | Live |
| Appearance | Date format | `date.format` | iso, system | Live |
| Appearance | File size units | `size.units` | binary (1 KB = 1024), decimal (1 KB = 1000) | Live |
| Files and Sorting | Default sort, most folders | `sort.default.column`, `.direction`, `.foldersFirst` | name, asc, on | Live |
| Files and Sorting | Default sort, Downloads | `sort.downloads.column`, `.direction`, `.foldersFirst` | modified, desc, off | Live |
| Files and Sorting | Remember my sort per folder | `sort.remember` | on, off | Live |
| Viewer | Open in the viewer on Enter or double-click | `viewer.open.image`, `.video`, `.pdf`, `.text` | on, on, on, off | Live |
| Viewer | Video: autoplay, loop, start muted | `viewer.video.autoplay`, `.loop`, `.muted` | on, off, off | Live |
| Viewer | Video: volume (saved automatically) | `viewer.video.volume` | 0 to 100, 80 | Live |
| Viewer | Image: opening zoom | `viewer.image.zoom` | fit, 100 | Live |
| Viewer | Image: background | `viewer.image.background` | black, checker | Live |
| Viewer | PDF: opening zoom | `viewer.pdf.zoom` | fitwidth, fitpage | Live |
| Viewer | Text: largest part shown (MB) | `viewer.text.maxMB` | 1 to 64, 2 | Live |
| Viewer | Text: word wrap | `viewer.text.wrap` | off, on | Live |
| Search | Use the fast index (MFT) when running as administrator | `search.useMft` | on, off | Live |
| Search | Include hidden files in search | `search.includeHidden` | off, on | Live |
| Search | Buttons: Rebuild index, Clear thumbnail cache | (actions) | | Live |
| Advanced | Log detail | `log.level` | info, error, debug | Restart |
| Advanced | Buttons: Open settings folder, Open log file, Reset all settings | (actions) | | Live |
| Advanced | About: version and build date | (display only) | | |

If a setting listed here belongs to a feature that is not built yet (for example the viewer rows before Step 11), the window hides that row until the feature exists.

### Part 12C: Properties dialog
**Goal:** Basic properties, with an async folder size.
**Files:** `src/ui/properties_dialog.hpp`, `src/ui/properties_dialog.cpp`, `src/platform/folder_size_job.cpp`
**Prompt:**
> Create `fc::ui::PropertiesDialog` as a simple modal dialog (use `DialogBoxIndirectParamW` or a hand-built window) showing name, full path, type, size, created, modified, and attributes. For folders, start a `FolderSizeJob` on a worker that sums file sizes recursively and posts `WM_FC_JOB_DONE` with the total. Show "Calculating..." until done. Trigger with Alt+Enter. Under 220 lines total.
**Acceptance:** Alt+Enter on a folder shows its properties; size updates when the job finishes.

### Part 12D: Settings schema (core)
**Goal:** One table of every setting so the file, the window, and the app agree.
**Files:** `src/core/setting_defs.hpp`, `src/core/setting_defs.cpp`, `tests/setting_defs_test.cpp`
**Prompt:**
> Create `fc::SettingDef { std::wstring key; SettingType type; std::wstring defaultValue; std::wstring label; std::wstring page; std::vector<std::wstring> choices; int min = 0; int max = 0; }` with `enum class SettingType { Bool, Int, Choice, Text, Path }`, and `const std::vector<SettingDef>& settingDefs()` filled from the Settings Contents table above (skip rows that are buttons or display-only). Add `bool getBool(const Settings&, std::wstring_view key)`, `int getInt(...)`, and `std::wstring getChoice(...)`. Each returns the default when the key is missing, the value is malformed (such as "abc" for an Int), or a choice is unknown; `getInt` clamps to min and max. No `windows.h`. Under 200 lines.
**Acceptance:** Tests: a missing key gives its default; "abc" for an Int gives the default; 999 for a 0 to 100 Int gives 100; an unknown choice gives the default.

### Part 12E: SettingsWindow shell with General and Appearance pages
**Goal:** A settings window that builds its controls from the table.
**Files:** `src/ui/settings_window.hpp`, `src/ui/settings_window.cpp`, `src/ui/settings_page.hpp`
**Prompt:**
> Create `fc::ui::SettingsWindow`: one modeless, resizable top-level window, themed with `Theme`. A page list on the left (General, Appearance, Files and Sorting, Viewer, Search, Advanced) and the selected page on the right. A page is built by reading `settingDefs()` and creating a control per entry whose `page` matches: Bool as a checkbox, Choice as a drop-down, Int as a trackbar with a value label, Text as an edit box, Path as an edit box plus a Browse button. Changes apply at once (no OK or Cancel); call an `onChange(const std::wstring& key)` callback and write `settings.ini` 500 ms after the last change and when the window closes. Esc closes. Each page has a "Reset this page" button that restores its defaults. Use `SetWindowTheme(hwnd, L"DarkMode_Explorer", nullptr)` on the controls; if a control type still draws light on this machine, draw that one yourself (known risk: checkboxes and radio buttons). Build only the General and Appearance pages in this Part. Under 250 lines.
**Acceptance:** Ctrl+, opens the window. Toggling a checkbox and changing a drop-down write the right keys to `settings.ini` and survive a restart. Reset this page restores the defaults. A `settings.ini` with garbage values does not crash the app.

### Part 12F: Remaining pages, live apply, and the Settings button hook
**Goal:** Every setting in the table works, and the window can be opened from a button.
**Files:** `src/ui/settings_window.cpp` (update), `src/app/app.cpp` (update)
**Prompt:**
> Add the Files and Sorting, Viewer, Search, and Advanced pages, including the action buttons (Rebuild index, Clear thumbnail cache, Open settings folder, Open log file, Reset all settings with a confirmation). Add `App::openSettings()` and `App::applySetting(const std::wstring& key)`. `applySetting` handles: theme and accent (rebuild `Theme`, call `setTheme` everywhere, repaint); `list.density` (rebuild `Metrics`, relayout); `view.showHidden`, `view.showSystem`, `view.showExtensions`, `date.format`, and `size.units` (re-list or repaint the current tab); `sort.*` (re-apply the default sort to the current tab); `viewer.*`, `search.*`, `delete.*`, and `confirm.*` (read when used). Do not add the Settings button yet: leave `openSettings()` bound to Ctrl+, and add a one-line comment where the button will call it. Under 250 lines of change.
**Acceptance:** Changing theme, accent, or row height updates the whole app without a restart. Turning on "Show hidden files" shows hidden items in the current folder at once. Changing the Downloads sort setting changes how Downloads opens. Reset all settings restores every default.

### Step 12 Exit Criteria
- Settings persist, themes apply, and properties work.
- The SettingsWindow opens with Ctrl+,. Every row in the Settings Contents table that belongs to a built feature appears, persists, and takes effect as listed.

---

## STEP 13: Polish, Benchmarks, and Release

### Part 13A: Benchmark harness
**Goal:** Repeatable timings and memory numbers.
**Files:** `tests/bench/bench_main.cpp`, `tests/bench/timer.hpp`
**Prompt:**
> Create `tests/bench/timer.hpp` with a `Timer` using `QueryPerformanceCounter`, and `tests/bench/bench_main.cpp` that measures: (1) `DirectoryReader::read` on a generated 100k-file temp folder, (2) `GetProcessMemoryInfo` working set after opening 5 tabs' listings, (3) MFT index build time if admin. Print results as Markdown table rows. Under 180 lines.
**Acceptance:** Running the benchmark prints a table with timings and memory.

### Part 13B: Measure against Explorer
**Goal:** Honest comparisons.
**Files:** `docs/benchmarks.md`
**Prompt:**
> Using the benchmark output I paste, write `docs/benchmarks.md` with a table of FileCrawler versus Windows Explorer for: cold start, listing a 100k-file folder, idle memory with 5 tabs, and search time. Include the machine specs, the method, and a note of any metrics where FileCrawler was not faster. Do not claim multipliers that aren't measured. Under 120 lines.
**Acceptance:** The file reads honestly and matches the measured numbers.

### Part 13C: Release build and README
**Goal:** Shippable binary and documentation.
**Files:** `README.md`, update `CMakeLists.txt`
**Prompt:**
> Update `CMakeLists.txt` to add `/O2`, `/GL` and `/LTCG` for Release, and `/OPT:REF /OPT:ICF`. Write `README.md` with a description, screenshot placeholders, features list, build instructions (CMake and Visual Studio), how MFT search needs admin, and license placeholder. Under 150 lines total.
**Acceptance:** Release binary is under 5 MB stripped (`/DEBUG:NONE`), and README instructions work on a clean machine.

### Step 13 Exit Criteria
- Measured benchmarks, honest docs, and a release build.

---

# PROGRESS

Update this block after every Part. Paste it at the top of new chats.

```
CURRENT STEP: 1
CURRENT PART: 1A
LANGUAGE: C++20 / MSVC / CMake
LAST SESSION: (date)
FILES ON DISK: (list)
DECISIONS CHANGED: none
KNOWN ISSUES: none
NEXT ACTION: Run Part 1A prompt.
```

### Status Table

| Step | Part | Name | Status | Notes |
|---|---|---|---|---|
| 1 | 1A | Project skeleton and CMake | [ ] Not started | |
| 1 | 1B | Result and Error types | [ ] Not started | |
| 1 | 1C | Logging | [ ] Not started | |
| 1 | 1D | Test runner | [ ] Not started | |
| 2 | 2A | DPI awareness and main window | [ ] Not started | |
| 2 | 2B | Layout and resize | [ ] Not started | |
| 3 | 3A | Core data types | [ ] Not started | |
| 3 | 3B | DirectoryReader | [ ] Not started | |
| 3 | 3C | Tests for the reader | [ ] Not started | |
| 4 | 4A | FileList control shell | [ ] Not started | |
| 4 | 4B | Sorting from column headers | [ ] Not started | |
| 4 | 4C | Selection and keyboard basics | [ ] Not started | |
| 4 | 4D | Default sort rule (core) | [ ] Not started | |
| 4 | 4E | Apply the default sort when a folder opens | [ ] Not started | |
| 5 | 5A | Core Navigator and history | [ ] Not started | |
| 5 | 5B | Address bar | [ ] Not started | |
| 5 | 5C | Wire navigation into the window | [ ] Not started | |
| 6 | 6A | Tab state | [ ] Not started | |
| 6 | 6B | TabStrip UI | [ ] Not started | |
| 6 | 6C | Tabs wired into App | [ ] Not started | |
| 7 | 7A | FileOp model and OpJob | [ ] Not started | |
| 7 | 7B | IFileOperation executor | [ ] Not started | |
| 7 | 7C | Progress and cancel | [ ] Not started | |
| 7 | 7D | Operation dialog and wiring | [ ] Not started | |
| 8 | 8A | OLE DragSource | [ ] Not started | |
| 8 | 8B | DropTarget on the file list | [ ] Not started | |
| 8 | 8C | Drag within list and to tabs | [ ] Not started | |
| 8 | 8D | Drop onto TabStrip | [ ] Not started | |
| 9 | 9A | SearchEngine and WalkSearch | [ ] Not started | |
| 9 | 9B | Search UI | [ ] Not started | |
| 10 | 10A | Read the MFT | [ ] Not started | |
| 10 | 10B | Build full paths | [ ] Not started | |
| 10 | 10C | Cache the index on disk | [ ] Not started | |
| 10 | 10D | Connect MFT search to UI | [ ] Not started | |
| 11 | 11A | ThumbnailJob and cache | [ ] Not started | |
| 11 | 11B | Lazy thumbnails in FileList | [ ] Not started | |
| 11 | 11C | PreviewPane | [ ] Not started | |
| 11 | 11D | ViewerWindow shell and file-type routing | [ ] Not started | |
| 11 | 11E | Image view (WIC) | [ ] Not started | |
| 11 | 11F | Video view (Media Foundation) | [ ] Not started | |
| 11 | 11G | PDF view (needs approval) | [ ] Not started | |
| 11 | 11H | Text and fallback view | [ ] Not started | |
| 11 | 11I | Open the viewer from the file list | [ ] Not started | |
| 12 | 12A | Settings store | [ ] Not started | |
| 12 | 12B | Themes | [ ] Not started | |
| 12 | 12C | Properties dialog | [ ] Not started | |
| 12 | 12D | Settings schema (core) | [ ] Not started | |
| 12 | 12E | SettingsWindow shell, General and Appearance | [ ] Not started | |
| 12 | 12F | Remaining pages, live apply, button hook | [ ] Not started | |
| 13 | 13A | Benchmark harness | [ ] Not started | |
| 13 | 13B | Measure against Explorer | [ ] Not started | |
| 13 | 13C | Release build and README | [ ] Not started | |

Status values: `[ ] Not started`, `[~] In progress`, `[x] Done`, `[!] Blocked`.

---

## Session Log

Add one line per session.

| Date | Chat ended at | Parts completed | Notes |
|---|---|---|---|
| | | | |

---

## Update Prompt (paste at the end of each session)

> Update the progress block in my FileCrawler plan. Mark the Parts we completed as `[x] Done`, list every file created or changed in this session, note any decision that changed from the plan, and list known issues. Output only the updated PROGRESS block and one Session Log row.
