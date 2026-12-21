#include "crawler_engine.hpp"
#include "platform/project_crawler.hpp"

#include <shlobj.h>

#include <cstring>

namespace fc::platform {
namespace {

constexpr DWORD kTimeoutMs = 5 * 60 * 1000;

Path exeFolder()
{
    std::wstring path(32768, 0);
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) {
        return {};
    }
    path.resize(length);
    const Path& full = path;
    return full.substr(0, full.find_last_of(L'\\'));
}

// Takes ownership of memory: the clipboard keeps it, or it is freed here.
bool setClipboard(HWND owner, UINT format, HGLOBAL memory)
{
    bool copied = false;
    if (OpenClipboard(owner)) {
        EmptyClipboard();
        copied = SetClipboardData(format, memory) != nullptr;
        CloseClipboard();
    }
    if (!copied) {
        GlobalFree(memory);
    }
    return copied;
}

} // namespace

ProjectMap buildProjectMap(const Path& folder, bool keepInFolder)
{
    ProjectMap result{};
    try {
        namespace fs = std::filesystem;
        auto root = fs::canonical(fs::path(folder));
        auto name = root.filename();
        if (name.empty()) name = L"project";
        name += L"_MAP.md";
        fs::path directory = root;
        if (!keepInFolder) {
            directory = fs::temp_directory_path() / L"FileCrawler" / L"ProjectMaps" /
                std::to_wstring(std::hash<std::wstring>{}(root.wstring()));
            fs::create_directories(directory);
        }
        const auto output = directory / name;
        projectcrawler::generate(root, output);
        result.file = output.wstring();
    } catch (const std::filesystem::filesystem_error& e) {
        result.error = L"Project Crawler could not read the folder or save the map. Error " +
                       std::to_wstring(e.code().value());
    } catch (const std::exception&) {
        result.error = L"Project Crawler could not generate the map. Check free space and folder permissions.";
    }
    return result;
}

bool copyToClipboard(HWND owner, const std::wstring& text)
{
    const size_t size = (text.size() + 1) * sizeof(wchar_t);
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (memory == nullptr) {
        return false;
    }
    void* target = GlobalLock(memory);
    if (target == nullptr) {
        GlobalFree(memory);
        return false;
    }
    std::memcpy(target, text.c_str(), size);
    GlobalUnlock(memory);
    return setClipboard(owner, CF_UNICODETEXT, memory);
}

bool copyFileToClipboard(HWND owner, const Path& file)
{
    // CF_HDROP: a DROPFILES header, then the paths, ended by two nulls (GMEM_ZEROINIT supplies them).
    const size_t bytes = file.size() * sizeof(wchar_t);
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT,
                                       sizeof(DROPFILES) + bytes + 2 * sizeof(wchar_t));
    if (memory == nullptr) {
        return false;
    }
    auto* drop = static_cast<DROPFILES*>(GlobalLock(memory));
    if (drop == nullptr) {
        GlobalFree(memory);
        return false;
    }
    drop->pFiles = sizeof(DROPFILES);
    drop->fWide = TRUE;
    std::memcpy(drop + 1, file.c_str(), bytes);
    GlobalUnlock(memory);
    return setClipboard(owner, CF_HDROP, memory);
}

} // namespace fc::platform
