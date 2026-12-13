#pragma once

#include <string>
#include <vector>

#include "core/path.hpp"

namespace fc {

enum class FileOpKind { Copy, Move, Delete, Rename, NewFolder, Undo };

// One restorable file: its original path, and its PIDL as it exists now
// (raw bytes, so it is safe to hand from the worker to the UI thread).
struct UndoItem {
    Path from;
    std::vector<unsigned char> now;
};

struct FileOp {
    FileOpKind kind = FileOpKind::Copy;
    std::vector<Path> sources;
    Path destination;          // target folder for Copy, Move and NewFolder
    std::wstring newName;      // for Rename and NewFolder
    bool toRecycleBin = true;  // for Delete
    FileOpKind undoOf = FileOpKind::Move; // for Undo: what is being undone
    std::vector<UndoItem> undo;           // for Undo
};

} // namespace fc
