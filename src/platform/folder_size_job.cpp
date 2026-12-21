#include "platform/folder_size_job.hpp"
#include <string_view>
#include <utility>

namespace fc::platform {
void FolderSizeJob::stop()
{
    cancel_ = true;
    if (thread_.joinable()) {
        CancelSynchronousIo(thread_.native_handle());
        thread_.join();
    }
}

void FolderSizeJob::start(Path folder, HWND target, UINT message)
{
    stop();
    cancel_ = false;
    bytes = inaccessible = links = error = 0;
    thread_ = std::thread([this, folder = std::move(folder), target, message] {
        auto failed = [this](DWORD code) {
            ++inaccessible;
            if (!error) error = code;
        };
        // Depth-first traversal bounds memory even in a folder with millions of siblings.
        struct Search {
            HANDLE h;
            ~Search() { if (h != INVALID_HANDLE_VALUE) FindClose(h); }
        };
        auto walk = [&](auto&& visit, Path dir, unsigned depth) -> void {
            if (cancel_) return;
            if (depth > 256) { failed(ERROR_DIRECTORY); return; }
            if (!dir.ends_with(L'\\')) dir += L'\\';
            WIN32_FIND_DATAW data{};
            Search find{FindFirstFileExW((dir + L"*").c_str(), FindExInfoBasic, &data,
                                        FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH)};
            if (find.h == INVALID_HANDLE_VALUE) {
                const auto code = GetLastError();
                if (code != ERROR_FILE_NOT_FOUND) failed(code);
                return;
            }
            do {
                if (cancel_) return;
                const std::wstring_view name(data.cFileName);
                if (name == L"." || name == L"..") continue;
                if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ++links;
                else if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) visit(visit, dir + data.cFileName, depth + 1);
                else bytes += (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
            } while (FindNextFileW(find.h, &data));
            const auto code = GetLastError();
            if (code != ERROR_NO_MORE_FILES) failed(code);
        };
        try { walk(walk, folder, 0); } catch (...) { failed(ERROR_NOT_ENOUGH_MEMORY); }
        if (!cancel_) PostMessageW(target, message, 0, 0);
    });
}
} // namespace fc::platform
