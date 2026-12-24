# FileCrawler

[![Download FileCrawler](https://img.shields.io/badge/Download-Windows%20x64-0078D4?style=for-the-badge&logo=windows)](https://github.com/vinayak0077/FileCrawler/releases/latest/download/FileCrawler-Windows-x64.zip)

A lightweight Windows file manager built with C++20, Win32 and COM. Browse two folders side by side, preview files, manage archives and turn a source folder into a searchable Markdown map with **ProjectCrawler**.

[Windows releases](https://github.com/vinayak0077/FileCrawler/releases) · [ProjectCrawler](#projectcrawler) · [Build from source](#build-from-source) · [Report a bug](https://github.com/vinayak0077/FileCrawler/issues)

## Run on Windows x64

1. Open [Releases](https://github.com/vinayak0077/FileCrawler/releases) and look under **Assets** for `FileCrawler-Windows-x64.zip`.
2. Choose **Extract All** and keep the extracted files together.
3. Launch `FileCrawler.exe`. To put it on your desktop, create a shortcut so the executable stays beside its assets.

If the Windows ZIP is missing, that release has no packaged build. GitHub’s **Code → Download ZIP** gives you the source tree.

## What you can do

| Task | How FileCrawler helps |
| --- | --- |
| Browse large folders | Sort a virtual file list, switch tabs or open two locations in split view. |
| Move files | Drag between tabs or Windows Explorer and FileCrawler. Track transfers and cancel operations in progress. |
| Inspect files | View thumbnails, toggle the preview pane with **F3** or open properties with **Alt+Enter**. |
| Find files | Search by filename or build an index for an NTFS drive. |
| Manage archives | Create and extract archives using LibArchive. |
| Explore a codebase | Generate a Markdown map of a project from the toolbar. |

## ProjectCrawler

Open a project folder and select the **spider icon** in the command bar. ProjectCrawler scans the folder and generates a Markdown map. Copy the result to the clipboard or keep the map as a file. The integrated C++ version runs without a separate Python installation.

For example, if you want to change how FileCrawler extracts archives, search the map for `unpack`. The entry points to `src/platform/archive_job.cpp` and lists the functions it calls. You can follow those references before opening the source.

The map includes paths, symbols and relationships between files. Review it before sharing a private project.

## Search and appearance

**Indexed search** requires an NTFS drive and administrator privileges to read the Master File Table (MFT). To build the index, run FileCrawler as administrator and press **Ctrl+Shift+I**. Regular filename search walks the folders and works without an index.

**Dark mode** can be enabled by setting `theme=dark` in `%APPDATA%\FileCrawler\settings.ini` and restarting FileCrawler.

## Build from source

These steps apply to the C++ ProjectCrawler version with LibArchive support. Earlier revisions may have different dependencies.

You’ll need Windows x64, Visual Studio 2022 or Build Tools with **Desktop development with C++** and the Windows SDK, CMake 3.25+, Git and LibArchive 3.6 or newer.

### Build a portable ZIP

If you have the **FileCrawler-Full** release kit, place its folder beside the project’s `CMakeLists.txt` and run `FileCrawler-Full\Build.cmd`. It looks for vcpkg, downloads it if needed and requests static x64 dependencies. The first build needs internet access and can take several minutes.

After a successful build, find the ZIP and its SHA-256 checksum in `FileCrawler-Full\output\`. Test the extracted ZIP on a clean Windows machine before publishing.

### Build and test manually

With a standalone vcpkg checkout in classic mode, run the following in PowerShell from the project root. Adjust the first line if vcpkg is installed elsewhere.

```powershell
$env:VCPKG_ROOT = 'C:\vcpkg'
& "$env:VCPKG_ROOT\vcpkg.exe" install 'libarchive[lzma,bzip2,zstd]:x64-windows-static'

cmake -S . -B build-static -G "Visual Studio 17 2022" -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static `
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded

cmake --build build-static --config Release --parallel 4
ctest --test-dir build-static -C Release --output-on-failure
```

The application builds to `build-static\Release\FileCrawler.exe`. If CMake cannot find LibArchive, check that the install and configure commands use the same vcpkg checkout and triplet. Use a fresh build directory when switching toolchains.

## Performance notes

These measurements came from an earlier build on one PC. They describe individual test runs and may differ from the current release.

| Measurement | FileCrawler | Windows File Explorer |
| --- | ---: | ---: |
| Open a folder containing 50,000 empty text files | 256 ms | 1,006 ms |
| Active private working set in `System32` | ~2 MB | ~97 MB increase |
| CPU time over 20 seconds while opening `System32` | 0.16 s | 1.36 s |

<details>
<summary>Test method and limitations</summary>

- **Folder opening.** A PowerShell script timed the interval from pressing Enter on a typed path until the window stopped changing. The table shows the median of three runs. FileCrawler took 249, 257 and 256 ms. Explorer took 986, 1,095 and 1,006 ms.
- **Memory.** Task Manager recorded one sample with `C:\Windows\System32` open. Explorer also hosts the desktop and taskbar, so its figure is the increase after opening the window. FileCrawler’s figure is its process total for that metric.
- **CPU.** Task Manager recorded the change in process CPU time over one 20-second interval.
- **Variation.** An earlier single run opening `System32` took 5.7 seconds in FileCrawler and 3.3 seconds in Explorer. The cause of the difference was unresolved.

</details>

## Report a bug

[Open an issue](https://github.com/vinayak0077/FileCrawler/issues/new) with your Windows version, FileCrawler release or commit, steps to reproduce, and what happened. For build problems, include the first CMake or compiler error. Remove private paths and filenames before sharing logs.
