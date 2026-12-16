#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/path.hpp"

namespace fc {

// One row of the sidebar tree. Paths are not stored: pathOf() rebuilds them from the parent chain.
// Roots keep their full path (e.g. L"C:\\") in `name`.
struct FolderNode {
    std::wstring name;
    int parent = -1;
    uint16_t depth = 0;
    bool expanded = false;
    bool hasChildren = true; // optimistic until the node has been loaded
    bool loaded = false;
};

// Nodes are kept in display order, and a collapsed node has no children in the vector.
// So rows() is already the list of visible rows, and a node's subtree is the run after it with greater depth.
class FolderTree {
public:
    // Fills `names` with the sub-folder names of `folder` (folders only). Returns false on failure.
    using Loader = std::function<bool(const Path& folder, std::vector<std::wstring>& names)>;

    explicit FolderTree(Loader loader) : loader_(std::move(loader)) {}

    void setRoots(const std::vector<Path>& roots);
    bool expand(int index);   // reads the directory once; false if the read failed
    void collapse(int index); // frees the whole subtree
    bool toggle(int index);
    int revealPath(const Path& path); // expands down to `path`, returns its row or -1
    Path pathOf(int index) const;

    const std::vector<FolderNode>& rows() const { return nodes_; }

private:
    int subtreeEnd(int index) const;

    Loader loader_;
    std::vector<FolderNode> nodes_;
};

} // namespace fc
