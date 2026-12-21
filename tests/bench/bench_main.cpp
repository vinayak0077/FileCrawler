#include <windows.h>
#include <psapi.h>
#include <fstream>
#include <shlobj.h>
#include <wrl/client.h>
#include "platform/thumbnail_job.hpp"
#include "platform/walk_search.hpp"

#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "core/mft_index.hpp"
#include "platform/directory_reader.hpp"
#include "platform/usn_reader.hpp"
#include "timer.hpp"

namespace {

constexpr int kFileCount = 100000;

bool createFiles(const std::wstring& folder)
{
    for (int i = 0; i < kFileCount; ++i) {
        const std::wstring path = folder + L"\\f" + std::to_wstring(i) + L".txt";
        const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                        FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            return false;
        }
        CloseHandle(file);
    }
    return true;
}

void benchListing()
{
    wchar_t temp[MAX_PATH + 1]{};
    GetTempPathW(MAX_PATH + 1, temp);
    const std::wstring folder =
        std::wstring(temp) + L"fc_bench_" + std::to_wstring(GetCurrentProcessId());
    // Only a folder created here is ever removed.
    if (!CreateDirectoryW(folder.c_str(), nullptr)) {
        std::printf("| List 100k files | failed: cannot create folder |\n");
        return;
    }
    if (createFiles(folder)) {
        const fc::bench::Timer timer;
        const auto listing = fc::platform::DirectoryReader::read(folder);
        const double ms = timer.elapsedMs();
        if (listing.ok()) {
            std::printf("| List 100k files (warm cache) | %.1f ms |\n", ms);
        } else {
            std::printf("| List 100k files | failed: read error |\n");
        }
    } else {
        std::printf("| List 100k files | failed: cannot create files |\n");
    }
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
}

void benchMemory()
{
    const wchar_t* folders[] = {L"C:\\", L"C:\\Windows", L"C:\\Windows\\System32",
                                L"C:\\Program Files", L"C:\\Users"};
    std::vector<fc::Listing> tabs;
    for (const wchar_t* folder : folders) {
        auto listing = fc::platform::DirectoryReader::read(folder);
        if (listing.ok()) {
            tabs.push_back(listing.value());
        }
    }
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) {
        std::printf("| Working set, %zu listings (harness, no UI) | %.1f MB |\n", tabs.size(),
                    static_cast<double>(counters.WorkingSetSize) / (1024.0 * 1024.0));
    } else {
        std::printf("| Working set | failed |\n");
    }
}

void sample(const char* phase)
{
    PROCESS_MEMORY_COUNTERS_EX mem{};
    DWORD handles = 0;
    HANDLE p = GetCurrentProcess();
    if (GetProcessMemoryInfo(p, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem), sizeof(mem)) &&
        GetProcessHandleCount(p, &handles))
        std::printf("%s private=%zu working=%zu handles=%lu GDI=%lu USER=%lu\n",
            phase, mem.PrivateUsage, mem.WorkingSetSize, handles,
            GetGuiResources(p, GR_GDIOBJECTS), GetGuiResources(p, GR_USEROBJECTS));
}

int review(const wchar_t* image)
{
    namespace fs = std::filesystem;
    auto root = fs::temp_directory_path() / ("fc-review-" + std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(root)) return 2;
    struct Cleanup { fs::path p; ~Cleanup() { std::error_code e; fs::remove_all(p, e); } } cleanup{root};
    auto source = root / "sample.bin";
    auto dest = root / "copy.bin";
    {
        std::ofstream file(source, std::ios::binary);
        const std::string block(1024 * 1024, 'x');
        for (int i = 0; i < 8; ++i) file.write(block.data(), block.size());
        file.close();
        if (!file) return 3;
    }
    double folders = 0, first = 0, transfers = 0, thumbs = 0, shell = 0;
    int made = 0, shellMade = 0;
    const auto decode = [&](bool measure) {
        if (!image) return;
        fc::bench::Timer timer;
        const bool ok = fc::platform::ThumbnailJob::make(image, 128).ok();
        const double elapsed = timer.elapsedMs();
        fc::bench::Timer system;
        Microsoft::WRL::ComPtr<IShellItemImageFactory> factory;
        HBITMAP bitmap = nullptr;
        const bool success = SUCCEEDED(SHCreateItemFromParsingName(image, nullptr,
            IID_PPV_ARGS(factory.GetAddressOf()))) &&
            SUCCEEDED(factory->GetImage({128,128}, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &bitmap)) && bitmap;
        if (bitmap) DeleteObject(bitmap);
        if (measure) {
            shell += system.elapsedMs();
            thumbs += elapsed;
            made += ok;
            shellMade += success;
        }
    };
    decode(false);
    sample("warm");
    for (int i = 1; i <= 100; ++i) {
        fc::bench::Timer listing;
        if (!fc::platform::DirectoryReader::read(root.wstring()).ok()) return 4;
        folders += listing.elapsedMs();
        fc::platform::WalkSearch walk;
        bool hit = false;
        fc::bench::Timer search;
        walk.search(root.wstring(), L"sample", [&](const fc::FileEntry&) {
            first += search.elapsedMs();
            hit = true;
            walk.cancel();
        });
        if (!hit) return 5;
        fc::bench::Timer copy;
        if (!CopyFileW(source.c_str(), dest.c_str(), TRUE)) return 6;
        transfers += copy.elapsedMs();
        if (!DeleteFileW(dest.c_str())) return 7;
        decode(true);
        if (i == 50) sample("50");
    }
    sample("100");
    std::printf("mean folder ms=%.4f first walk hit ms=%.4f cached CopyFile MiB/s=%.1f\n",
                folders / 100, first / 100, 800000.0 / transfers);
    if (image) std::printf("mean thumbnail ms=%.3f (%d/100) Shell image ms=%.3f (%d/100)\n",
                          thumbs / 100, made, shell / 100, shellMade);
    return 0;
}

void benchIndex()
{
    const fc::bench::Timer timer;
    const auto index = fc::platform::UsnReader::readVolume(L'C');
    const double ms = timer.elapsedMs();
    if (index.ok()) {
        std::printf("| MFT index build, C: | %.1f ms |\n", ms);
    } else {
        std::printf("| MFT index build, C: | skipped (needs admin and NTFS) |\n");
    }
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc >= 2 && std::wstring(argv[1]) == L"--review") {
        if (FAILED(OleInitialize(nullptr))) return 1;
        const int code = review(argc > 2 ? argv[2] : nullptr);
        OleUninitialize();
        return code;
    }
    std::printf("| Benchmark | Result |\n|---|---|\n");
    benchMemory(); // first, so the 100k listing does not inflate the working set
    benchListing();
    benchIndex();
    return 0;
}
