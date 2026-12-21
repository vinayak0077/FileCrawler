# FileCrawler batches 10–13

Extract into the full working tree after batches 01–09, alongside CMakeLists.txt. Merge src, tests and docs and replace matching files. No removals. Keep the original assets, project_crawler.py, toolchain and sources omitted from the uploads.

## Search and index

SearchBox keeps the native edit, cue, selection, clipboard, focus ring and clear control. onChanged invalidates the old generation, onLive runs after a 160 ms one-shot delay, and Enter bypasses it. IME composition suppresses live submission. The delay is a tuning choice pending Windows measurement. Committed history is bounded and saved at clean exit, so a crash can lose the current session’s additions.

SearchDispatch lazily starts one worker. It accepts a replacement request while the previous engine unwinds. WM_FC_SEARCH_HITS carries only an ID. take consumes one owned batch of at most 128 rows. The first row publishes immediately, with subsequent flushes at 128 hits or at a hit after 60 ms. The UI refreshes on growth, after 200 ms on a batch or at completion and restores selection by path. The list still sorts at refreshes. Results stop at 10,000 rows or 8 million combined path and name characters. The existing sort orders the retained matches. The cap favors discovery order and can omit later matches. Refine the query if it is reached. Blocking filesystem calls can delay worker turnover or exit.

MftIndex::visit streams matches and checks cancellation per record. Only directory references need parent lookup entries. The existing FCMFT1 format remains readable. Loading is lazy, cancellable and limited to 5 million records and 512 MiB on disk per drive. Loaded snapshots remain resident by drive. MftCache saves through a sibling temporary file and replaces the previous snapshot after closing successfully. Invalid structure, unsafe components, truncated input and trailing bytes are rejected. Structural checks cannot detect every bit flip.

An elevated search verifies snapshot candidates against live metadata, then walks the requested subtree to find new or renamed entries, suppressing duplicates. Walking costs time, especially for a drive root. Ordinary users, missing indexes and invalid caches use WalkSearch. The walker skips inaccessible branches and reparse points. No background volume sweep or incremental USN replay runs. Ctrl+Shift+I explicitly rebuilds the snapshot on elevated NTFS. The USN upper bound is for enumeration only. Incremental replay would require persisted volume and journal identity, a committed checkpoint and full rebuild on discontinuity. A mapped string pool would require a versioned offset format and validation. Retaining compatible records avoids that migration until Windows traces justify it.

## Thumbnail and preview behavior

ThumbWorker starts on first use and discards previous viewport generations. ThumbnailCache limits stored pixel capacity to 16 MiB and 500 entries. Keys, object overhead, in-flight images and external shared references are additional. Packaged PNG icons remain the default with Shell fallback. ThumbnailJob::image uses WIC and premultiplied BGRA. Above 16 million source pixels it requires an embedded thumbnail, otherwise the icon or file information remains. This can reduce preview detail. Text reads stay at 16 KiB. The preview worker holds one pending request and one result. Selection changes invalidate both. The specialized local-server Shell handler still runs through the UI apartment after 200 ms, subject to the existing 50 MiB limit. Handler calls and decoder internals can still stall until the OS returns.

## System dependencies and review

| Component | Reason to retain it |
|---|---|
| Win32, common controls, GDI, theme APIs and GDI+ | Native editing, owner-data list, DPI, accessibility, drawing and packaged icon loading |
| COM, OLE, Shell, Shlwapi, property and runtime APIs | File associations, drag/drop, clipboard, Recycle Bin, dialogs, UAC, file actions, notifications and optional preview hosts |
| WIC | On-demand image decoding and scaling without an additional image library |
| Filesystem, volume, device and token APIs | Directory enumeration, permissions, NTFS enumeration, capacity, media changes and eject |
| Registry | Existing per-user folder and drive registration and early --restore-explorer rollback |
| LibArchive with zlib | Existing archive operations and tests. Check actual DLL imports in the installed build |
| Python and project_crawler.py | Only launched on explicit map requests. The supplied C++ wrapper invokes python.exe -I -X utf8, waits up to five minutes on a detached worker and copies the output file via CF_HDROP. Script internals and output parity were unavailable |
| PSAPI and PowerShell | Measurement harness only |

Startup checks rollback before common controls and OLE. Folder reads still use detached tasks with generation checks. Rapid navigation can overlap reads. The watcher uses overlapped directory and parent notifications, infinite idle waits, coalescing and a refresh on overflow. Minimized changes defer refresh until restore. This PC avoids remote capacity probes and refreshes drives on device events. Separate small changes scope enumeration and child-process handles, check drive enumeration failure, restore thread error mode conditionally and handle long executable paths in the map launcher. No renderer change or Python port is justified by the portable index data.

## Measurements actually run

Linux g++ C++20 -O2 -DNDEBUG, five alternating pairs of separate processes, identical synthetic 200,000-row input. The original binary was built and sampled before edits. Medians below use the final paired runs. Each process writes the file before loading, so operating system pages can be warm even on the first load. Linux wchar_t occupies four bytes. Peak RSS includes construction, loading and querying. First hit measures the index API with a one-hit limit for 1999. The broad query collects 190,000 txt matches. These figures exclude filesystem validation, reconciliation, UI and debounce.

| Metric | Original | Updated |
|---|---:|---:|
| File bytes | 17,795,578 | 17,795,578 |
| Peak RSS KiB | 43,392 | 35,972 |
| First load ms | 30.452 | 28.300 |
| Reload ms | 22.411 | 23.051 |
| First hit ms | 0.151 | 0.036 |
| First hit after reload ms | 0.113 | 0.036 |
| Broad query ms | 16.443 | 5.189 |
| Broad query after reload ms | 12.090 | 4.532 |

Reload was slightly slower. Timing varies across runs. These measurements cannot establish Windows Release speed or the reported idle memory figure.

The 21 portable tests in mft_index_test, thumbnail_cache_test, search_dispatch_test, file_op_test and transfer_test passed 100 repeated runs with warnings treated as errors. AddressSanitizer and UndefinedBehaviorSanitizer also passed with leak detection off. LeakSanitizer could not run under tracing. No Win32 build, UI run, Windows leak check or full application benchmark was possible here.

## Windows validation still needed

1. In the full checkout use the existing MSVC x64 Release configuration and LibArchive toolchain. Build FileCrawler, FileCrawlerTests, FileCrawlerWindowTests, FileCrawlerBench and FileCrawlerIndexProbe. Run ctest -C Release --output-on-failure in an interactive desktop. The new tests use the existing source glob. Keep the same compiler, power plan, display scale, volume, antivirus state and permissions on both revisions. Record five medians, separating first launch after reboot from warm runs.
2. Run FileCrawlerIndexProbe on both revisions with the same probe source. Run FileCrawlerBench --review followed by an absolute path to a disposable image to compare 100 directory reads, first walk hits, cached CopyFile throughput, thumbnail and Shell image calls, private bytes, working set, handles and GUI objects. It writes about 800 MiB cumulatively. Use identical fixtures and warm caches. The default bench still includes 100k listing and optional elevated volume enumeration.
3. Run tests/bench/review.ps1 -Exe .\FileCrawler.exe -Folder .\fixture -Operations for each build. Compare input-idle startup, 60-second idle CPU, private bytes, working set and handles. At each prompt repeat 100 operations and restore the same view. Check persistent growth after warm-up. Repeat for navigation, preview toggles and transfers. Time visible first paint, first and final results, navigation and real app transfers separately by recording the same UI actions. Input idle and CopyFile are proxies.
4. Set FC_TRACE_PREVIEW=1 and capture debugger output for Shell activation through DoPreview. Include unsupported formats and compare against the original with equivalent timing instrumentation. Try corrupt files, oversized images with and without embedded thumbnails, rapid scrolling through a large folder, repeated show/hide and closing during decode.
5. Validate real IME composition, Unicode and long paths, light/dark and DPI changes, selection with identical leaf names, rapid edits, Enter, Escape, clear, empty matches, switching and closing tabs before completion, network delays and shutdown. Check non-admin, non-NTFS, denied folders, deletion, rename, filters and damaged caches. Test watcher overflow, minimize/restore, unplug, registration rollback in a disposable profile and map creation with and without Python.


## Patch contents

### Changed

- `CMakeLists.txt`
- `src/app/app.cpp`
- `src/app/app.hpp`
- `src/core/mft_cache.cpp`
- `src/core/mft_cache.hpp`
- `src/core/mft_index.cpp`
- `src/core/mft_index.hpp`
- `src/core/thumbnail_cache.cpp`
- `src/core/thumbnail_cache.hpp`
- `src/platform/directory_reader.cpp`
- `src/platform/mft_search.cpp`
- `src/platform/mft_search.hpp`
- `src/platform/project_crawler.cpp`
- `src/platform/search_messages.hpp`
- `src/platform/this_pc_reader.cpp`
- `src/platform/thumbnail_job.cpp`
- `src/platform/thumbnail_job.hpp`
- `src/platform/usn_reader.cpp`
- `src/platform/usn_reader.hpp`
- `src/platform/walk_search.cpp`
- `src/ui/file_list.cpp`
- `src/ui/file_list.hpp`
- `src/ui/preview_pane.cpp`
- `src/ui/preview_pane.hpp`
- `src/ui/search_box.cpp`
- `src/ui/search_box.hpp`
- `src/ui/thumb_worker.cpp`
- `src/ui/thumb_worker.hpp`
- `tests/bench/bench_main.cpp`
- `tests/thumbnail_cache_test.cpp`
- `tests/thumbnail_job_test.cpp`
- `tests/ui/window_tests.cpp`

### Added

- `docs/batches-10-13.md`
- `src/core/search_dispatch.hpp`
- `tests/bench/index_probe.cpp`
- `tests/bench/review.ps1`
- `tests/live_search_windows_test.cpp`
- `tests/search_dispatch_test.cpp`

