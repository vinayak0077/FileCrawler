#include <windows.h>
#include <psapi.h>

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

int main()
{
    std::printf("| Benchmark | Result |\n|---|---|\n");
    benchMemory(); // first, so the 100k listing does not inflate the working set
    benchListing();
    benchIndex();
    return 0;
}
