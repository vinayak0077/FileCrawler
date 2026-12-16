#pragma once

#include <vector>

#include "core/file_entry.hpp"

namespace fc {

enum class SortColumn { Name, Size, Modified, Type, Created }; // values are also the Details column ids
enum class SortDirection { Asc, Desc };

struct SortSpec {
    SortColumn column = SortColumn::Name;
    SortDirection direction = SortDirection::Asc;
    bool foldersFirst = true; // false: folders and files are sorted together
};

// With spec.foldersFirst, folders come first; ties on the sort column fall back to a case-insensitive name compare.
void sortEntries(std::vector<FileEntry>& entries, SortSpec spec);

} // namespace fc