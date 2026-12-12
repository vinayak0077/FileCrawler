#include "platform/project_crawler.hpp"

#include <cstring>
#include <fstream>
#include <iterator>

namespace fc::platform {
namespace {

constexpr DWORD kTimeoutMs = 5 * 60 * 1000;

Path exeFolder()
{
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }
    const Path full(path);
    return full.substr(0, full.find_last_of(L'\\'));
}

std::wstring toWide(const std::string& utf8)
{
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
    return wide;
}

} // namespace

ProjectMap buildProjectMap(const Path& folder)
{
    ProjectMap map;
    const Path home = exeFolder();
    const Path script = home + L"\\project_crawler.py";
    if (GetFileAttributesW(script.c_str()) == INVALID_FILE_ATTRIBUTES) {
        map.error = L"Cannot find " + script;
        return map;
    }
    // A trailing backslash would escape the closing quote.
    const Path target = folder.substr(0, folder.find_last_not_of(L"\\/") + 1);
    std::wstring command = L"python.exe -I -X utf8 \"" + script + L"\" \"" + target + L"\"";

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // Started in the exe folder, so nothing in the mapped folder can be picked up as a program.
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, home.c_str(),
                        &startup, &process)) {
        map.error = L"Cannot start Python. Install it and add it to PATH.";
        return map;
    }
    const bool finished = WaitForSingleObject(process.hProcess, kTimeoutMs) == WAIT_OBJECT_0;
    if (!finished) {
        TerminateProcess(process.hProcess, 1);
    }
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (!finished || exitCode != 0) {
        map.error = finished ? L"Project Crawler failed (exit code " + std::to_wstring(exitCode) + L")."
                             : L"Project Crawler took over 5 minutes and was stopped.";
        return map;
    }

    map.file = target + L"\\PROJECT_MAP.md";
    std::ifstream in(map.file.c_str(), std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (bytes.empty()) {
        map.error = L"Cannot read " + map.file;
        return map;
    }
    for (const wchar_t c : toWide(bytes)) {
        if (c == L'\n') {
            map.text += L'\r';
        }
        map.text += c;
    }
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
    bool copied = false;
    if (target != nullptr) {
        std::memcpy(target, text.c_str(), size);
        GlobalUnlock(memory);
        if (OpenClipboard(owner)) {
            EmptyClipboard();
            copied = SetClipboardData(CF_UNICODETEXT, memory) != nullptr; // the clipboard owns it now
            CloseClipboard();
        }
    }
    if (!copied) {
        GlobalFree(memory);
    }
    return copied;
}

} // namespace fc::platform
