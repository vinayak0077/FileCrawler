#pragma once

#include <string>
#include <vector>

#include "core/path.hpp"

namespace fc {

enum class FileOpKind { Copy, Move, Delete, Rename, NewFolder };

struct FileOp {
    FileOpKind kind = FileOpKind::Copy;
    std::vector<Path> sources;
    Path destination;          // target folder for Copy, Move and NewFolder
    std::wstring newName;      // for Rename and NewFolder
    bool toRecycleBin = true;  // for Delete
};

} // namespace fc
