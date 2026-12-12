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

## License

_Placeholder_
