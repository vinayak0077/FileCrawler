# FileCrawler

A lightweight Windows file manager written in C++20 with Win32 and COM, with no third-party libraries.

## Screenshots

_Placeholder: main window_

_Placeholder: dark theme_

## Features

- Virtual file list with column sorting
- Tabs, address bar, back, forward and up
- Copy, move, delete, rename and new folder, with progress and cancel
- Drag and drop within the app, with Explorer and onto tabs
- Filename search, with an NTFS MFT index for faster results
- Thumbnails and a preview pane (F3)
- Properties dialog (Alt+Enter)
- Light and dark themes

## Requirements

Windows, Visual Studio 2022 (or its Build Tools) with the C++ workload, and CMake 3.25+.

## Build with CMake

```
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

The app is built as `build\Release\FileCrawler.exe`.

## Build with Visual Studio

Choose **Open a local folder**, select the project folder, pick a Release configuration and build.

## Fast search

Reading the MFT needs administrator rights and an NTFS drive. Run FileCrawler as administrator
and press Ctrl+Shift+I to build the index. Otherwise search walks the folders.

## Settings

To use the dark theme, put `theme=dark` in `%APPDATA%\FileCrawler\settings.ini` and restart.

## Performance (informal tests)

![FileCrawler vs File Explorer](docs/benchmark.png)

| Test (lower is better) | FileCrawler | File Explorer | Difference |
|---|---|---|---|
| Open a folder with 50,000 files | 256 ms | 1006 ms | 3.9× faster |
| Memory | about 2 MB | about 97 MB | about 50× less |
| CPU time to open `System32` | 0.16 s | 1.36 s | 8.5× less |

> **Note:** these are not benchmark scores and should not be strongly trusted. A person ran them by hand, on one PC, with very few runs.

### How each test was done

- **Speed:** a PowerShell script pressed Enter on a typed folder path and timed until the window stopped changing. The folder held 50,000 empty `.txt` files. Values are the middle of 3 runs (FileCrawler: 249, 257, 256 ms; Explorer: 986, 1095, 1006 ms).
- **Memory:** Task Manager, "Memory (active private working set)", with `C:\Windows\System32` open. `explorer.exe` also runs the taskbar and desktop, so Explorer's value is only the increase after opening its window. One run.
- **CPU:** CPU time used by each app's process over a 20-second window while opening `C:\Windows\System32`. One run.

Earlier speed attempts on `System32` gave much slower times (FileCrawler 5.7 s, Explorer 3.3 s, one run each). The cause was not confirmed.

## License

_Placeholder_
