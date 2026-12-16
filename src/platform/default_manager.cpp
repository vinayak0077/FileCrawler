#include "platform/default_manager.hpp"

#include <windows.h>

#include <cwchar>
#include <string>

namespace fc::platform {

namespace {

const wchar_t* const kKeys[] = {
    L"Software\\Classes\\Directory\\shell\\open",
    L"Software\\Classes\\Drive\\shell\\open",
};

bool ownCommand(std::wstring& command) {
    wchar_t exe[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    // shortcut: paths longer than MAX_PATH are refused, upgrade if the app is ever installed that deep.
    if (n == 0 || n >= MAX_PATH) return false;
    command = L"\"";
    command += exe;
    command += L"\" \"%1\"";
    return true;
}

bool restoreKey(const wchar_t* key) {
    const LSTATUS status = RegDeleteTreeW(HKEY_CURRENT_USER, key);
    return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
}

}  // namespace

bool isDefaultManager() {
    std::wstring want;
    if (!ownCommand(want)) return false;
    for (const wchar_t* key : kKeys) {
        const std::wstring sub = std::wstring(key) + L"\\command";
        wchar_t have[1024] = {};
        DWORD size = sizeof(have) - sizeof(wchar_t);
        if (RegGetValueW(HKEY_CURRENT_USER, sub.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, have, &size) !=
                ERROR_SUCCESS ||
            _wcsicmp(have, want.c_str()) != 0) {
            return false;
        }
    }
    return true;
}

bool restoreExplorer() {
    bool ok = true;
    for (const wchar_t* key : kKeys) ok = restoreKey(key) && ok;
    return ok;
}

bool setDefaultManager(bool enable) {
    if (!enable) return restoreExplorer();
    std::wstring command;
    if (!ownCommand(command)) return false;
    const DWORD bytes = static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t));
    for (const wchar_t* key : kKeys) {
        const std::wstring sub = std::wstring(key) + L"\\command";
        if (RegSetKeyValueW(HKEY_CURRENT_USER, sub.c_str(), nullptr, REG_SZ, command.c_str(), bytes) !=
            ERROR_SUCCESS) {
            restoreExplorer();
            return false;
        }
    }
    return true;
}

}  // namespace fc::platform
