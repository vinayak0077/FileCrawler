#include <windows.h>

#include <string>
#include <vector>

#include "assert.hpp"
#include "platform/directory_reader.hpp"

namespace {

// Creates a unique folder under %TEMP% with empty files, and removes it all on destruction.
struct TempFolder {
    fc::Path path;
    std::vector<fc::Path> files;
    bool ok = false;

    explicit TempFolder(int fileCount)
    {
        static int counter = 0;
        wchar_t buffer[MAX_PATH + 1] = {};
        const DWORD length = GetTempPathW(MAX_PATH + 1, buffer);
        path.assign(buffer, length);
        path += L"FileCrawlerTest_" + std::to_wstring(GetCurrentProcessId()) + L"_" +
                std::to_wstring(GetTickCount64()) + L"_" + std::to_wstring(counter++);

        ok = length != 0 && CreateDirectoryW(path.c_str(), nullptr) != 0;
        for (int i = 0; ok && i < fileCount; ++i) {
            const fc::Path file = path + L"\\file" + std::to_wstring(i) + L".txt";
            const HANDLE handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                              FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle == INVALID_HANDLE_VALUE) {
                ok = false;
            } else {
                CloseHandle(handle);
                files.push_back(file);
            }
        }
    }

    ~TempFolder()
    {
        for (const auto& file : files) {
            DeleteFileW(file.c_str());
        }
        RemoveDirectoryW(path.c_str());
    }

    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
};

} // namespace

FC_TEST(directoryReaderReturnsExactlyThreeFiles)
{
    TempFolder folder(3);
    FC_CHECK(folder.ok);

    const auto result = fc::platform::DirectoryReader::read(folder.path);
    FC_CHECK(result.ok());
    if (result.ok()) {
        FC_CHECK(result.value().entries.size() == 3);
    }
}

FC_TEST(directoryReaderMissingFolderIsNotFound)
{
    const auto result = fc::platform::DirectoryReader::read(L"C:\\FileCrawler_missing_folder_7f3a");
    FC_CHECK(!result.ok());
    if (!result.ok()) {
        FC_CHECK(result.error().code == fc::ErrorCode::NotFound);
    }
}

FC_TEST(directoryReaderSkipsDotEntries)
{
    TempFolder folder(3);
    FC_CHECK(folder.ok);

    const auto result = fc::platform::DirectoryReader::read(folder.path);
    FC_CHECK(result.ok());
    if (result.ok()) {
        for (const auto& entry : result.value().entries) {
            FC_CHECK(entry.name != L"." && entry.name != L"..");
        }
    }
}
