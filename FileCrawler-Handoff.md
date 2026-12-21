# FileCrawler development handoff

Use one batch per upload. The helper is optional. Place fc_pack.py next to CMakeLists.txt and run `py fc_pack.py 1`. Upload the resulting ZIP and say “Read TASK.md and implement this batch.” Apply and test returned changes locally before packing the next batch. The helper reads only listed files and explicitly added paths. It never uploads anything. Review the ZIP before sharing.

For manual use, paste the master prompt and one numbered task. Attach its starting files and any relevant earlier additions. Current files are authoritative. These lists target editing, not a standalone build. If a file only provides context, a named read-only excerpt can save tokens. Send full files for replacements. ZIP compression reduces upload size, not the token cost of code read.

For new files from prior batches, append their actual paths after the number, for example `py fc_pack.py 4 src/ui/notification.hpp` if that file exists. Pass only relevant files. To include transitive project headers for a compile check, append `--headers`. This follows quoted local includes, not generated files or system dependencies. Keep a local Git checkpoint before each merge. Do not blindly overwrite newer files.

## Master prompt

You are modifying my existing FileCrawler, a C++20 Win32/COM Windows Explorer replacement. Implement ONLY the attached batch. Inspect current code, preserve existing behaviour outside this scope and reuse working components. The project map at commit 3ffb541 is a guide. Current source wins. This upload is a subset. Never regenerate missing project files or replace CMakeLists.txt with a miniature project. If blocked, request the smallest missing file or named function and explain why.

Speed, low idle CPU and low memory come first. My reported ~2 MB idle RAM is an observation with an unknown metric. Record comparable Release measurements when possible. No permanent polling, idle animation loops, heavyweight UI frameworks, unnecessary threads or unbounded caches. Keep slow I/O off the UI thread. Coalesce updates, discard stale completions, release handles with RAII and test cancellation and shutdown. Preserve Unicode, long paths, DPI scaling, keyboard access, focus, accessibility, light mode and existing shortcuts. Match the current dark graphite theme, typography, spacing and hover states. Avoid flashy effects. Use native text editing and OS services where useful. Own the visible experience inside FileCrawler. Retain system permissions, UAC, clipboard, drag/drop, file associations and Recycle Bin semantics.

Deliver a ZIP of only changed and new files with exact project-relative paths, including necessary build and test edits. If ZIP output is unavailable give a unified diff. No placeholders, unrelated rewrites or code dumps in chat. Report changed paths, any removals, tests actually run, Windows checks still needed and a short handoff listing new interfaces and files needed later. Use disposable test files. Never claim a full build or benchmark from a partial upload. Implement now.

## 01 · Shared dialogs and notifications

Inspect promptForText and MessageDialog first. Keep their public call sites compatible. Share theme metrics, text layout, button drawing, focus and error handling. Give input, confirmation and error dialogs the same compact style. Support Tab, Shift+Tab, Enter, Escape, close, long messages, text selection and 100–200% DPI. Default destructive prompts to a safe action. Provide a lightweight host-owned notification API with bounded lifetime and no idle timer. Add build entries for new files. Leave host wiring for batch 02. Test repeated open/close, keyboard-only use and handle cleanup.

**Starting files**

```text
CMakeLists.txt
src/ui/input_dialog.cpp
src/ui/input_dialog.hpp
src/ui/message_dialog.cpp
src/ui/message_dialog.hpp
src/ui/theme.cpp
src/ui/theme.hpp
src/ui/icon_button.cpp
src/ui/icon_button.hpp
src/core/error.hpp
src/core/result.hpp
```

**Additional context**

One current screenshot for styling if available. Record any new shared UI header paths for later batches.

## 02 · Notifications and application wiring

Connect the shared UI to MainWindow and App. Audit actual prompt calls, including showError, and avoid duplicate feedback. Show short nonmodal notifications for useful successes, actionable dialogs for failures requiring a decision and explicit confirmation for irreversible actions. Preserve detailed error codes. Keep the status bar available for transfers. Test resize, minimize, focus restoration, repeated errors and closing with a notification visible.

**Starting files**

```text
CMakeLists.txt
src/app/app.cpp
src/app/app.hpp
src/ui/main_window.cpp
src/ui/main_window.hpp
src/ui/layout.hpp
src/ui/message_dialog.cpp
src/ui/message_dialog.hpp
src/ui/status_bar.hpp
src/ui/theme.hpp
src/platform/messages.hpp
src/core/result.hpp
src/core/error.hpp
```

**Additional context**

Batch 01 notification header and implementation if separate.

## 03 · Inline rename and creation

Trace renameSelection, commitRename, newFolder, newFile and beginRename/endRename. Prefer inline editing for a single item. Select the filename stem appropriately. Preserve extensions, dotfiles and case-only renames. Validate reserved names, collisions and invalid characters. Escape must leave no accidental file. Avoid double commits on focus loss. Keep multi-selection behaviour and provide a compact themed preview for batch changes with duplicate detection. Test F2, slow double-click, Enter, Escape, refresh during editing and failed operations.

**Starting files**

```text
src/app/app.cpp
src/app/app.hpp
src/ui/file_list.cpp
src/ui/file_list.hpp
src/ui/input_dialog.cpp
src/ui/input_dialog.hpp
src/ui/message_dialog.hpp
src/ui/theme.hpp
src/core/file_entry.hpp
src/core/file_op.hpp
src/core/op_job.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
src/core/listing.hpp
src/platform/messages.hpp
```

**Additional context**

Add src/platform/file_ops.cpp if creation or multi-rename requires backend changes. Include new shared UI headers when used.

## 04 · Expandable status-bar transfers

Trace runOperation, finishOperation, OpJob, OpProgressSink and ProgressDialog. Replace routine copy, paste, move and delete progress windows with a compact right-aligned status summary. Keep selection information readable. A chevron or keyboard action expands a tidy panel above the bar inside the main window. Show operation, current item, determinate progress when known and Cancel. Show speed, ETA and byte counts only when the backend supplies meaningful data. Never fabricate progress. Avoid flashes for jobs under about 300 ms. Coalesce repaint requests to at most 10 per second during work, deliver final state immediately and stop all update timers when idle. Keep navigation usable. Preserve any non-transfer uses of ProgressDialog. Test tiny jobs, long jobs, narrow widths, cancellation, errors, tab changes and shutdown. Preserve existing concurrency limits for now.

**Starting files**

```text
CMakeLists.txt
src/app/app.cpp
src/app/app.hpp
src/ui/main_window.cpp
src/ui/main_window.hpp
src/ui/layout.hpp
src/ui/status_bar.hpp
src/ui/progress_dialog.cpp
src/ui/progress_dialog.hpp
src/ui/theme.hpp
src/platform/messages.hpp
src/core/file_op.hpp
src/core/op_job.hpp
src/platform/file_ops.cpp
src/platform/file_ops.hpp
src/platform/op_progress_sink.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
tests/layout_test.cpp
```

**Additional context**

Batch 01–02 shared UI headers. Add tests/assert.hpp and tests/test_main.cpp for new test registration.

## 05 · ZIP destination chooser

Replace Extract Here with Extract… in App::showContextMenu. Inspect startUnzip, zipStem, ZipJob and zipTimer. Open a small themed destination dialog with editable path, integrated lazy folder browser, New folder, Open after success, Extract and Cancel. Default C:\Downloads\Demo.zip to C:\Downloads\Demo. Allow choosing the parent directly. Never append Demo twice. Validate paths, access errors and conflicts. Cancel before starting must write nothing. Pass the chosen path through the actual extraction code and report completion in the transfer panel. Reuse the existing extraction backend only if it safely supports the chosen destination and validates member paths. Otherwise combine the necessary extraction work with batch 06 before shipping. Test spaces, Unicode, existing folders, cancellation and corrupt archives.

**Starting files**

```text
CMakeLists.txt
src/app/app.cpp
src/app/app.hpp
src/ui/main_window.cpp
src/ui/main_window.hpp
src/ui/input_dialog.hpp
src/ui/message_dialog.hpp
src/ui/status_bar.hpp
src/ui/theme.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
src/core/file_entry.hpp
src/core/listing.hpp
src/platform/directory_reader.cpp
src/platform/directory_reader.hpp
src/platform/messages.hpp
```

**Additional context**

New dialog and transfer headers. Add src/core/folder_tree.hpp and .cpp if reusing its navigation model.

## 06 · Embedded ZIP creation and extraction

Inspect the real ZIP implementation and replace external archive processes with a small maintained in-process ZIP library if needed. Explain license, dependency size and offline build steps. Add themed archive naming and compression choices. Stream data with bounded buffers, cancellation and progress. Validate all entry paths, reject absolute paths, traversal, alternate streams and unsafe links or reparse-point escapes. Handle duplicates, existing files, corrupted or unsupported entries and expansion limits. Never silently overwrite files. Clean up only partial outputs owned by this job. Test round trips, empty directories, large files, bad archives and destination containment.

**Starting files**

```text
CMakeLists.txt
src/app/app.cpp
src/app/app.hpp
src/core/file_op.hpp
src/core/op_job.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
src/platform/messages.hpp
src/ui/status_bar.hpp
src/ui/theme.hpp
tests/assert.hpp
tests/test_main.cpp
```

**Additional context**

Batch 05 archive code, shared dialog and transfer interfaces. Include existing dependency manifests only if present.

## 07 · Operation queue and conflict handling

Audit IFileOperation flags, errors, cancellation and undo first. Implement a bounded queue defaulting to one running operation. Allow queued cancellation and bounded recent history. Add Replace, Skip, Keep both, Cancel and Apply to remaining conflicts for this job. Keep folder merge distinct from replacement. Suppress redundant Shell UI only when equivalent decisions and failures are handled. Preserve metadata, permissions, cross-volume moves, partial failure reporting, recycling, undo and redo. Support pause/resume only where safe. Never delete a move source before verified success. Benchmark before replacing an OS backend or enabling parallel transfers. Test conflicts, locked files, interrupted moves, cancellation and shutdown.

**Starting files**

```text
CMakeLists.txt
src/app/app.cpp
src/app/app.hpp
src/core/file_op.hpp
src/core/op_job.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
src/platform/file_ops.cpp
src/platform/file_ops.hpp
src/platform/op_progress_sink.hpp
src/platform/messages.hpp
src/ui/progress_dialog.cpp
src/ui/progress_dialog.hpp
src/ui/status_bar.hpp
src/ui/theme.hpp
src/platform/clipboard_files.cpp
src/platform/clipboard_files.hpp
tests/assert.hpp
tests/file_op_test.cpp
tests/test_main.cpp
```

**Additional context**

Latest transfer panel, queue, archive and dialog interfaces. Include src/platform/drop_target.cpp and .hpp if changing the drop contract.

## 08 · Menus, drag choices and external apps

Reuse existing command bar menu drawing. Unify file, folder, background, ZIP, Recycle Bin and right-drag menus. Keep common actions in-app. Isolate slower Shell extensions under an explicit More options action. Keep existing application associations, Open with, Share and editor integrations accessible. Lazy-load external handlers. Support keyboard navigation, accelerators, disabled states, multi-selection, monitor edges and DPI. Test external drag/drop and Shell extensions. Avoid loading extensions just to display the main menu.

**Starting files**

```text
CMakeLists.txt
src/app/app.cpp
src/app/app.hpp
src/ui/command_bar.cpp
src/ui/command_bar.hpp
src/ui/main_window.cpp
src/ui/main_window.hpp
src/platform/drop_target.cpp
src/platform/drop_target.hpp
src/ui/theme.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
```

**Additional context**

For a second pass supply only the affected pairs from src/ui/ for file_list, address_bar and sidebar, plus the new menu interface.

## 09 · Properties, recycling and drive feedback

Polish Properties using shared controls. Keep recursive folder size work cancellable and off the UI thread. Expose file attributes and errors accurately. Integrate themed restore, empty bin and permanent delete prompts with transfer reporting. Preserve native recycling, restore destinations and OS safety prompts. Show drive ejection success only on confirmed success and report busy devices. Test read-only items, collisions, inaccessible folders and closing Properties during calculation.

**Starting files**

```text
src/app/app.cpp
src/app/app.hpp
src/ui/properties_dialog.cpp
src/ui/properties_dialog.hpp
src/platform/folder_size_job.cpp
src/platform/folder_size_job.hpp
src/platform/recycle_bin_reader.cpp
src/platform/recycle_bin_reader.hpp
src/platform/drive_eject.cpp
src/platform/drive_eject.hpp
src/platform/file_ops.cpp
src/platform/file_ops.hpp
src/platform/op_progress_sink.hpp
src/core/file_op.hpp
src/core/op_job.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
src/ui/theme.hpp
src/core/file_entry.hpp
src/core/listing.hpp
```

**Additional context**

Latest shared dialogs, notifications and transfer headers.

## 10 · Search field and live results

Inspect SearchBox, startSearch, cancelSearch and addSearchHits. Existing C++ MftSearch and WalkSearch are valuable. Keep native text editing for IME, clipboard, selection and accessibility while fully styling the field, focus indicator and clear action. Make typing responsive with short measured debouncing, immediate Enter, Escape cancellation, query generation IDs and bounded result batches. Avoid UI-thread waits and sorting the entire list per hit. Test rapid typing, no results, changing tabs, Unicode, IME and a stale search finishing late.

**Starting files**

```text
src/app/app.cpp
src/app/app.hpp
src/ui/search_box.cpp
src/ui/search_box.hpp
src/ui/theme.hpp
src/core/search.hpp
src/core/search_filter.hpp
src/platform/mft_search.cpp
src/platform/mft_search.hpp
src/platform/walk_search.cpp
src/platform/walk_search.hpp
src/platform/search_messages.hpp
src/core/file_entry.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
```

**Additional context**

Add src/ui/file_list.cpp and .hpp only if result insertion needs changes. Add src/platform/search_messages.hpp if moved since the map.

## 11 · Search indexing and memory

Benchmark existing index loading, memory and query latency before optimization. Keep a reliable non-admin directory walk fallback. Evaluate compact storage, lazy or memory-mapped cache access, incremental updates and bounded ranking. Use journal identity and checkpoints if using USN updates, rebuild safely on gaps or corruption. Avoid full-drive idle scans. Preserve filters and cancellation. Test cold/warm searches, renamed and deleted files, invalid cache, non-NTFS locations and access denied. Report index size, peak memory and time to first result.

**Starting files**

```text
CMakeLists.txt
src/core/mft_cache.cpp
src/core/mft_cache.hpp
src/core/mft_index.cpp
src/core/mft_index.hpp
src/core/search.hpp
src/core/search_filter.hpp
src/platform/mft_search.cpp
src/platform/mft_search.hpp
src/platform/usn_reader.cpp
src/platform/usn_reader.hpp
src/platform/walk_search.cpp
src/platform/walk_search.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
src/core/file_entry.hpp
tests/assert.hpp
tests/mft_cache_test.cpp
tests/mft_index_test.cpp
tests/bench/bench_main.cpp
tests/bench/timer.hpp
```

**Additional context**

For engine selection provide App::makeSearchEngine, indexSlot, buildIndex and finishIndexBuild as read-only excerpts. Supply full app.cpp and app.hpp only for edits.

## 12 · Thumbnails, previews and icons

Measure current decoding and Shell handler costs. Request visible items first, bound cache by bytes, cancel stale work and release bitmaps and COM objects. Prefer existing lightweight text and image previews, with optional Shell fallback for specialized formats. Reuse packaged icons. Avoid decoding huge images at full resolution for thumbnails. Test rapid scrolling, corrupt files, large folders and repeated preview toggles.

**Starting files**

```text
src/core/thumbnail_cache.cpp
src/core/thumbnail_cache.hpp
src/platform/thumbnail_job.cpp
src/platform/thumbnail_job.hpp
src/ui/thumb_worker.cpp
src/ui/thumb_worker.hpp
src/ui/preview_pane.cpp
src/ui/preview_pane.hpp
src/ui/icon_pack.cpp
src/ui/icon_pack.hpp
src/platform/image_size.hpp
src/platform/messages.hpp
src/core/file_entry.hpp
src/core/path.hpp
src/core/result.hpp
src/core/error.hpp
tests/thumbnail_cache_test.cpp
tests/thumbnail_job_test.cpp
tests/assert.hpp
```

**Additional context**

Add src/ui/file_list.cpp and .hpp for viewport scheduling changes. Send a filename list instead of all icon assets.

## 13 · Remaining dependencies and performance review

Audit remaining system dependencies, startup, folder changes, watchers, This PC and ProjectCrawler. Verify how ProjectCrawler runs before proposing a native port. Keep optional functionality unloaded until requested. Preserve Explorer registration rollback, device handling and interoperability. Compare Release idle CPU, private bytes, working set, handles, startup, folder navigation, search and transfer throughput under identical conditions. Check for leaks after 100 operations. Recommend renderer replacement or a native ProjectCrawler port only with evidence. Implement small verified fixes separately. List remaining dependencies and why each stays.

**Starting files**

```text
CMakeLists.txt
src/app/main.cpp
src/platform/default_manager.cpp
src/platform/default_manager.hpp
src/platform/project_crawler.cpp
src/platform/project_crawler.hpp
src/platform/directory_reader.cpp
src/platform/directory_reader.hpp
src/platform/folder_watcher.cpp
src/platform/folder_watcher.hpp
src/platform/this_pc_reader.cpp
src/platform/this_pc_reader.hpp
docs/benchmarks.md
tests/bench/bench_main.cpp
tests/bench/timer.hpp
```

**Additional context**

For a native port include project_crawler.py and a small expected output sample. For startup or rendering changes add only the relevant app or file_list pair. Use local full-project builds for final validation.
