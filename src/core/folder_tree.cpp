#include "core/folder_tree.hpp"

#include <algorithm>
#include <cwctype>

namespace fc {

namespace {

#ifdef _WIN32
constexpr wchar_t kSep = L'\\';
#else
constexpr wchar_t kSep = L'/';
#endif

bool isSep(wchar_t c)
{
    return c == L'\\' || c == L'/';
}

bool equalNoCase(const wchar_t* a, const wchar_t* b, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) {
            return false;
        }
    }
    return true;
}

bool lessNoCase(const std::wstring& a, const std::wstring& b)
{
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        const wint_t x = std::towlower(a[i]);
        const wint_t y = std::towlower(b[i]);
        if (x != y) {
            return x < y;
        }
    }
    return a.size() < b.size();
}

std::wstring stripTrailingSeps(std::wstring s)
{
    while (!s.empty() && isSep(s.back())) {
        s.pop_back();
    }
    return s;
}

} // namespace

void FolderTree::setRoots(const std::vector<Path>& roots)
{
    nodes_.clear();
    nodes_.reserve(roots.size() + 32);
    for (const Path& root : roots) {
        FolderNode node;
        node.name = root;
        nodes_.push_back(std::move(node));
    }
}

int FolderTree::subtreeEnd(int index) const
{
    const int count = static_cast<int>(nodes_.size());
    const uint16_t depth = nodes_[index].depth;
    int end = index + 1;
    while (end < count && nodes_[end].depth > depth) {
        ++end;
    }
    return end;
}

Path FolderTree::pathOf(int index) const
{
    std::vector<int> chain;
    for (int i = index; i >= 0; i = nodes_[i].parent) {
        chain.push_back(i);
    }
    Path out = nodes_[chain.back()].name;
    for (size_t k = chain.size() - 1; k-- > 0;) {
        if (!out.empty() && !isSep(out.back())) {
            out += kSep;
        }
        out += nodes_[chain[k]].name;
    }
    return out;
}

bool FolderTree::expand(int index)
{
    if (index < 0 || index >= static_cast<int>(nodes_.size())) {
        return false;
    }
    if (nodes_[index].expanded) {
        return true;
    }

    std::vector<std::wstring> names;
    if (!loader_ || !loader_(pathOf(index), names)) {
        nodes_[index].loaded = true;
        nodes_[index].hasChildren = false;
        return false;
    }
    std::sort(names.begin(), names.end(), lessNoCase);

    const int added = static_cast<int>(names.size());
    const uint16_t childDepth = static_cast<uint16_t>(nodes_[index].depth + 1);

    // Rows after the insert point shift down by `added`, so parents that point past `index` shift too.
    for (size_t i = index + 1; i < nodes_.size(); ++i) {
        if (nodes_[i].parent > index) {
            nodes_[i].parent += added;
        }
    }

    std::vector<FolderNode> kids(added);
    for (int i = 0; i < added; ++i) {
        kids[i].name = std::move(names[i]);
        kids[i].parent = index;
        kids[i].depth = childDepth;
    }
    nodes_.insert(nodes_.begin() + index + 1,
                  std::make_move_iterator(kids.begin()), std::make_move_iterator(kids.end()));

    nodes_[index].loaded = true;
    nodes_[index].expanded = true;
    nodes_[index].hasChildren = added > 0;
    return true;
}

void FolderTree::collapse(int index)
{
    if (index < 0 || index >= static_cast<int>(nodes_.size()) || !nodes_[index].expanded) {
        return;
    }

    const int end = subtreeEnd(index);
    const int removed = end - (index + 1);
    nodes_.erase(nodes_.begin() + index + 1, nodes_.begin() + end);

    for (size_t i = index + 1; i < nodes_.size(); ++i) {
        if (nodes_[i].parent > index) {
            nodes_[i].parent -= removed;
        }
    }

    nodes_[index].expanded = false;
    nodes_[index].loaded = false; // next expand re-reads the folder, so the tree never goes stale
    nodes_[index].hasChildren = true;

    if (nodes_.capacity() > nodes_.size() * 2 + 64) {
        nodes_.shrink_to_fit();
    }
}

bool FolderTree::toggle(int index)
{
    if (index < 0 || index >= static_cast<int>(nodes_.size())) {
        return false;
    }
    if (nodes_[index].expanded) {
        collapse(index);
        return true;
    }
    return expand(index);
}

int FolderTree::revealPath(const Path& path)
{
    const Path p = stripTrailingSeps(path);

    int cur = -1;
    size_t pos = 0;
    for (int i = 0; i < static_cast<int>(nodes_.size()); ++i) {
        if (nodes_[i].depth != 0) {
            continue;
        }
        const Path root = stripTrailingSeps(nodes_[i].name);
        if (p.size() >= root.size() && equalNoCase(p.data(), root.data(), root.size()) &&
            (p.size() == root.size() || isSep(p[root.size()]))) {
            cur = i;
            pos = root.size();
            break;
        }
    }
    if (cur < 0) {
        return -1;
    }

    while (pos < p.size()) {
        while (pos < p.size() && isSep(p[pos])) {
            ++pos;
        }
        size_t end = pos;
        while (end < p.size() && !isSep(p[end])) {
            ++end;
        }
        if (end == pos) {
            break;
        }

        if (!expand(cur)) {
            return -1;
        }

        const int count = static_cast<int>(nodes_.size());
        const uint16_t childDepth = static_cast<uint16_t>(nodes_[cur].depth + 1);
        int found = -1;
        for (int j = cur + 1; j < count && nodes_[j].depth > nodes_[cur].depth; ++j) {
            const std::wstring& name = nodes_[j].name;
            if (nodes_[j].depth == childDepth && name.size() == end - pos &&
                equalNoCase(name.data(), p.data() + pos, name.size())) {
                found = j;
                break;
            }
        }
        if (found < 0) {
            return -1;
        }
        cur = found;
        pos = end;
    }
    return cur;
}

} // namespace fc
