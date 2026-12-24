FileCrawler Windows x64 release kit

This is a developer tool. Give users only the finished portable ZIP.
Use your current C++ ProjectCrawler checkout. Place the extracted kit so
that CMakeLists.txt and the FileCrawler-Full folder are siblings.
Do not merge it with an existing folder containing personal files.
The kit regenerates its own work directory contents and replaces its output ZIP.

Build on Windows with Visual Studio 2022 or compatible Build Tools,
Desktop development with C++, Windows SDK and CMake 3.25+ on PATH.
Run Build.cmd. Use a Visual Studio CMake generator (the Windows default
with VS installed). If CMAKE_GENERATOR is set to Ninja, clear it first.
If CMake is missing try Developer Command Prompt for VS.

The tool requests static MSVC runtime linking, scans for common runtime
names, copies assets and checks extracted files against their originals.
The scan is a precaution and can flag strings unrelated to imports.
It cannot detect every dependency. No signing or publishing is done.

Before publishing
1. Test output/FileCrawler-Windows-x64.zip in Windows Sandbox or a clean
   x64 Windows PC without your source folder. Extract all files.
2. Launch FileCrawler.exe as a standard user. Check icons, folder navigation,
   preview, creation and extraction of a test ZIP and ProjectCrawler map
   generation on a disposable sample folder. Try launching via a shortcut.
3. If Windows reports a missing DLL, inspect dependencies in Developer
   Command Prompt using dumpbin /dependents FileCrawler.exe. Do not copy
   Windows system DLLs into your package.
4. Keep this kit's work/ and output/ out of Git. Review git status and
   commit and push the current source and assets. Verify the commit on GitHub.
5. At https://github.com/vinayak0077/FileCrawler/releases/new create a new
   unused tag targeting that commit. Attach the output ZIP and optional
   .sha256 file. Publish as latest after testing. Keep the asset name
   stable to reuse the following link in your README across updates.
   https://github.com/vinayak0077/FileCrawler/releases/latest/download/FileCrawler-Windows-x64.zip

Build.cmd requires Git and internet for first setup. It looks for vcpkg in VCPKG_ROOT, previous build caches and common locations. If necessary it downloads and bootstraps Microsoft vcpkg in %LOCALAPPDATA%\FileCrawlerBuild. This directory also caches the separate static dependency installation. Keep the entire kit together.
