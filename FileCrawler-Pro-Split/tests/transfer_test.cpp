#include "assert.hpp"
#include "core/archive_policy.hpp"
#include "core/op_job.hpp"
#include <future>
#include <chrono>

using namespace fc;

FC_TEST(TransferQueueBoundedAndOrdered)
{
    Transfers q;
    for (size_t i = 0; i < Transfers::capacity; ++i) FC_CHECK(q.push({{}, std::to_wstring(i)}));
    FC_CHECK(!q.push({{}, L"overflow"}));
    q.cancel(1);
    FC_CHECK(q.pop().label == L"0");
    FC_CHECK(q.pop().label == L"2");
    q.cancel(200);
    while (!q.waiting.empty()) q.cancel(0);
    FC_CHECK(q.history.size() == Transfers::historyLimit);
    FC_CHECK(q.history.front() == L"Cancelled  15");
    FC_CHECK(Transfers::interval >= 100 && Transfers::delay == 300);
    FC_CHECK(!isTransfer(FileOpKind::Rename) && isTransfer(FileOpKind::Purge));
}

FC_TEST(PausedJobShutdown)
{
    using namespace std::chrono_literals;
    OpJob job;
    FC_CHECK(!job.known);
    job.advance(5, 20);
    FC_CHECK(job.known && job.percent == 25);
    job.togglePause();
    auto result = std::async(std::launch::async, [&] { return job.proceed(); });
    FC_CHECK(result.wait_for(20ms) == std::future_status::timeout);
    job.stop();
    FC_CHECK(!result.get());
    OpJob second;
    second.togglePause();
    auto resume = std::async(std::launch::async, [&] { return second.proceed(); });
    second.togglePause();
    FC_CHECK(resume.get());
}

FC_TEST(ZipMemberPolicy)
{
    using namespace fc::archive_policy;
    for (auto name : {L"", L"/absolute", L"\\root", L"\\\\server\\share", L"../x", L"a/../../x",
                      L"a\\..\\file", L"a:stream", L"C:/absolute", L"aux.txt", L".", L"dir//x",
                      L"a./b", L"a /b", L"com1.log", L"a/file/", L"dir/./test"})
        FC_CHECK(normalize(name, false).empty());
    FC_CHECK(normalize(L"docs\\a b.txt", false) == L"docs/a b.txt");
    FC_CHECK(normalize(L"\u0928\u092f\u093e/", true) == L"\u0928\u092f\u093e");
    Limits<std::less<>> limits;
    FC_CHECK(limits.add(L"name", 1));
    FC_CHECK(!limits.add(L"name", 0));
    FC_CHECK(!limits.add(L"too big", maxFile + 1));
    limits.bytes = maxTotal;
    FC_CHECK(!limits.add(L"overflow", 1));
    std::wstring deep;
    for (size_t i = 0; i <= maxDepth; ++i) deep += L"d/";
    FC_CHECK(normalize(deep, true).empty());
}

#include "core/zip_directory.hpp"

FC_TEST(ZipDirectoryBoundaries)
{
    using namespace fc::archive_policy;
    // One stored entry with a short name, followed by an end-of-directory record.
    std::vector<unsigned char> bytes(46 + 4 + 22);
    auto set = [&](size_t at, unsigned value) {
        for (int i = 0; i < 4; ++i) bytes[at + i] = static_cast<unsigned char>(value >> (8 * i));
    };
    set(0, 0x02014b50);
    set(28, 4);
    set(46, 0x74736574);
    set(50, 0x06054b50);
    set(58, 0x10001);
    set(62, 50);
    auto valid = [&] {
        return directory(bytes.size(), [&](uint64_t offset, auto& output) {
            if (offset > bytes.size() || bytes.size() - offset < output.size()) return false;
            std::copy_n(bytes.begin() + offset, output.size(), output.begin());
            return true;
        });
    };
    FC_CHECK(valid());
    bytes[8] = 1;
    FC_CHECK(!valid());
    bytes[8] = 0;
    set(38, 0120777u << 16);
    FC_CHECK(!valid());
    set(38, 0x400);
    FC_CHECK(!valid());
    set(38, 0);
    bytes[46] = 0;
    FC_CHECK(!valid());
    set(46, 0x782f2e2e);
    FC_CHECK(!valid());
    set(46, 0x74736574);
    set(62, 0x7fffffff);
    FC_CHECK(!valid());
}
