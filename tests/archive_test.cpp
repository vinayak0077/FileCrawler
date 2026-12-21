#include "assert.hpp"
#include "platform/archive_job.hpp"
#include "platform/folder_size_job.hpp"
#include "platform/file_ops.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <array>
#include <archive.h>
#include <archive_entry.h>

namespace {
namespace fs = std::filesystem;
using namespace fc;
struct Temp {
    fs::path root = fs::temp_directory_path() / (L"FileCrawler-" + std::to_wstring(std::random_device{}()));
    bool owned = fs::create_directory(root);
    ~Temp() { std::error_code ec; if (owned) fs::remove_all(root, ec); }
};

FC_TEST(ArchiveRoundTripAndExistingOutput)
{
    Temp temp;
    FC_CHECK(temp.owned);
    if (!temp.owned) return;
    auto tree = temp.root / L"Files \u0928\u092f\u093e";
    fs::create_directories(tree / L"empty");
    std::array<char, 65536> block{};
    std::ofstream data(tree / "large.bin", std::ios::binary);
    for (int i = 0; i < 128; ++i) data.write(block.data(), block.size());
    data.close();
    FileOp zip;
    zip.kind = FileOpKind::Zip;
    zip.sources = {tree.native()};
    zip.destination = (temp.root / "archive name.zip").native();
    OpJob packed;
    FC_CHECK(platform::runArchive(zip, packed).ok());
    OpJob duplicate;
    FC_CHECK(!platform::runArchive(zip, duplicate).ok());
    FileOp extract;
    extract.kind = FileOpKind::Extract;
    extract.sources = {zip.destination};
    extract.destination = (temp.root / "output").native();
    fs::create_directory(extract.destination);
    OpJob unpacked;
    FC_CHECK(platform::runArchive(extract, unpacked).ok());
    auto out = fs::path(extract.destination) / tree.filename();
    FC_CHECK(fs::is_directory(out / "empty"));
    std::error_code ec;
    FC_CHECK(fs::file_size(out / "large.bin", ec) == 8388608);
    OpJob collision;
    FC_CHECK(!platform::runArchive(extract, collision).ok());
    OpJob cancelled;
    cancelled.stop();
    extract.destination = (temp.root / "cancelled").native();
    FC_CHECK(!platform::runArchive(extract, cancelled).ok());
    FC_CHECK(!fs::exists(extract.destination));
    std::ofstream(fs::path(zip.destination), std::ios::binary) << "not a ZIP";
    OpJob corrupt;
    FC_CHECK(!platform::runArchive(extract, corrupt).ok());
    FC_CHECK(!fs::exists(extract.destination));
    platform::FolderSizeJob size;
    size.start(tree.native(), nullptr, WM_APP + 67);
    size.stop();
}

FC_TEST(ArchiveContainment)
{
    Temp temp;
    if (!temp.owned) { FC_CHECK(false); return; }
    const auto path = temp.root / "bad.zip";
    auto* w = archive_write_new();
    archive_write_set_format_zip(w);
    FC_CHECK(archive_write_open_filename_w(w, path.c_str()) == ARCHIVE_OK);
    auto* e = archive_entry_new();
    archive_entry_set_pathname(e, "../outside.txt");
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_size(e, 1);
    FC_CHECK(archive_write_header(w, e) == ARCHIVE_OK);
    archive_write_data(w, "x", 1);
    archive_entry_free(e);
    archive_write_close(w);
    archive_write_free(w);
    FileOp op;
    op.kind = FileOpKind::Extract;
    op.sources = {path.native()};
    op.destination = (temp.root / "target").native();
    OpJob job;
    FC_CHECK(!platform::runArchive(op, job).ok());
    FC_CHECK(!fs::exists(temp.root / "outside.txt"));
}

FC_TEST(ConflictsAndCancelledMovesLeaveSource)
{
    Temp temp;
    if (!temp.owned) { FC_CHECK(false); return; }
    const auto folder = temp.root / "destination";
    fs::create_directory(folder);
    FileOp move;
    move.kind = FileOpKind::Move;
    move.destination = folder.native();
    for (auto name : {"one", "two"}) {
        std::ofstream(temp.root / name) << "source";
        std::ofstream(folder / name) << "existing";
        move.sources.push_back((temp.root / name).native());
    }
    int prompts = 0;
    OpJob skip;
    skip.conflict = [&](const Path&, Collision type) {
        FC_CHECK(type == Collision::Files);
        ++prompts;
        return Choice{Decision::Skip, true};
    };
    platform::FileOps::run(move, skip, nullptr);
    FC_CHECK(skip.result.ok() && prompts == 1 && skip.skipped == 2);
    OpJob cancelled;
    cancelled.conflict = [](const Path&, Collision) { return Choice{}; };
    platform::FileOps::run(move, cancelled, nullptr);
    FC_CHECK(!cancelled.result.ok());
    FC_CHECK(fs::exists(temp.root / "one") && fs::file_size(folder / "one") == 8);
    HANDLE lock = CreateFileW(move.sources.front().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    FC_CHECK(lock != INVALID_HANDLE_VALUE);
    OpJob locked;
    FileOp zip;
    zip.kind = FileOpKind::Zip;
    zip.sources = move.sources;
    zip.destination = (temp.root / "locked.zip").native();
    FC_CHECK(!platform::runArchive(zip, locked).ok());
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    FC_CHECK(!fs::exists(zip.destination));
}

FC_TEST(ArchiveConflictReview)
{
    Temp temp;
    if (!temp.owned) { FC_CHECK(false); return; }
    const auto input = temp.root / "src";
    const auto output = temp.root / "project";
    const auto dest = output / "src";
    fs::create_directories(input);
    fs::create_directories(dest);
    for (const auto* name : {"a.cpp", "b.cpp", "new.cpp", "a (2).cpp"})
        std::ofstream(input / name) << "incoming";
    for (const auto* name : {"a.cpp", "b.cpp", "other.cpp"})
        std::ofstream(dest / name) << "old";

    FileOp pack;
    pack.kind = FileOpKind::Zip;
    pack.sources = {input.native()};
    pack.destination = (temp.root / "update.zip").native();
    OpJob packed;
    FC_CHECK(platform::runArchive(pack, packed).ok());
    FileOp extract;
    extract.kind = FileOpKind::Extract;
    extract.sources = {pack.destination};
    extract.destination = output.native();
    const auto read = [&](const char* name) {
        std::ifstream file(dest / name);
        std::string value;
        file >> value;
        return value;
    };
    auto run = [&](Decision action, size_t expected) {
        OpJob job;
        int calls = 0;
        job.conflict = [&](const Path&, Collision type) {
            ++calls;
            FC_CHECK(type == Collision::Files);
            FC_CHECK(job.review && job.review->size() == expected);
            if (!job.review) return Choice{};
            for (auto& row : *job.review) {
                FC_CHECK(row.incomingBytes == 8);
                row.replace = row.name == L"src/a.cpp";
            }
            return Choice{action, true};
        };
        const auto result = platform::runArchive(extract, job);
        FC_CHECK(result.ok() == (action != Decision::Cancel));
        FC_CHECK(calls == 1);
        FC_CHECK(!job.review);
        FC_CHECK(read("other.cpp") == "old");
        return job.skipped;
    };
    run(Decision::Cancel, 2);
    FC_CHECK(!fs::exists(dest / "new.cpp") && read("a.cpp") == "old");
    FC_CHECK(run(Decision::Both, 2) == 0);
    FC_CHECK(read("a (2).cpp") == "incoming" && read("a (3).cpp") == "incoming");
    FC_CHECK(read("a.cpp") == "old" && read("b.cpp") == "old");
    FC_CHECK(run(Decision::Skip, 4) == 4);
    FC_CHECK(run(Decision::Selected, 4) == 3);
    FC_CHECK(read("a.cpp") == "incoming" && read("b.cpp") == "old");
    FC_CHECK(run(Decision::Replace, 4) == 0);
    FC_CHECK(read("b.cpp") == "incoming");
}

FC_TEST(ArchiveChangedDestinationIsPreserved)
{
    Temp temp;
    if (!temp.owned) { FC_CHECK(false); return; }
    const auto out = temp.root / "out";
    fs::create_directory(out);
    const auto target = out / "one.txt";
    std::ofstream(temp.root / "one.txt") << "new";
    std::ofstream(target) << "old";
    FileOp op;
    op.kind = FileOpKind::Zip;
    op.sources = {(temp.root / "one.txt").native()};
    op.destination = (temp.root / "one.zip").native();
    OpJob pack;
    FC_CHECK(platform::runArchive(op, pack).ok());
    op.kind = FileOpKind::Extract;
    op.sources = {op.destination};
    op.destination = out.native();
    OpJob job;
    job.conflict = [&](const Path&, Collision) {
        std::ofstream(target) << "changed during review";
        return Choice{Decision::Replace, true};
    };
    FC_CHECK(!platform::runArchive(op, job).ok());
    FC_CHECK(fs::file_size(target) == 21);
    for (const auto& entry : fs::directory_iterator(out)) FC_CHECK(entry.path() == target);
}

FC_TEST(ArchiveReplaceSevenAndCreateOne)
{
    Temp temp;
    if (!temp.owned) { FC_CHECK(false); return; }
    const auto src = temp.root / "src";
    const auto out = temp.root / "project";
    fs::create_directories(src);
    fs::create_directories(out / "src");
    for (int i = 0; i < 8; ++i) {
        const auto leaf = std::to_string(i) + ".cpp";
        std::ofstream(src / leaf, std::ios::binary) << "new" << i;
        if (i < 7) std::ofstream(out / "src" / leaf, std::ios::binary) << "old" << i;
    }
    FileOp op;
    op.kind = FileOpKind::Zip;
    op.sources = {src.native()};
    op.destination = (temp.root / "toolbar.zip").native();
    OpJob pack;
    if (!platform::runArchive(op, pack).ok()) { FC_CHECK(false); return; }
    op.kind = FileOpKind::Extract;
    op.sources = {op.destination};
    op.destination = out.native();
    for (size_t count : {7u, 8u}) {
        OpJob extract;
        int calls = 0;
        extract.conflict = [&](const Path&, Collision type) {
            ++calls;
            FC_CHECK(type == Collision::Files);
            FC_CHECK(extract.review && extract.review->size() == count);
            return Choice{Decision::Replace, true};
        };
        const auto result = platform::runArchive(op, extract);
        FC_CHECK(result.ok());
        FC_CHECK(calls == 1 && extract.completed == 8 && extract.skipped == 0 && extract.replaced == count);
        for (int i = 0; i < 8; ++i) {
            const auto path = out / "src" / (std::to_string(i) + ".cpp");
            std::ifstream file(path, std::ios::binary);
            std::string contents;
            file >> contents;
            FC_CHECK(contents == "new" + std::to_string(i));
        }
    }
}
}
