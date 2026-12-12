# FileCrawler: UI Redesign Prompt Pack

Goal: make FileCrawler feel like Windows File Explorer (tabs, breadcrumb address bar, command bar, sidebar, status bar) with its own look: a dark slate base, a teal accent, and rounded, calm rows.
Stack stays the same: native Win32, GDI, no third-party libraries. Design principles come from ui-ux-pro-max (design tokens, hover/focus states on everything clickable, vector icons only, fast feedback).

---

## How to use this pack (free-plan rules)

1. **One Part per chat.** Open a new chat for each Part. Do them in order.
2. **Start every chat with, in this order:** (a) the *UI Session Header* below, (b) the *Design Spec* below, (c) that Part's prompt, (d) the files listed for that Part.
3. **Do not upload `PROJECT_MAP.md` or `FileCrawler_Plan.md`** to these chats. They are huge and waste your free-plan context. The header carries the rules.
4. **Build after every Part.** If it fails, paste the compiler errors into the same chat. If Claude is cut off, reply `continue`.
5. **Do not skip Parts.** Later Parts use tokens and helpers from earlier ones.
6. **Parts U5, U6 and U7 create new controls that you cannot see yet.** They only need to compile. Everything appears together in U8.
7. At the end of each chat, paste the *Update Prompt* (bottom of this file) and save the answer in your own notes.

---

## UI Session Header (paste at the top of every chat)

```
PROJECT: FileCrawler, a lightweight Windows file manager. C++20, MSVC 2022, CMake. Win32 + COM only. No third-party libraries (GDI, DWM, uxtheme, and fonts that ship with Windows are fine).
RULES: Follow the Terminology and Naming Conventions of my FileCrawler plan: namespace fc::ui, PascalCase types, camelCase methods, camelCase_ members, snake_case file names, #pragma once, UNICODE and W APIs. Core code stays free of windows.h.
THIS IS A UI REDESIGN (the "U" parts). Do not add features beyond what the Part names. Do not touch src/core or src/platform unless the Part says so. Do not rename or remove existing public methods or callbacks. Existing wiring (accelerators, DropTarget registration, setTheme calls, navigation) must keep working.
OUTPUT RULES: at most ~250 lines of code and at most 3 files per reply. New files: write them complete. Existing files longer than 150 lines: give ONLY the changed or added functions, each labeled "replace function X" or "insert after Y". If you are cut off I will say "continue".
PAINTING RULES: GDI only. Double-buffer every custom-painted control (memory DC, return 1 from WM_ERASEBKGND). Scale every pixel value by the window DPI (the spec gives 96-DPI values). Never block the UI thread. Every clickable element needs hover, pressed, and keyboard-focus states. Take colors only from fc::ui::Theme, never raw hex inside controls.
IF YOU ADD A NEW .cpp: tell me the exact line to add to CMakeLists.txt if sources are listed explicitly. If you need a file I did not send, ask for that file by name instead of guessing its contents.
```

---

## Design Spec (paste after the header in every chat)

```
DESIGN SPEC: "FileCrawler look" (Explorer structure, own personality)

LAYOUT, top to bottom (96-DPI pixels):
  Tab strip        36
  Address row      40   [back][forward][up][refresh] [breadcrumb pill, flexible] [search box, 240]
  Command bar      40   New folder | Cut Copy Paste Rename Delete | Sort
  Body                  [Sidebar 220] [FileList, flexible] [PreviewPane 300, optional]
  Status bar       24

COLORS (opaque, no alpha; every control reads them from fc::ui::Theme):
  token            Dark       Light
  bg               #14171E    #FFFFFF    list and window background
  surface          #191D26    #F4F6F9    toolbar, sidebar, status bar
  surfaceRaised    #202532    #EBEEF3    inputs, active tab, pills
  border           #2B3242    #DDE2EA
  text             #E8EBF0    #1A1F29
  textMuted        #9AA4B5    #5B6575
  accent           #14B8A6    #0D9488    lines, icons, focus ring. Never a text-fill background.
  hover            #242A38    #EDF0F5
  selection        #143A3C    #D5EFEC    focused selected row
  selectionInactive #232A36   #E6E9EE    selected row when the list is not focused
  danger           #EF4444    #DC2626

METRICS: corner radius 6 (tabs 8), padding 8, gap 4, list row 30, list header 32, button 32x32, sidebar item 32, tab height 30.
FONTS: UI "Segoe UI Variable Text" (fallback "Segoe UI"), 13 px. Icons "Segoe Fluent Icons" (fallback "Segoe MDL2 Assets"), 16 px glyphs.
ICON GLYPHS (Segoe Fluent Icons / MDL2 code points): Back E72B, Forward E72A, Up E74A, Refresh E72C, Search E721, Chevron right E76C, Add E710, Close E711, Delete E74D, Copy E8C8, Cut E8C6, Paste E77F, Rename E8AC, New folder E8F4, Home E80F. If a glyph looks wrong on my machine I will tell you.

SIGNATURE LOOK (what makes it not-Explorer):
  - Selected row = rounded pill in `selection` with a 3 px `accent` bar on its left edge.
  - Breadcrumb is a rounded pill: parent segments in textMuted, current folder in text, thin chevron separators.
  - Active tab = `surfaceRaised` with a 2 px `accent` line at its bottom edge. Inactive tabs are flat and muted.
  - Size, date and type columns are textMuted. Only the Name column is full `text`.
  - Focus ring = 1 px `accent` outline, never the dotted focus rectangle.

FEEL RULES:
  - Hover and press feedback must repaint within one frame (no timers needed, no animation required).
  - Only repaint the rectangles that changed (old hot item and new hot item), never the whole control on mouse move.
  - Cursor: arrow everywhere, hand only over breadcrumb segments and buttons.
  - Nothing may flicker while resizing the window or switching tabs.
```

---

## Part U0: Fix opening folders (double-click)

**Files to send:** `src/ui/file_list.hpp`, `src/ui/file_list.cpp`, and from `src/app/app.cpp` only these line ranges: 69-181 (`start`), 209-233 (`navigateTo`, `loadFolder`), 260-276 (`openEntry`). Paste those ranges as text.

```
Part U0: Open items on double-click.

PROBLEM: double-clicking a folder or file in FileList does nothing. Selecting with one click and pressing Enter works (that path goes through FileList::activateSelected and the onActivate callback).

DO:
1. Find the cause (likely NM_DBLCLK / LVN_ITEMACTIVATE is not handled in the notify path, or a subclass swallows the message). State the cause in one sentence.
2. Fix it: on NM_DBLCLK, use LVM_SUBITEMHITTEST at the cursor position. If a row was hit, select it and call the same code path that Enter uses. A double-click on empty space does nothing.
3. Middle-click on a folder row: new callback `std::function<void(const fc::FileEntry&)> onOpenInNewTab`. Mouse side buttons (WM_XBUTTONUP, XBUTTON1/XBUTTON2): new callbacks `onBack` and `onForward`. Handle these in the list's window procedure or subclass, whichever exists.
4. Wire the new callbacks in App::start to the existing goBack, goForward, and newTab/navigateTo functions.
5. Do not change any visuals in this Part.

ACCEPTANCE: double-click opens a folder; double-click on a file opens it with its default app; Enter still works; double-click on empty space does nothing; middle-click opens the folder in a new tab; mouse back and forward buttons navigate.
```

---

## Part U1: Theme tokens, fonts, window chrome

**Files to send:** `src/ui/theme.hpp`, `src/ui/theme.cpp`, `src/ui/main_window.hpp`, `src/ui/main_window.cpp`.

```
Part U1: Theme tokens, fonts, and window chrome.

DO:
1. Expand fc::ui::Theme so it holds EVERY color token in the Design Spec (as COLORREF members), with static Dark and Light instances. Keep all existing members and methods working (light(), dark(), fromSetting(), applyToListView()).
2. Change Theme::fromSetting so that a missing or unknown value gives Dark (dark is the default now).
3. Add in theme.hpp/.cpp (or a small new header if cleaner): a struct `Metrics` with every pixel value in the spec, produced by `Metrics scaledMetrics(int dpi)`; `HFONT createUiFont(int dpi)` and `HFONT createIconFont(int dpi)` using the font names and fallbacks in the spec (check availability with EnumFontFamiliesExW or by comparing the face name returned from GetTextFace after selecting the font); `COLORREF blend(COLORREF a, COLORREF b, int percentOfB)` helper.
4. In MainWindow add `void applyWindowChrome(const Theme&)`: call DwmSetWindowAttribute with DWMWA_USE_IMMERSIVE_DARK_MODE (value 20) matching the theme, and on Windows 11 build 22621 or later also DWMWA_SYSTEMBACKDROP_TYPE (38) = 2 (Mica). Get the OS build number with RtlGetVersion via GetProcAddress on ntdll. On older Windows do nothing extra, no errors. Call it on creation. Paint the window background with Theme.bg.
5. Tell me which libraries to add to CMake (dwmapi, uxtheme).

ACCEPTANCE: the title bar is dark, the window background uses the bg token, the app starts in dark mode, no warnings at /W4, and nothing existing broke.
```

---

## Part U2: FileList (the biggest visual win)

**Files to send:** `src/ui/file_list.hpp`, `src/ui/file_list.cpp`, `src/ui/theme.hpp` (read-only), `src/ui/theme.cpp`.

```
Part U2: Restyle FileList. Do not change its behavior, columns, virtual mode, or the thumbnail drawing (drawThumbnail must keep working).

DO:
1. Colors: list background, text and text background from Theme (ListView_SetBkColor, SetTextColor, SetTextBkColor). Scrollbars: SetWindowTheme with L"DarkMode_Explorer" for the dark theme and L"Explorer" for light.
2. Row height 30 px (DPI-scaled) using the simplest reliable method for report-view virtual lists (for example a one-pixel-wide image list of that height); explain the method in one sentence.
3. NM_CUSTOMDRAW for rows: draw hover (Theme.hover) and selection as a rounded rect inset 2 px with radius 6 in Theme.selection (Theme.selectionInactive when the list is not focused), plus a 3 px accent bar on the left edge of selected rows. Focus = 1 px accent outline instead of the dotted rectangle. Name column text is Theme.text; Size, Modified and Type columns are Theme.textMuted.
4. Track the hot row on WM_MOUSEMOVE with TrackMouseEvent (WM_MOUSELEAVE clears it). On hot-row change, invalidate ONLY the old and new row rectangles.
5. Header: NM_CUSTOMDRAW on the header control (ListView_GetHeader). Height 32, surface background, 1 px border at the bottom, text in textMuted, no 3D look, faint 1 px column dividers. Draw the sort arrow as a small chevron glyph in accent from the icon font.
6. Empty folder: when the item count is 0, draw "This folder is empty" centered in textMuted.
7. Return 1 from WM_ERASEBKGND on the header and list where safe, and make sure LVS_EX_DOUBLEBUFFER is set.
8. Add `void setTheme(const Theme&)` behavior so that switching themes later re-applies everything and invalidates. It already exists; extend it.

ACCEPTANCE: dark list, rounded selection pill with accent bar, subtle hover, modern header, no flicker when scrolling or resizing, thumbnails still draw, sorting still works, 100k rows still scroll smoothly.
```

---

## Part U3: Address row (navigation buttons plus breadcrumb)

**Files to send:** `src/ui/address_bar.hpp`, `src/ui/address_bar.cpp`, `src/ui/main_window.cpp`, `src/ui/theme.hpp` (read-only). In the screenshot the back, forward and up buttons sit next to the address bar. If you cannot tell where they are created, say so in the prompt and Claude will ask for the right file.

```
Part U3: Address row: icon navigation buttons and a clickable breadcrumb.

FIRST: tell me where the existing back, forward, and up buttons are created. Reuse their existing click handlers and their existing enable/disable logic (updateNavigationState). Do not rewrite navigation logic.

DO:
1. Navigation buttons: back, forward, up and refresh as 32x32 icon buttons using the icon font glyphs from the spec. Hover = Theme.hover rounded pill; pressed = slightly darker blend; disabled = textMuted at reduced contrast; keyboard focus = accent ring. Refresh calls the existing refresh/reload path (or re-navigates to the current path if none).
2. AddressBar becomes a rounded pill (surfaceRaised, 1 px border) with two modes:
   - Crumb mode (default): segments split from the current Path ("V:" then each folder), chevron separators, parent segments in textMuted, last segment in text. Hovering a segment shows a hover pill; single click navigates to that segment's path through the existing onNavigate callback. Hand cursor over segments.
   - Edit mode: clicking empty space in the pill, or pressing Ctrl+L, F4 or Alt+D, swaps in the existing EDIT control with the full path selected. Enter submits through the existing submit() logic. Esc or losing focus returns to crumb mode.
3. In submit(): normalize forward slashes to backslashes before validating (my address shows "V:/" and that must work).
4. Overflow: if the segments do not fit, collapse the leftmost ones into a "..." segment; clicking it opens a TrackPopupMenu listing the hidden segments; choosing one navigates.
5. Keep setPath, setTheme, onNavigate, onError working exactly as before. Do not build the search box here.

ACCEPTANCE: clicking any breadcrumb segment navigates; clicking the empty area lets me type a path and Enter works; typing V:/codes works; very long paths collapse into "..."; nav buttons grey out when there is no history.
```

---

## Part U4: Tab strip

**Files to send:** `src/ui/tab_strip.hpp`, `src/ui/tab_strip.cpp`, `src/ui/theme.hpp` (read-only).

```
Part U4: Restyle TabStrip. Keep every existing callback, the DropTarget behavior (dropping files on a tab), and the current tab data flow.

DO:
1. Strip background = Theme.surface, height 36. Tabs are 30 px high with radius 8, default width 160, shrinking evenly down to a minimum of 80 when there are many tabs.
2. Active tab: Theme.surfaceRaised with a 2 px accent line along its bottom edge. Inactive tabs: no fill, textMuted. Hovered inactive tab: Theme.hover.
3. Close button: a Close glyph (E711) in a 20x20 hit area, visible on the hovered tab and on the active tab, with its own hover circle. A close click closes the tab; it must not select the tab first.
4. New-tab button: an Add glyph (E710) button directly after the last tab, 28x28, hover pill.
5. Middle-click on a tab closes it.
6. Titles are truncated with an ellipsis (DrawTextW with DT_END_ELLIPSIS).
7. Keep the drop-target highlight but draw it with the accent color (a 1 px accent outline).
8. Hover tracking only invalidates the affected tab rectangles. Double-buffer all painting.

ACCEPTANCE: tabs look flat and modern, hover works, close and new-tab buttons work, many tabs shrink instead of overflowing, nothing flickers on resize, dropping files on a tab still works.
```

---

## Part U5: Command bar (new control)

**Files to send:** `src/ui/theme.hpp` (read-only), `src/ui/layout.hpp` (read-only, for the naming style), `src/core/sort.hpp` (read-only).

```
Part U5: New control fc::ui::CommandBar in src/ui/command_bar.hpp and command_bar.cpp. Do not wire it into the window yet (Part U8 does that).

API:
  enum class Command { NewFolder, Cut, Copy, Paste, Rename, Delete };
  Result<void> create(HWND parent, HINSTANCE instance);
  void setBounds(const RECT&);
  void setTheme(const Theme&);
  void setDpi(int dpi);
  void setEnabled(Command, bool);
  std::function<void(Command)> onCommand;
  std::function<void(fc::SortSpec)> onSort;
  void setSortSpec(fc::SortSpec);   // marks the current choice in the Sort menu
  HWND handle() const;

LOOK: Theme.surface background, height 40. Buttons are rounded 32 px-high pills with an icon-font glyph (16 px) plus a text label; hover = Theme.hover, pressed = darker blend, disabled = muted, keyboard focus = accent ring. Order: New folder | thin vertical divider | Cut, Copy, Paste, Rename, Delete | divider | Sort. Delete uses Theme.danger on hover only. When the control is narrower than 700 px (DPI-scaled), hide labels and show icons only. Tooltips for icon-only mode use a tooltip control (TOOLTIPS_CLASS).
SORT BUTTON: opens a TrackPopupMenu with Name, Size, Modified, Type (radio-checked for the current column), a separator, Ascending, Descending (radio-checked). Choosing calls onSort.
KEYBOARD: Tab moves between buttons; Space or Enter activates.
Double-buffer all painting; hover tracking invalidates only the affected button.

ACCEPTANCE: it compiles at /W4 with no warnings. (I cannot see it until Part U8.)
```

---

## Part U6: Status bar (new) and search box restyle

**Files to send:** `src/ui/search_box.hpp`, `src/ui/search_box.cpp`, `src/ui/theme.hpp` (read-only).

```
Part U6, two things:

A) New control fc::ui::StatusBar in src/ui/status_bar.hpp and status_bar.cpp. Do not wire it into the window yet (Part U8 does that).
API: create(HWND parent, HINSTANCE), setBounds(const RECT&), setTheme(const Theme&), setDpi(int), handle(),
  void setItemCount(size_t count);                         // "1,234 items"
  void setSelection(size_t count, std::optional<uint64_t> totalBytes);  // "3 selected  |  12.4 MB"; empty when count is 0
  void setMessage(std::wstring text, bool isError);        // transient text on the right; errors in Theme.danger
  void clearMessage();
LOOK: Theme.surface background, 24 px high, 1 px border on top, text in textMuted at the UI font, left-aligned item count and selection info separated by a thin divider, message right-aligned. Double-buffered.

B) Restyle the existing SearchBox into a rounded pill: surfaceRaised fill, 1 px border, a Search glyph (E721) on the left, the existing placeholder text ("Search this folder") in textMuted, a Close glyph button (E711) on the right that appears only when there is text and clears it, accent ring while focused, Esc clears the text. Keep its existing callbacks and public methods exactly as they are.

ACCEPTANCE: compiles at /W4 with no warnings. (StatusBar is visible after U8; the search pill is visible once the address row is laid out in U8.)
```

---

## Part U7: Sidebar (new control)

**Files to send:** `src/ui/theme.hpp` (read-only), `src/ui/layout.hpp` (read-only), `src/core/path.hpp` (read-only).

```
Part U7: New control fc::ui::Sidebar in src/ui/sidebar.hpp and sidebar.cpp. Do not wire it into the window yet (Part U8 does that).

API:
  Result<void> create(HWND parent, HINSTANCE instance);
  void setBounds(const RECT&);
  void setTheme(const Theme&);
  void setDpi(int dpi);
  void setCurrentPath(const fc::Path&);   // highlights the matching item
  void refreshDrives();                   // re-enumerates drives
  std::function<void(const fc::Path&)> onNavigate;
  HWND handle() const;

CONTENT:
  Section "Quick access": Desktop, Downloads, Documents, Pictures, Music, Videos, resolved with SHGetKnownFolderPath (skip any that fail), plus Home (user profile).
  Section "Drives": one entry per letter from GetLogicalDrives, labeled like "Local Disk (V:)" or "Removable (E:)" using GetDriveTypeW only. NO other disk or network access on the UI thread (no volume-label lookups).
ICONS: 16 px shell icons from SHGetFileInfoW (SHGFI_ICON | SHGFI_SMALLICON), cached as HICONs and destroyed in the destructor.
LOOK: Theme.surface background, 220 px wide, section headers in textMuted (12 px, uppercase-looking via the label text itself), items 32 px high with the same pill selection style as the file list (rounded Theme.selection plus a 3 px accent bar on the left) and a Theme.hover pill on hover. Double-buffered.
BEHAVIOR: single click navigates through onNavigate. Keyboard: Up/Down moves, Enter navigates, focus drawn as a 1 px accent outline. The control's content is clipped if the window is short and scrolls with the mouse wheel if needed.
Hover tracking invalidates only the old and new hot items.

ACCEPTANCE: compiles at /W4 with no warnings. (I cannot see it until Part U8.)
```

---

## Part U8: Layout and window shell (everything appears)

**Files to send:** `src/ui/layout.hpp`, `tests/layout_test.cpp`, `src/ui/main_window.hpp`, `src/ui/main_window.cpp`, `src/ui/command_bar.hpp`, `src/ui/status_bar.hpp`, `src/ui/sidebar.hpp` (headers of the new controls).

```
Part U8: Put the new layout in place.

DO:
1. In layout.hpp update computeLayout(RECT client, bool previewVisible, int dpi) so the Layout struct returns: tabStripRect (36), addressRowRect (40; inside it the existing addressBarRect and searchBoxRect, with the nav buttons on the left and the 240 px search box on the right), commandBarRect (40), sidebarRect (220), listRect (flexible), previewRect (300, only when visible), statusBarRect (24). Keep the existing member names where they already exist. Everything scales with DPI.
2. Update tests/layout_test.cpp: check the rectangles for 1100x700 at 96 DPI and at 144 DPI, with and without the preview pane.
3. MainWindow creates the CommandBar, StatusBar and Sidebar as children, exposes commandBar(), statusBar(), sidebar() accessors, and passes them the theme and DPI.
4. Position every child with BeginDeferWindowPos / DeferWindowPos / EndDeferWindowPos in the WM_SIZE handler so resizing does not flicker. Handle WM_DPICHANGED by re-creating fonts, recomputing the layout and calling setDpi on every control.
5. WM_ERASEBKGND on the main window fills with Theme.bg; draw thin 1 px Theme.border lines between the regions.

ACCEPTANCE: the app shows tabs, address row, command bar, sidebar, list and status bar in the right places; the layout test passes at both DPIs; resizing is flicker-free. The new controls are still empty and not connected to actions (that is Part U9).
```

---

## Part U9: Wire the new controls to the app

**Files to send:** `src/app/app.hpp`, `src/app/app.cpp` (whole file), `src/ui/main_window.hpp`, `src/ui/file_list.hpp`.

```
Part U9: Connect the new controls. Do not change visuals.

DO:
1. Sidebar: onNavigate calls App::navigateTo. Call sidebar().setCurrentPath(...) at the end of finishNavigation. Handle WM_DEVICECHANGE (DBT_DEVICEARRIVAL and DBT_DEVICEREMOVECOMPLETE) in the main window path by calling sidebar().refreshDrives().
2. CommandBar: onCommand must call the SAME functions the existing keyboard accelerators use for New folder, Cut, Copy, Paste, Rename and Delete. Find them in app.cpp; do not write new file-operation code. onSort sets the active tab's SortSpec through the same path as clicking a column header, and setSortSpec keeps the menu in sync when a header is clicked.
3. Enable/disable states, updated from updateNavigationState and from the FileList selection-changed notification: Cut, Copy, Rename, Delete need a selection (Rename needs exactly one); Paste needs IsClipboardFormatAvailable(CF_HDROP); New folder is always enabled.
4. StatusBar: on every listing load call setItemCount; on every selection change call setSelection with the count and the summed size of the selected FILES (skip the total, pass nullopt, when more than 5000 items are selected or any selected item is a folder). Show file-operation errors through setMessage(..., true) instead of a modal MessageBox where the existing showError is used for non-critical errors (keep the MessageBox for navigation failures).
5. Keep all existing accelerators working.

ACCEPTANCE: clicking sidebar items navigates; command bar buttons work and enable/disable correctly; the status bar shows counts and selection info; plug a USB drive in and the sidebar updates.
```

---

## Part U10: Smooth folder loading (async)

**Files to send:** `src/app/app.hpp`, `src/app/app.cpp` lines 183-372 pasted as text (`run`, `navigateTo`, `loadFolder`, tabs), `src/ui/status_bar.hpp`, `src/ui/file_list.hpp`.

```
Part U10: Loading a folder must never freeze the window.

FIRST: tell me whether loadFolder currently reads the directory on the UI thread. If it already uses a worker, only add the stale-result guard in step 2.

DO:
1. Move the DirectoryReader::read call onto a worker thread (a Job in the plan's sense). Post the result to the UI thread with WM_FC_JOB_DONE (heap-allocated result in lParam, freed by the UI thread).
2. Give every load a request id. When a result arrives whose id is not the latest for that tab, free it and ignore it (fast clicking through folders must never show an old folder).
3. While loading: keep showing the previous listing; after 150 ms without a result, show "Loading..." in the status bar message area and set the IDC_APPSTARTING cursor over the list. Clear both when the result arrives. On failure keep the previous listing and show the error through the existing showError path.
4. Wrap setListing and the follow-up sort in WM_SETREDRAW FALSE / TRUE plus a single InvalidateRect so the list repaints once.
5. Do not change the Navigator or history logic: history must be updated only when a load succeeds.

ACCEPTANCE: opening a 100,000-file folder never freezes the window; clicking quickly through folders never lands on a stale one; Loading... appears only for slow folders.
```

---

## Part U11: Remember place, select where I came from, type-ahead

**Files to send:** `src/ui/file_list.hpp`, `src/ui/file_list.cpp`, `src/core/tab.hpp`, `src/core/tab.cpp`, plus `src/app/app.cpp` lines 209-258 (`navigateTo`, `loadFolder`, `goBack`, `goForward`, `goUp`) pasted as text.

```
Part U11: Make navigation feel like Explorer.

DO:
1. Per-tab view memory (core/tab.hpp, no windows.h): add `int topIndex = 0;` and `std::wstring selectedName;` to Tab (or to the Navigator history entries if that fits better; say which and why). Save them before leaving a folder; restore them after going Back or Forward (scroll to the saved top index, select and focus the saved name if it still exists).
2. goUp: after the parent folder loads, select, focus and scroll to the folder we just came from.
3. A fresh navigation (not Back/Forward/Up) starts at the top with nothing selected.
4. Type-ahead find: handle LVN_ODFINDITEM in the virtual list. Typing letters jumps to the next entry whose name starts with the typed prefix (case-insensitive, the buffer resets after 1 second of no typing). Folders first ordering is not changed.
5. Add FileList methods `int topIndex() const`, `void restoreView(int topIndex, std::wstring_view selectedName)` and use them from App.

ACCEPTANCE: Back returns to the same scroll position and selection; Up highlights the folder I left; typing "pro" jumps to the first entry starting with "pro"; unit tests still pass.
```

---

## Part U12: Theme toggle and final QA

**Files to send:** `src/ui/theme.hpp`, `src/core/settings.hpp`, `src/core/settings.cpp`, `src/app/app.hpp`, and `src/app/app.cpp` lines 22-181 pasted as text.

```
Part U12: Light/Dark switch and final polish.

DO:
1. Add App::setTheme(Theme::Mode) (or equivalent): applies the theme to MainWindow chrome (applyWindowChrome), FileList, TabStrip, AddressBar, SearchBox, CommandBar, StatusBar, Sidebar and PreviewPane, then calls RedrawWindow with RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW. Store the choice in Settings under the existing theme key; the saved value is used at startup (default stays Dark).
2. Accelerator Ctrl+Shift+D toggles Dark and Light. Make sure it does not clash with the existing accelerators; tell me if it does and pick another.
3. Give me a short QA checklist I can run by hand: 150% DPI, dragging the window between monitors with different DPI, a 100,000-file folder, resizing fast, opening 20 tabs, keyboard-only use (Tab through every control, focus ring always visible), contrast in both themes, and drag-and-drop still working.
4. List any control that still uses a hard-coded color.

ACCEPTANCE: the toggle switches the whole window instantly with no leftover wrong-colored control; restart keeps the choice.
```

---

## Update Prompt (paste at the end of each chat)

```
List every file you created or changed in this chat (full relative paths), any new public method or callback names I should remember, any decision that differs from the spec, any CMake line I must add, and known issues. Output only that list, as short as possible.
```

## Bug-fix template (when something looks wrong after a Part)

```
FileCrawler UI Part [U#] is built. Problem: [one sentence, what I see]. Expected: [one sentence]. Here is the relevant file: [paste one file]. Fix only this problem and give only the changed functions.
```

---

## Progress tracker (copy to your notes)

| Part | What | Status |
|---|---|---|
| U0 | Fix double-click open, middle-click, mouse back/forward | [ ] |
| U1 | Theme tokens, fonts, dark title bar | [ ] |
| U2 | FileList look | [ ] |
| U3 | Address row and breadcrumb | [ ] |
| U4 | Tab strip | [ ] |
| U5 | Command bar (new) | [ ] |
| U6 | Status bar (new), search pill | [ ] |
| U7 | Sidebar (new) | [ ] |
| U8 | Layout and window shell | [ ] |
| U9 | Wire controls to the app | [ ] |
| U10 | Async folder loading | [ ] |
| U11 | Remember scroll/selection, type-ahead | [ ] |
| U12 | Theme toggle and QA | [ ] |
