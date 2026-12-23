#include <chrono>
#include <filesystem>

#include "assert.hpp"
#include "core/folder_tree.hpp"

namespace {

namespace stdfs = std::filesystem;

struct TempDir {
    stdfs::path root;
    TempDir()
    {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        root = stdfs::temp_directory_path() / ("fc_tree_" + std::to_string(stamp));
        stdfs::create_directories(root / "a" / "b" / "c");
        stdfs::create_directories(root / "a" / "d");
        stdfs::create_directories(root / "E");
        stdfs::create_directories(root / "z");
    }
    ~TempDir()
    {
        std::error_code ec;
        stdfs::remove_all(root, ec);
    }
};

} // namespace

FC_TEST(folderTreeLazyExpandCollapseReveal)
{
    TempDir dir;
    int reads = 0;
    fc::FolderTree tree([&reads](const fc::Path& folder, std::vector<std::wstring>& names) {
        ++reads;
        std::error_code ec;
        for (const auto& entry : stdfs::directory_iterator(stdfs::path(folder), ec)) {
            if (entry.is_directory(ec)) {
                names.push_back(entry.path().filename().wstring());
            }
        }
        return !ec;
    });

    tree.setRoots({dir.root.wstring()});
    FC_CHECK(tree.rows().size() == 1);
    FC_CHECK(tree.rows()[0].hasChildren && !tree.rows()[0].loaded);
    FC_CHECK(reads == 0); // nothing is read until a node is expanded

    FC_CHECK(tree.expand(0));
    FC_CHECK(reads == 1);
    FC_CHECK(tree.rows().size() == 4); // root, a, E, z (case-insensitive order)
    FC_CHECK(tree.rows()[1].name == L"a" && tree.rows()[2].name == L"E" && tree.rows()[3].name == L"z");
    FC_CHECK(tree.expand(0) && reads == 1); // already expanded: no second read

    FC_CHECK(tree.expand(1)); // a -> b, d
    FC_CHECK(tree.rows().size() == 6);
    FC_CHECK(tree.rows()[2].name == L"b" && tree.rows()[3].name == L"d");
    FC_CHECK(tree.rows()[4].name == L"E" && tree.rows()[4].parent == 0 && tree.rows()[4].depth == 1);
    FC_CHECK(tree.rows()[2].parent == 1 && tree.rows()[2].depth == 2);

    const int c = tree.revealPath((dir.root / "a" / "b" / "c").wstring() + L"/");
    FC_CHECK(c >= 0 && tree.rows()[c].name == L"c" && !tree.rows()[c].expanded);
    FC_CHECK(tree.pathOf(c) == (dir.root / "a" / "b" / "c").wstring());

    FC_CHECK(tree.expand(c)); // empty folder
    FC_CHECK(!tree.rows()[c].hasChildren);

    tree.collapse(1); // frees b, c, d
    FC_CHECK(tree.rows().size() == 4);
    FC_CHECK(!tree.rows()[1].expanded && !tree.rows()[1].loaded);
    FC_CHECK(tree.rows()[2].name == L"E" && tree.rows()[2].parent == 0);

    FC_CHECK(tree.revealPath((dir.root / "nope").wstring()) == -1);
    FC_CHECK(tree.revealPath(L"Q:\\elsewhere") == -1);
}
