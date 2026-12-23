// Standalone portable benchmark. Build with mft_index.cpp and mft_cache.cpp.
#include "core/mft_cache.hpp"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <random>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
double ms(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

int main()
{
    const auto root = fs::temp_directory_path() / ("fc-probe-" + std::to_string(std::random_device{}()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup { fs::path root; ~Cleanup() { std::error_code ec; fs::remove_all(root, ec); } } cleanup{root};
    const auto file = root / "index.fcmft";
    {
        fc::MftIndex index;
        index.setDrive(L'C');
        index.reserve(200000);
        for (size_t i = 0; i < 200000; ++i) {
            const bool dir = i % 20 == 0;
            index.add({i + 10, dir ? 5 : i + 10 - i % 20, L"sample_" + std::to_wstring(i) +
                       (dir ? L"" : L".txt"), dir ? 16u : 32u});
        }
        if (!fc::MftCache::save(index, file.wstring()).ok()) return 2;
    }
    std::printf("bytes=%llu ", static_cast<unsigned long long>(fs::file_size(file)));
    for (int pass = 0; pass < 2; ++pass) {
        auto start = Clock::now();
        const auto loaded = fc::MftCache::load(file.wstring());
        if (!loaded.ok()) return 3;
        std::printf("load%d=%.3f ", pass, ms(start));
        start = Clock::now();
        auto hits = loaded.value().search(L"1999", 1);
        if (hits.size() != 1 || hits[0] != 1999) return 4;
        std::printf("first%d=%.3f ", pass, ms(start));
        start = Clock::now();
        hits = loaded.value().search(L"txt", 200000);
        if (hits.size() != 190000) return 5;
        std::printf("all%d=%.3f ", pass, ms(start));
    }
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters));
    auto peak = counters.PeakWorkingSetSize / 1024;
#else
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    auto peak = usage.ru_maxrss;
#endif
    std::printf("peakKiB=%llu\n", static_cast<unsigned long long>(peak));
}
