# FileCrawler Pro

This is a source update. Back up your working tree, then merge the contents of this ZIP into the folder containing CMakeLists.txt. Keep the existing build directory and LibArchive toolchain. Rebuild with your existing MSVC configuration. For a Visual Studio Release build configured in build-x64, run these commands from the project root.

```powershell
cmake -S . -B build-x64
cmake --build build-x64 --config Release --target FileCrawler FileCrawlerSceneTests FileCrawlerWindowTests
ctest --test-dir build-x64 -C Release -R "FileCrawler(Scene|Window)Tests" --output-on-failure
```

The window test needs an interactive Windows desktop. The scene test can also run independently with a C++20 compiler.

## Settings and controls

Open Settings, then Performance. FileCrawler Pro is the only version switch. Turning it off restores the single-pane interface and stops the visual effects. Existing scene preferences carry over. The four new switches start off so you can choose each one separately.

- Split view opens a second file list with its own editable path, Up and Refresh controls. On narrow windows the second address moves above the right file list. If there is room for less than 384 logical pixels across both lists, FileCrawler temporarily hides the right pane. Widen the window or close Preview to bring it back.
- Frosted glass requests the Windows acrylic window material on supported systems. The tabs, command bar and sidebar use a softly tinted finish. Windows version and transparency settings affect the result.
- Smooth transitions fades in folders, tabs that change folders, and file view changes. Windows animation preferences take priority.
- Background depth gently shifts the active artwork with the pointer. Turn on Animated background to see it. The file rows stay still.

Choose a background by clicking the current scene name. Use the teal sliders to change opacity, speed and size. The four frame rate choices range from Save power to Extra smooth.

## Using the right pane

The right pane starts in the current folder or your Windows profile. Click its path or press Ctrl+L from the right list to type another location. Double-click to open a folder, use Backspace to go up and F5 to reload. Drag files between panes, or use Ctrl+C, Ctrl+X and Ctrl+V. The right-click menu includes clipboard actions.

The main toolbar, search, sidebar, tabs, animated background and session history belong to the left pane. The right pane browses regular file-system folders and keeps its location during this window session. Use the left pane for renaming, deleting, searching or browsing the Recycle Bin.

## Windows checks

Try an empty folder and a populated folder side by side. Copy a disposable test file between them. Check both panes after switching themes, resizing, using Preview and returning from Settings. Restart to check preferences. The new Windows tests cover switching Pro on and off, the four feature switches and narrow-window behaviour.
