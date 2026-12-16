#pragma once

#include <string>
#include <vector>

#include "core/path.hpp"

namespace fc {

enum class FileOpKind { Copy, Move, Delete, Rename, NewFolder, NewFile, Undo, Restore, Purge };

// One restorable file: its original path, and its PIDL as it exists now
// (raw bytes, so it is safe to hand from the worker to the UI thread).
struct UndoItem {
    Path from;
    std::vector<unsigned char> now;
};

struct FileOp {
    FileOpKind kind = FileOpKind::Copy;
    std::vector<Path> sources; // Restore and Purge: original paths of Recycle Bin items; empty = every item
    Path destination;          // target folder for Copy, Move, NewFolder and NewFile
    std::wstring newName;      // for Rename, NewFolder and NewFile (NewFile adds " (2)" etc. if taken)
    std::vector<std::wstring> newNames; // Rename only: one name per source; empty = all use newName (single)
    bool toRecycleBin = true;  // for Delete
    FileOpKind undoOf = FileOpKind::Move; // for Undo: what is being undone
    std::vector<UndoItem> undo;           // for Undo
};

} // namespace fc