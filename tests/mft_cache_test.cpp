#include <windows.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "assert.hpp"
#include "core/mft_cache.hpp"
#include "core/mft_index.hpp"

namespace {

std::wstring tempFile(const wchar_t* name)
{
    wchar_t folder[MAX_PATH] = {};
    const DWORD length = GetTempPathW(MAX_PATH, folder);
    return std::wstring(folder, length) + L"FileCrawler_" + std::to_wstring(GetCurrentProcessId()) +
           L"_" + name;
}

fc::MftIndex sampleIndex()
{
    fc::MftIndex index;
    index.setDrive(L'E');
    fc::MftRecord first;
    first.ref = 0x0005000000000005ull;
    first.parentRef = first.ref;
    first.name = L".";
    first.attributes = fc::kDirectoryAttribute;
    index.add(first);
    fc::MftRecord second;
    second.ref = 0x0003000000000042ull;
    second.parentRef = first.ref;
    second.name = L"na\u00EFve \u65E5\u672C.txt";
    second.attributes = 0x20;
    index.add(second);
    return index;
}

} // namespace

FC_TEST(mftCacheRoundTrip)
{
    const std::wstring file = tempFile(L"roundtrip.fcmft");
    const fc::MftIndex index = sampleIndex();

    auto saved = fc::MftCache::save(index, file);
    FC_CHECK(saved.ok());

    auto loaded = fc::MftCache::load(file);
    FC_CHECK(loaded.ok());
    if (loaded.ok()) {
        const bool same = loaded.value() == index;
        FC_CHECK(same);
        FC_CHECK(loaded.value().fullPath(1) == index.fullPath(1));
    }
    DeleteFileW(file.c_str());
}

FC_TEST(mftCacheEmptyIndex)
{
    const std::wstring file = tempFile(L"empty.fcmft");
    fc::MftIndex index;
    index.setDrive(L'C');
    FC_CHECK(fc::MftCache::save(index, file).ok());
    auto loaded = fc::MftCache::load(file);
    FC_CHECK(loaded.ok());
    if (loaded.ok()) {
        FC_CHECK(loaded.value().size() == 0);
    }
    DeleteFileW(file.c_str());
}

FC_TEST(mftCacheRejectsMissingAndGarbage)
{
    const std::wstring missing = tempFile(L"missing.fcmft");
    DeleteFileW(missing.c_str());
    FC_CHECK(!fc::MftCache::load(missing).ok());

    const std::wstring garbage = tempFile(L"garbage.fcmft");
    {
        std::ofstream out(std::filesystem::path(garbage), std::ios::binary);
        out << "this is not an index file";
    }
    FC_CHECK(!fc::MftCache::load(garbage).ok());
    DeleteFileW(garbage.c_str());
}
