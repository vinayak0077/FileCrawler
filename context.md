# FileCrawler Context

PROJECT: FileCrawler, a lightweight Windows file manager.
LANGUAGE: C++20, MSVC, CMake 3.25+. Win32 and COM only. No third-party libraries.
Use the names and conventions below exactly. Do not invent new names for existing things.

## Reply Format
- Keep replies brief. Output only the file paths and code, plus at most one sentence of notes.
- No explanations, summaries, or next-step suggestions unless I ask.
- Before each file, write its path in the project, for example: `src/core/result.hpp`.
- deliver complete files, not snippets.

## Specs
- Core code: no exceptions, no windows.h, returns fc::Result<T>.
- Never create one UI object per file. Use the virtual ListView (LVS_OWNERDATA).
- Disk work runs on worker threads. The UI thread never waits on I/O.
- Thumbnails and sizes are lazy and cached.
- Store file data once. Views reference indices, not copies.
- Only the UI thread touches controls. Workers post WM_FC_JOB_DONE or WM_FC_PROGRESS.
- Done means: compiles in Release at /W4 with no warnings, and the Part's acceptance check passes.

## Conventions
- Namespace fc. Types PascalCase, functions camelCase, members camelCase_, constants kPascalCase.
- Files snake_case.hpp / .cpp. Layers: src/core, src/platform, src/ui, src/app.
- Strings are std::wstring. Build with UNICODE and _UNICODE.

## Key terms
Result<T>, Error, Path, FileEntry, Listing, SortSpec, FileList, Tab, TabSet,
Navigator, AddressBar, FileOp, OpJob, DirectoryReader, FileOps, DragSource,
DropTarget, SearchEngine, WalkSearch, MftIndex, UsnReader, ThumbnailCache, Settings.

## Interfaces
(Add public signatures here after each Part, only if a later Part needs them.)