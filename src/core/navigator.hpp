#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "core/path.hpp"

namespace fc {

class Navigator {
public:
    // Adds path after the current entry and drops forward history. Visiting the current path is a no-op.
    void visit(Path path);

    bool canBack() const;
    bool canForward() const;

    // Move through history and return the new current path; they do nothing at either end.
    Path back();
    Path forward();
    Path current() const;

    // Parent folder; nullopt for a root such as C:\ or \\server\share.
    static std::optional<Path> parent(const Path& path);

private:
    std::vector<Path> history_;
    size_t index_ = 0;
};

} // namespace fc
