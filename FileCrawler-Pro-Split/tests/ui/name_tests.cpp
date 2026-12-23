#include "app/name_checks.hpp"

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>

namespace {
using namespace fc;
namespace fs = std::filesystem;

struct Scratch {
    fs::path path;
    ~Scratch()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

bool lessName(const Path& a, const Path& b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
        [](wchar_t x, wchar_t y) { return std::towupper(x) < std::towupper(y); });
}
}

#define CHECK(x) do { if (!(x)) { std::cerr << "Failed line " << __LINE__ << '\n'; return 1; } } while (0)

int main()
{
    using namespace fc;
    for (auto n : {L"", L".", L"..", L"nul.txt", L"COM1", L"LpT9.log", L"COM\u00b2",
                   L"cOn .ext", L"prn", L"AUX", L"CONOUT$", L"a.", L"a ", L"x:y", L"x\ny",
                   L"bad*", L"bad?", L"bad|", L"bad<", L"bad>", L"bad/", L"bad\\", L"bad\""})
        CHECK(names::problem(n));
    for (auto n : {L".gitignore", L"COM10", L"auxiliary", L"file.tar.gz", L"\u0928\u092f\u093e.txt"})
        CHECK(!names::problem(n));
    CHECK(!names::problem(std::wstring(255, L'x')));
    CHECK(names::problem(std::wstring(256, L'x')));
    CHECK(names::stemLength(L".env", false) == 4);
    CHECK(names::stemLength(L"a.b", true) == 3);
    CHECK(names::stemLength(L"a.tar.gz", false) == 5);
    CHECK(names::batchName(L"test", L".env", false, 1) == L"test (1)");
    CHECK(names::batchName(L"test", L"x.tar.gz", false, 2) == L"test (2).gz");
    CHECK(names::batchName(L"test", L"a.b", true, 3) == L"test (3)");
    CHECK(names::numbered(L"New Text Document.txt", false, 2) == L"New Text Document (2).txt");
    CHECK(app::childPath(L"C:\\", L"x") == L"C:\\x");
    CHECK(app::renamedPath(std::wstring(400, L'x') + L"\\a", L"b").size() == 402);

    const auto root = fs::temp_directory_path() / ("fc-names-" + std::to_string(std::random_device{}()));
    CHECK(fs::create_directory(root));
    Scratch guard{root};
    std::ofstream(root / "taken.txt") << "original";
    auto exists = [&](const Path& path) -> Result<bool> {
        if (path.ends_with(L"denied")) return Fail(ErrorCode::AccessDenied, L"Access denied", 5);
        return fs::exists(root / path.substr(path.find_last_of(L"\\/") + 1));
    };
    size_t skipped = 0;
    bool stop = false;
    auto check = [&](FileOp& op, bool preview = false) {
        return app::checkNames(op, preview, skipped, lessName, exists, [&] { return stop; });
    };
    FileOp op;
    op.kind = FileOpKind::NewFile;
    op.destination = L"folder";
    op.newName = L"taken.txt";
    CHECK(check(op).error().win32 == 183);
    op.kind = FileOpKind::NewFolder;
    CHECK(!check(op).ok());
    op.newName = L"denied";
    CHECK(check(op).error().win32 == 5);
    op.kind = FileOpKind::Rename;
    op.sources = {L"folder\\taken.txt"};
    op.newName = L"TAKEN.txt";
    CHECK(check(op).ok());
    op.sources = {L"folder\\a", L"folder\\b", L"folder\\c", L"folder\\d", L"folder\\e"};
    op.newNames = {L"taken.txt", L"new", L"NEW", L"d", L"last"};
    CHECK(check(op, true).ok());
    CHECK(skipped == 3 && op.sources.size() == 2 && op.newNames.size() == 2);
    CHECK(op.sources[0] == L"folder\\b" && op.newNames[1] == L"last");
    CHECK(check(op).ok());
    std::ofstream(root / "last") << "created during preview";
    CHECK(!check(op).ok());
    stop = true;
    CHECK(check(op).error().code == ErrorCode::Cancelled);
    CHECK(fs::file_size(root / "taken.txt") == 8 && !fs::exists(root / "new"));
    std::cout << "Name and operation checks passed\n";
}
