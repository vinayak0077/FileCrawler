#include "core/log.hpp"

#include <windows.h>

#include <cstdio>
#include <mutex>
#include <string>

namespace fc {

namespace {

std::mutex logMutex;

const std::wstring& logPath()
{
    static const std::wstring path = [] {
        wchar_t buffer[MAX_PATH + 1] = {};
        const DWORD length = GetTempPathW(MAX_PATH + 1, buffer);
        std::wstring result(buffer, length); // empty on failure: falls back to the working directory
        result += L"FileCrawler.log";
        return result;
    }();
    return path;
}

} // namespace

void Log::info(std::wstring_view text) { write(L"INFO", text); }
void Log::warn(std::wstring_view text) { write(L"WARN", text); }
void Log::error(std::wstring_view text) { write(L"ERROR", text); }

void Log::write(const wchar_t* level, std::wstring_view text)
{
    SYSTEMTIME time{};
    GetLocalTime(&time);

    wchar_t stamp[64] = {};
    swprintf_s(stamp, L"%04d-%02d-%02d %02d:%02d:%02d.%03d [%ls] ",
               time.wYear, time.wMonth, time.wDay,
               time.wHour, time.wMinute, time.wSecond, time.wMilliseconds, level);

    std::wstring line = stamp;
    line.append(text);
    line += L"\r\n";

    std::string utf8;
    const int wideLength = static_cast<int>(line.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, line.data(), wideLength, nullptr, 0, nullptr, nullptr);
    if (size > 0) {
        utf8.resize(static_cast<size_t>(size));
        WideCharToMultiByte(CP_UTF8, 0, line.data(), wideLength, utf8.data(), size, nullptr, nullptr);
    }

    std::lock_guard lock(logMutex);
    OutputDebugStringW(line.c_str());

    FILE* file = nullptr;
    if (_wfopen_s(&file, logPath().c_str(), L"ab") == 0 && file != nullptr) {
        std::fwrite(utf8.data(), 1, utf8.size(), file);
        std::fclose(file);
    }
}

} // namespace fc
