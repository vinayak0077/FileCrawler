#include <initializer_list>
#include <vector>

#include "assert.hpp"
#include "core/sort.hpp"

namespace {

std::vector<fc::FileEntry> sampleEntries()
{
    const auto entry = [](const wchar_t* name, bool isDirectory) {
        fc::FileEntry result;
        result.name = name;
        result.isDirectory = isDirectory;
        return result;
    };
    return {entry(L"banana", false), entry(L"zeta", true), entry(L"Apple", false),
            entry(L"cherry", false), entry(L"Alpha", true)};
}

bool namesAre(const std::vector<fc::FileEntry>& entries, std::initializer_list<const wchar_t*> expected)
{
    if (entries.size() != expected.size()) {
        return false;
    }
    size_t i = 0;
    for (const wchar_t* name : expected) {
        if (entries[i++].name != name) {
            return false;
        }
    }
    return true;
}

} // namespace

FC_TEST(sortFoldersFirstCaseInsensitiveAsc)
{
    auto entries = sampleEntries();
    fc::sortEntries(entries, {fc::SortColumn::Name, fc::SortDirection::Asc});
    FC_CHECK(namesAre(entries, {L"Alpha", L"zeta", L"Apple", L"banana", L"cherry"}));
}

FC_TEST(sortFoldersFirstCaseInsensitiveDesc)
{
    auto entries = sampleEntries();
    fc::sortEntries(entries, {fc::SortColumn::Name, fc::SortDirection::Desc});
    FC_CHECK(namesAre(entries, {L"zeta", L"Alpha", L"cherry", L"banana", L"Apple"}));
}

FC_TEST(sortWithoutFoldersFirstMixesFoldersAndFilesNewestFirst)
{
    const auto entry = [](const wchar_t* name, bool isDirectory, uint64_t modified) {
        fc::FileEntry result;
        result.name = name;
        result.isDirectory = isDirectory;
        result.modified = modified;
        return result;
    };
    std::vector<fc::FileEntry> entries = {entry(L"old.txt", false, 10), entry(L"folder", true, 20),
                                          entry(L"new.zip", false, 30)};
    fc::sortEntries(entries, {fc::SortColumn::Modified, fc::SortDirection::Desc, false});
    FC_CHECK(namesAre(entries, {L"new.zip", L"folder", L"old.txt"}));
}

FC_TEST(sortFoldersFirstFlagKeepsFoldersOnTop)
{
    auto entries = sampleEntries();
    fc::sortEntries(entries, {fc::SortColumn::Name, fc::SortDirection::Asc, true});
    FC_CHECK(namesAre(entries, {L"Alpha", L"zeta", L"Apple", L"banana", L"cherry"}));
}

FC_TEST(sortWithoutFoldersFirstSortsByNameTogether)
{
    auto entries = sampleEntries();
    fc::sortEntries(entries, {fc::SortColumn::Name, fc::SortDirection::Asc, false});
    FC_CHECK(namesAre(entries, {L"Alpha", L"Apple", L"banana", L"cherry", L"zeta"}));
}
