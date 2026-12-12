#include <vector>

#include "assert.hpp"
#include "core/mft_index.hpp"

namespace {

constexpr uint64_t kSequence = 0x0007000000000000ull;   // sequence numbers sit in the top 16 bits
constexpr uint64_t kRootRef = 0x0005000000000005ull;

fc::MftRecord record(uint64_t number, uint64_t parentRef, const wchar_t* name, bool isDirectory)
{
    fc::MftRecord result;
    result.ref = kSequence | number;
    result.parentRef = parentRef;
    result.name = name;
    result.attributes = isDirectory ? fc::kDirectoryAttribute : 0x20;
    return result;
}

// C:\Users\Bob\Notes.txt, C:\Users\Bob\other.log, C:\readme.TXT, plus the root itself.
fc::MftIndex sampleIndex()
{
    fc::MftIndex index;
    index.setDrive(L'C');
    fc::MftRecord root = record(5, kRootRef, L".", true);
    root.ref = kRootRef;
    index.add(root);
    index.add(record(10, kRootRef, L"Users", true));
    index.add(record(11, kSequence | 10, L"Bob", true));
    index.add(record(12, kSequence | 11, L"Notes.txt", false));
    index.add(record(13, kSequence | 11, L"other.log", false));
    index.add(record(14, kRootRef, L"readme.TXT", false));
    return index;
}

} // namespace

FC_TEST(mftFullPathThreeLevels)
{
    const fc::MftIndex index = sampleIndex();
    FC_CHECK(index.fullPath(3) == L"C:\\Users\\Bob\\Notes.txt");
    FC_CHECK(index.fullPath(2) == L"C:\\Users\\Bob");
    FC_CHECK(index.fullPath(1) == L"C:\\Users");
    FC_CHECK(index.fullPath(5) == L"C:\\readme.TXT");
}

FC_TEST(mftFullPathRootAndBadIndex)
{
    const fc::MftIndex index = sampleIndex();
    FC_CHECK(index.fullPath(0) == L"C:\\");
    FC_CHECK(index.fullPath(99).empty());
}

FC_TEST(mftFullPathOrphanSitsInRoot)
{
    fc::MftIndex index;
    index.setDrive(L'D');
    index.add(record(20, kSequence | 999, L"lost.bin", false));
    FC_CHECK(index.fullPath(0) == L"D:\\lost.bin");
}

FC_TEST(mftSearchIsCaseInsensitiveSubstring)
{
    const fc::MftIndex index = sampleIndex();
    const std::vector<size_t> txt = index.search(L"TXT", 100);
    FC_CHECK(txt.size() == 2);
    FC_CHECK(txt.size() == 2 && txt[0] == 3 && txt[1] == 5);

    const std::vector<size_t> notes = index.search(L"notes", 100);
    FC_CHECK(notes.size() == 1);
    FC_CHECK(notes.size() == 1 && index.at(notes[0]).name == L"Notes.txt");

    FC_CHECK(index.search(L"nomatch", 100).empty());
    FC_CHECK(index.search(L"", 100).empty());
}

FC_TEST(mftSearchHonoursMaxHits)
{
    const fc::MftIndex index = sampleIndex();
    FC_CHECK(index.search(L"t", 1).size() == 1);
    FC_CHECK(index.search(L"t", 0).empty());
}

FC_TEST(mftIsDirectory)
{
    const fc::MftIndex index = sampleIndex();
    FC_CHECK(index.isDirectory(1));
    FC_CHECK(!index.isDirectory(3));
}
