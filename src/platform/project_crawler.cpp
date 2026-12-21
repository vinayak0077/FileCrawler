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
    ProjectMap map;
    const Path home = exeFolder();
    if (home.empty()) {
        map.error = L"Cannot locate the application folder.";
        return map;
    }
    const Path script = home + L"\\project_crawler.py";
    if (GetFileAttributesW(script.c_str()) == INVALID_FILE_ATTRIBUTES) {
        map.error = L"Cannot find " + script;
        return map;
    }
    // A trailing backslash would escape the closing quote.
    const Path target = folder.substr(0, folder.find_last_not_of(L"\\/") + 1);
    const std::wstring name = target.substr(target.find_last_of(L"\\/") + 1) + L"_MAP.md";
    Path outFolder = target;
    if (!keepInFolder) {
        wchar_t temp[MAX_PATH + 1]{};
        const DWORD length = GetTempPathW(MAX_PATH + 1, temp);
        if (length == 0 || length > MAX_PATH) {
            map.error = L"Cannot find the Temp folder.";
            return map;
        }
        outFolder = Path(temp) + L"FileCrawler"; // GetTempPathW ends with a backslash
        CreateDirectoryW(outFolder.c_str(), nullptr); // fails harmlessly if it exists
    }
    const Path out = outFolder + L"\\" + name;
    DeleteFileW(out.c_str()); // so an old map is never mistaken for the new one
    std::wstring command = L"python.exe -I -X utf8 \"" + script + L"\" \"" + target + L"\"";
    if (!keepInFolder) {
        command += L" \"" + out + L"\"";
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // Started in the exe folder, so nothing in the mapped folder can be picked up as a program.
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, home.c_str(),
                        &startup, &process)) {
        map.error = L"Cannot start Python. Install it and add it to PATH.";
        return map;
    }
    struct Child {
        PROCESS_INFORMATION& info;
        ~Child() { CloseHandle(info.hThread); CloseHandle(info.hProcess); }
    } child{process};
    const bool finished = WaitForSingleObject(process.hProcess, kTimeoutMs) == WAIT_OBJECT_0;
    if (!finished) {
        TerminateProcess(process.hProcess, 1);
    }
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    if (!finished || exitCode != 0) {
        map.error = finished ? L"Project Crawler failed (exit code " + std::to_wstring(exitCode) + L")."
                             : L"Project Crawler took over 5 minutes and was stopped.";
        return map;
    }

    if (GetFileAttributesW(out.c_str()) == INVALID_FILE_ATTRIBUTES) {
        map.error = L"No map at " + out + L". Is project_crawler.py next to the exe up to date?";
        return map;
    }
    map.file = out;
    return map;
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
