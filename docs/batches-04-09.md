# FileCrawler batches 04–09

Apply this patch to the project root after batches 01–03. Preserve the existing app entry point, resources, project crawler, earlier dialogs and tests. There are no file removals. This patch removes the external tar process, ANSI filename restriction, ZIP process timer and old Extract Here / Extract To menu entries.

## Build on Windows

Use MSVC, a current Windows SDK and CMake 3.25 or newer. ZIP support now uses libarchive 3.6 or newer with zlib. Prefer an up-to-date patched build. Only the ZIP reader and writer are registered. No separate archive executable, download at configure time or new project manifest is required.

For a connected machine, use a classic vcpkg installation. In PowerShell, set VCPKG_ROOT to that installation and run the first command below once. For an offline build, prepare this installation on a connected Windows machine of the same architecture and copy the populated vcpkg tree, including its scripts and installed directory. Use the same triplet and set VCPKG_ROOT to the local copy. Start with the second command. The build directory must be new if changing toolchains.

```powershell
& "$env:VCPKG_ROOT\vcpkg.exe" install "libarchive[core]:x64-windows"
cmake -S . -B build-04-09 -A x64 "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build-04-09 --config Release
ctest --test-dir build-04-09 -C Release --output-on-failure
```

Alternatively, supply an installed SDK via CMAKE_PREFIX_PATH with matching headers, import libraries and runtime DLLs. Ship the Release DLLs with the application. The [vcpkg port](https://vcpkg.io/en/package/libarchive) lists zlib as a base dependency. [CMake FindLibArchive](https://cmake.org/cmake/help/latest/module/FindLibArchive.html) supplies the imported target. Do not mix 32-bit and 64-bit libraries.

Libarchive uses a BSD-style two-clause license with file-specific exceptions. Include the upstream [COPYING](https://github.com/libarchive/libarchive/blob/master/COPYING), dependency notices and zlib license with binary distributions. The patch contains no third-party binaries or source. As a size reference only, the Linux libarchive 3.7.4 shared object available during development was 833,536 bytes, excluding its dependencies. Windows DLL sizes, working set and idle CPU remain unmeasured. Measure the actual DLL total on the Release system with the following command.

```powershell
Get-ChildItem build-04-09/Release/*.dll | Measure-Object Length -Sum
```

## Use and handoff

- **Transfers** — Ctrl+J or the right side of the active status bar opens the panel. Use arrows to choose a job, Delete to cancel it, Tab to reach actions and Escape to close. The FIFO has one worker, 16 waiting positions and eight recent outcomes. The active timer samples at 100 ms with a 300 ms display delay and is stopped on completion. A user-opened panel is immediate. The status bar keeps selection text on the left. Non-transfer naming operations retain ProgressDialog.
- **Shell** — Copy, move, recycle and ZIP jobs can wait. Immediate-context actions such as undo, permanent deletion, bin commands and drive eject require the current operation to finish. One-level undo records come from the Shell progress sink. Explicit Replace applies to an individual file. Merge leaves nested decisions and elevation to Windows. Apply to remaining is scoped to one conflict type in one job. Windows owns native restore and controls cancellation after handoff. The application reports the handoff separately. Pause is enabled for archive streams only. Shell percentages refer to the active Shell group. No speed or ETA is estimated.
- **Archives** — Choose Extract… and enter the final directory, Go to browse it, Up for its parent, or select a child. New folder edits the pending path. No folder is written until extraction. The browser lists up to 4,096 subfolders at a time. Direct entry remains available. Open after success only runs on successful completion with an unchanged navigation generation. Creation accepts a full archive path and Store, Fast, Normal or Maximum compression.
- **Limits** — Single-volume, unencrypted Store/Deflate ZIP files only. The directory check caps the index at 16 MiB and 50,000 members. Limits include 64 levels, 4,096 characters per relative path, four million UTF-16 units of member names, 16 GiB per file, 64 GiB expanded total and 1 GiB plus 1,000 times the archive length. Streams use 64 KiB buffers. Reparse points, ambiguous names, links and collisions are rejected. Existing plain directories are allowed. Output files are created exclusively. On failure the incomplete file is marked for deletion through its own handle. Completed files and directories may remain. Extraction is not transactional.
- **Menus** — The command bar owns local popups including right-drag choices. More options requests a Shell context menu on demand. This PC offers Eject for removable and optical media. No sidebar implementation was supplied for independent sidebar eject actions.
- **Properties** — The shared Form hosts native controls. Attribute reads and changes use workers. FolderSizeJob owns its result through join, skips reparse points, and reports incomplete totals. No heap pointer is transferred in a window message.

The new interfaces are in `src/core/transfers.hpp`, `src/core/archive_policy.hpp`, `src/core/zip_directory.hpp`, `src/platform/archive_job.hpp`, `src/ui/transfer_panel.hpp`, `src/ui/operation_dialogs.hpp` and `src/ui/form.hpp`. Keep these with their implementations, modified App, MainWindow, StatusBar, FileOp, OpJob, file operations, progress sink and messages when preparing subsequent batches. Supply `src/ui/sidebar.cpp` and `src/ui/sidebar.hpp` for changes to independent sidebar actions.

## Verification

Portable tests passed for operation defaults, queue limits and ordering, cancellation, pause/resume, member validation, directory bounds, existing layout arithmetic and name checks. A separate Linux libarchive runtime exercise wrote Unicode and empty-directory entries at all four levels and checked the resulting ZIPs. The directory validator also ran against 16 disposable fixtures. These checks do not exercise the Win32 file handles, Shell or user interface.

Run CTest on an interactive Windows desktop. The Windows-only tests include an 8 MiB round trip, existing-file refusal, cancellation, corrupt input, traversal, locked input, conflict skip/cancel, the transfer panel, destination cancellation and closing Properties. For release acceptance, use disposable data and verify the following manually.

1. Check 100%, 150% and 200% DPI, both themes, a narrow window, keyboard navigation, minimize, tab changes, focus, sub-300 ms jobs and closing during a paused archive. Compare CPU, private bytes, working set and USER/GDI handles before and after repeated cycles.
2. Exercise Replace, Skip, Keep both and Merge, with and without applying to remaining items. Check same-volume and cross-volume moves, cancellation during copy, UAC, locked destinations, metadata, undo and redo. Verify the original remains when a move fails. Confirm a different clipboard selection survives a queued move.
3. Test existing destination folders, permission failures, long and Unicode paths, ZIP64, bad CRCs, directory junctions and interrupted archive writes. Verify no pre-existing output changes. Check opening after success and cancellation before start.
4. Drag in from Explorer with both mouse buttons. Test keyboard menus, monitor edges, folder background extensions, Open with, Share and external editors. Check read-only and hidden attributes, inaccessible folders and early Properties close.
5. Use only disposable Recycle Bin entries for restore, restore collisions and permanent removal. Test emptying only in an isolated account with no other deleted items. Verify busy removable media and successful ejection on real hardware.

## Patch contents

### Changed

- `CMakeLists.txt`
- `src/app/app.cpp`
- `src/app/app.hpp`
- `src/core/file_op.hpp`
- `src/core/op_job.hpp`
- `src/platform/clipboard_files.cpp`
- `src/platform/clipboard_files.hpp`
- `src/platform/drive_eject.cpp`
- `src/platform/drop_target.cpp`
- `src/platform/drop_target.hpp`
- `src/platform/file_ops.cpp`
- `src/platform/folder_size_job.cpp`
- `src/platform/folder_size_job.hpp`
- `src/platform/messages.hpp`
- `src/platform/op_progress_sink.hpp`
- `src/ui/command_bar.cpp`
- `src/ui/main_window.cpp`
- `src/ui/properties_dialog.cpp`
- `src/ui/properties_dialog.hpp`
- `src/ui/status_bar.hpp`
- `tests/ui/window_tests.cpp`

### Added

- `docs/batches-04-09.md`
- `src/core/archive_policy.hpp`
- `src/core/transfers.hpp`
- `src/core/zip_directory.hpp`
- `src/platform/archive_job.cpp`
- `src/platform/archive_job.hpp`
- `src/ui/form.cpp`
- `src/ui/form.hpp`
- `src/ui/operation_dialogs.cpp`
- `src/ui/operation_dialogs.hpp`
- `src/ui/transfer_panel.cpp`
- `src/ui/transfer_panel.hpp`
- `tests/archive_test.cpp`
- `tests/transfer_test.cpp`

