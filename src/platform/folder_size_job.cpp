#include "platform/folder_size_job.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace fc::platform {

FolderSizeJob::~FolderSizeJob() {
    stop();
}

void FolderSizeJob::start(Path folder, HWND target, UINT message) {
    stop();
    cancel_ = false;
    thread_ = std::thread([this, folder = std::move(folder), target, message]() mutable {
        run(std::move(folder), target, message);
    });
}

void FolderSizeJob::stop() {
    cancel_ = true;
    if (thread_.joinable()) thread_.join();
}

void FolderSizeJob::run(Path folder, HWND target, UINT message) {
    uint64_t total = 0;
    std::vector<Path> stack;
    stack.push_back(std::move(folder));

    while (!stack.empty() && !cancel_) {
        Path dir = std::move(stack.back());
        stack.pop_back();
        if (!dir.empty() && dir.back() != L'\\') dir += L'\\';

        WIN32_FIND_DATAW data{};
        HANDLE find = FindFirstFileExW((dir + L"*").c_str(), FindExInfoBasic, &data,
                                       FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (find == INVALID_HANDLE_VALUE) continue;
        do {
            if (cancel_) break;
            const wchar_t* name = data.cFileName;
            if (name[0] == L'.' && (name[1] == L'\0' || (name[1] == L'.' && name[2] == L'\0'))) continue;
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                if ((data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0) {
                    stack.push_back(dir + name);
                }
            } else {
                total += (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
            }
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }

    if (cancel_) return;
    auto* result = new uint64_t(total);
    if (!PostMessageW(target, message, 0, reinterpret_cast<LPARAM>(result))) delete result;
}

}  // namespace fc::platform
