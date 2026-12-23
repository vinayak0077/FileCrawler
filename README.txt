FileCrawler | File list artwork
This release moves the play triangle left by 3 px at 120 px. If the original
icon patch is installed, Apply.cmd uses Center.patch to update only the header.
To undo only that adjustment use git apply -R Center.patch.

Extract the files directly beside the project CMakeLists.txt. Run Apply.cmd
with Git for Windows installed, then rebuild FileCrawler as usual.
Keep the assets/icons folders, including 128, accessible to the app.
To undo the changes before further edits, run git apply -R FileCrawler.patch
from the same folder.

The patch edits src/ui/file_list.cpp and adds src/ui/file_art.hpp.
It leaves the PNGs, navigation icons, thumbnails and global accent intact.
The file list requests the next available size, up to 128 px, and resamples
in premultiplied alpha. Above 128 px, pack detail remains source limited.
Audio and video use thin silver strokes at display resolution. The small
play glyph fills below 32 px for readability. Selection and focus colors
blend the current theme's background and text.

Checked against the saved Sidebar-Session file_list.cpp. The supplied map
references a slightly longer version. If Git reports a mismatch, retain
your version and compare the patch with your current file. No Windows build
was run. Verify tile, list and details modes at your usual display scaling.
Media-Preview.png shows the actual renderer output. Optional C++17 test
from the project root (GCC) runs with
g++ -std=c++17 -I. test_art.cpp -o check_art
./check_art > preview.ppm
