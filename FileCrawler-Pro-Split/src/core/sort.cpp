#include "core/sort.hpp"

#include <algorithm>
#include <cwctype>
#include <string_view>

namespace fc {

namespace {

// shortcut: towlower in the C locale folds ASCII only; switch to a platform comparer if non-ASCII order matters.
int compareNoCase(std::wstring_view a, std::wstring_view b)
{
    const size_t length = std::min(a.size(), b.size());
    for (size_t i = 0; i < length; ++i) {
        const wint_t left = std::towlower(a[i]);
        const wint_t right = std::towlower(b[i]);
        if (left != right) {
            return left < right ? -1 : 1;
        }
    }
    return (a.size() > b.size()) - (a.size() < b.size());
}

int compareNumbers(uint64_t a, uint64_t b)
{
    return (a > b) - (a < b);
}

std::wstring_view extensionOf(std::wstring_view name)
{
    const size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring_view::npos || dot == 0) {
        return {};
    }
    return name.substr(dot + 1);
}

} // namespace

void sortEntries(std::vector<FileEntry>& entries, SortSpec spec)
{
    std::sort(entries.begin(), entries.end(), [spec](const FileEntry& a, const FileEntry& b) {
        if (spec.foldersFirst && a.isDirectory != b.isDirectory) {
            return a.isDirectory;
        }

        int order = 0;
        switch (spec.column) {
        case SortColumn::Name:
            break;
        case SortColumn::Size:
            order = compareNumbers(a.size, b.size);
            break;
        case SortColumn::Modified:
            order = compareNumbers(a.modified, b.modified);
            break;
        case SortColumn::Type:
            order = compareNoCase(extensionOf(a.name), extensionOf(b.name));
            break;
        case SortColumn::Created:
            order = compareNumbers(a.created, b.created);
            break;
        }
        if (order == 0) {
            order = compareNoCase(a.name, b.name);
        }
        return spec.direction == SortDirection::Asc ? order < 0 : order > 0;
    });
}

} // namespace fc