#ifdef _WIN32
#include "assert.hpp"
#include "platform/mft_search.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <vector>

FC_TEST(snapshotReconcilesRenamesAndDeletes)
{
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("fc-live-" + std::to_string(std::random_device{}()));
    if (!fs::create_directory(dir)) { FC_CHECK(false); return; }
    struct Cleanup { fs::path root; ~Cleanup() { std::error_code ec; fs::remove_all(root, ec); } } cleanup{dir};
    const auto old = dir / "old.txt", gone = dir / "gone.txt", keep = dir / "keep.txt";
    for (const auto& p : {old, gone, keep}) std::ofstream(p).put('x');
    auto index = std::make_shared<fc::MftIndex>();
    index->setDrive(static_cast<wchar_t>(std::towupper(dir.native().front())));
    uint64_t parent = 5;
    for (const auto& part : dir.relative_path()) {
        index->add({parent + 1, parent, part.native(), fc::kDirectoryAttribute});
        ++parent;
    }
    auto ref = parent;
    for (const auto& p : {old, gone, keep}) index->add({++ref, parent, p.filename().native(), 32});
    auto slot = std::make_shared<fc::platform::MftIndexSlot>(index->drive());
    slot->set(index);
    fs::rename(old, dir / L"\u65e5.txt");
    fs::remove(gone);
    fc::platform::MftSearch search(slot);
    std::vector<fc::Path> names;
    search.search(dir.native(), L".TXT", [&](const auto& e) { names.push_back(e.name); });
    FC_CHECK(names.size() == 2);
    for (const auto& name : names) FC_CHECK(name == L"keep.txt" || name == L"\u65e5.txt");
    FC_CHECK(names.size() == 2 && names[0] != names[1]);
    fc::platform::WalkSearch walk;
    walk.search((dir / "absent").native(), L"txt", [](const auto&) { FC_CHECK(false); });
}
#endif
