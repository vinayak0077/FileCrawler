#include "assert.hpp"
#include "core/search_dispatch.hpp"
#include "core/mft_cache.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <semaphore>
using namespace std::chrono_literals;

namespace {
struct Fake final : fc::SearchEngine {
    std::atomic_bool stopped{false};
    std::binary_semaphore* entered = nullptr;
    std::binary_semaphore* resume = nullptr;
    size_t count = 0;
    explicit Fake(size_t n) : count(n) {}
    void cancel() override { stopped = true; }
    void search(fc::Path, std::wstring query, std::function<void(const fc::FileEntry&)> hit) override
    {
        fc::FileEntry entry;
        entry.name = query;
        if (entered) {
            entered->release();
            resume->acquire();
            hit(entry); // Late completion after cancellation.
        }
        for (size_t i = 0; i < count && !stopped; ++i) hit(entry);
    }
};
}

FC_TEST(searchSupersedesLateAndPending)
{
    std::binary_semaphore entered{0}, resume{0}, ready{0};
    fc::SearchDispatch queue;
    auto old = std::make_unique<Fake>(1);
    old->entered = &entered;
    old->resume = &resume;
    std::atomic_bool stale{false};
    auto notify = [&](size_t id) {
        if (id != 101) stale = true;
        ready.release();
        return true;
    };
    queue.submit({1, std::move(old), {}, L"old", notify});
    FC_CHECK(entered.try_acquire_for(3s));
    for (size_t i = 2; i <= 101; ++i)
        queue.submit({i, std::make_unique<Fake>(1), {}, L"\u65e5\u672c", notify});
    resume.release();
    FC_CHECK(ready.try_acquire_for(3s));
    FC_CHECK(!queue.take(1));
    auto batch = queue.take(101);
    FC_CHECK(batch && batch->entries.size() == 1 && batch->entries.front().name == L"\u65e5\u672c");
    FC_CHECK(ready.try_acquire_for(3s));
    batch = queue.take(101);
    FC_CHECK(batch && batch->done && !stale);
}

FC_TEST(searchBoundedAndEmpty)
{
    std::binary_semaphore ready{0};
    fc::SearchDispatch queue;
    for (size_t id = 1; id <= 2; ++id) {
        queue.submit({id, std::make_unique<Fake>(id == 1 ? 0 : 10500), {}, L"x",
                      [&](size_t) { ready.release(); return true; }});
        size_t n = 0;
        for (;;) {
            if (!ready.try_acquire_for(3s)) { FC_CHECK(false); return; }
            auto batch = queue.take(id);
            if (!batch) { FC_CHECK(false); return; }
            FC_CHECK(batch->entries.size() <= 128);
            n += batch->entries.size();
            if (batch->done) {
                FC_CHECK(batch->limited == (id == 2));
                break;
            }
        }
        FC_CHECK(n == (id == 1 ? 0u : 10000u));
    }
    queue.submit({3, std::make_unique<Fake>(10000), {}, L"x",
                  [&](size_t) { ready.release(); return true; }});
    FC_CHECK(ready.try_acquire_for(3s));
    queue.shutdown();
    FC_CHECK(!queue.take(3));
}

FC_TEST(indexStreamCancellationAndDamage)
{
    namespace fs = std::filesystem;
    const auto temp = fs::temp_directory_path() / ("fc-roundtrip-" + std::to_string(std::random_device{}()));
    if (!fs::create_directory(temp)) { FC_CHECK(false); return; }
    const auto path = temp / "test";
    fc::MftIndex index;
    index.setDrive(L'C');
    for (size_t i = 0; i < 500; ++i) index.add({i + 10, 5, L"\u65e5.txt", 32});
    std::atomic_bool stop{false};
    size_t visited = 0;
    index.visit(L"\u65e5.TXT", stop, [&](size_t) { ++visited; stop = true; return true; });
    FC_CHECK(visited == 1);
    FC_CHECK(fc::MftCache::save(index, path.wstring()).ok());
    FC_CHECK(!fc::MftCache::load(path.wstring(), &stop).ok());
    FC_CHECK(!fc::MftCache::save(index, path.wstring(), &stop).ok());
    stop = false;
    for (int i = 0; i < 2; ++i) {
        auto loaded = fc::MftCache::load(path.wstring(), &stop);
        FC_CHECK(loaded.ok() && loaded.value() == index);
    }
    std::ofstream(path, std::ios::binary | std::ios::app).put('!');
    FC_CHECK(!fc::MftCache::load(path.wstring()).ok());
    fs::resize_file(path, 19);
    FC_CHECK(!fc::MftCache::load(path.wstring()).ok());
    index.add({1000, 5, L"..", 32});
    FC_CHECK(fc::MftCache::save(index, path.wstring()).ok());
    FC_CHECK(!fc::MftCache::load(path.wstring()).ok());
    fs::remove_all(temp);
}

FC_TEST(liveFilters)
{
    const auto filter = fc::SearchFilter::parse(L"ext:txt size:>1kb type:file report", 0);
    FC_CHECK(filter.name == L"report");
    FC_CHECK(filter.acceptsName(L"Report.TXT", false));
    FC_CHECK(!filter.acceptsName(L"Report.TXT", true));
    FC_CHECK(!filter.acceptsName(L"Report.pdf", false));
    FC_CHECK(!filter.acceptsStat(1024, 0, false));
    FC_CHECK(filter.acceptsStat(1025, 0, false));
}
