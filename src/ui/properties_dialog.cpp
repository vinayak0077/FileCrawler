#include "ui/properties_dialog.hpp"
#include "ui/form.hpp"
#include "ui/message_dialog.hpp"
#include <thread>

#include <objbase.h>
#include <shellapi.h>
#include <shlwapi.h>

#include <cstdint>
#include <cwchar>
#include <iterator>
#include <memory>
#include <string>

#include "platform/folder_size_job.hpp"

namespace fc::ui {

namespace {

constexpr UINT metadataReady = WM_APP + 61, sizeReady = WM_APP + 62, saved = WM_APP + 63;
const wchar_t* const kLabels[] = {L"Name", L"Path", L"Type", L"Size", L"Created", L"Modified", L"Accessed", L"Attributes"};

std::wstring formatBytes(uint64_t size) {
    wchar_t human[32] = {};
    StrFormatByteSizeW(static_cast<LONGLONG>(size), human, static_cast<UINT>(std::size(human)));
    wchar_t text[96] = {};
    swprintf_s(text, L"%s (%llu bytes)", human, size);
    return text;
}

std::wstring formatTime(const FILETIME& fileTime) {
    SYSTEMTIME utc{};
    SYSTEMTIME local{};
    if ((fileTime.dwLowDateTime == 0 && fileTime.dwHighDateTime == 0) ||
        !FileTimeToSystemTime(&fileTime, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) {
        return {};
    }
    wchar_t text[32] = {};
    swprintf_s(text, L"%04d-%02d-%02d %02d:%02d:%02d", local.wYear, local.wMonth, local.wDay,
               local.wHour, local.wMinute, local.wSecond);
    return text;
}

std::wstring attributesText(DWORD attributes) {
    struct Flag {
        DWORD bit;
        const wchar_t* name;
    };
    constexpr Flag kFlags[] = {
        {FILE_ATTRIBUTE_READONLY, L"Read-only"},     {FILE_ATTRIBUTE_HIDDEN, L"Hidden"},
        {FILE_ATTRIBUTE_SYSTEM, L"System"},          {FILE_ATTRIBUTE_ARCHIVE, L"Archive"},
        {FILE_ATTRIBUTE_COMPRESSED, L"Compressed"},  {FILE_ATTRIBUTE_ENCRYPTED, L"Encrypted"},
        {FILE_ATTRIBUTE_REPARSE_POINT, L"Reparse point"}, {FILE_ATTRIBUTE_OFFLINE, L"Offline"},
        {FILE_ATTRIBUTE_SPARSE_FILE, L"Sparse"}, {FILE_ATTRIBUTE_NOT_CONTENT_INDEXED, L"Not indexed"},
        {FILE_ATTRIBUTE_TEMPORARY, L"Temporary"},
    };
    std::wstring text;
    for (const Flag& flag : kFlags) {
        if ((attributes & flag.bit) == 0) continue;
        if (!text.empty()) text += L", ";
        text += flag.name;
    }
    wchar_t bits[24]{};
    swprintf_s(bits, L"0x%08lX", attributes);
    if (attributes == FILE_ATTRIBUTE_NORMAL) return L"Normal";
    return text.empty() ? std::wstring(bits) : text + L" (" + bits + L")";
}

class Properties final : public Form {
    Path path_;
    WIN32_FILE_ATTRIBUTE_DATA data_{};
    SHFILEINFOW type_{};
    DWORD error_{};
    std::thread io_;
    platform::FolderSizeJob size_;
    bool editable_ = false, saving_ = false;

    void value(int index, const Path& text)
    {
        SetDlgItemTextW(dlg, 100 + index, text.c_str());
    }
    void build() override
    {
        for (int i = 0; i < 8; ++i) {
            add(L"STATIC", kLabels[i], 0, 16, 16 + i * 28, 88, 22);
            add(L"EDIT", L"", 100 + i, 108, 16 + i * 28, 372, 22, WS_TABSTOP | ES_AUTOHSCROLL | ES_READONLY);
        }
        const auto leaf = path_.substr(path_.find_last_of(L"\\/") + 1);
        value(0, leaf.empty() ? path_ : leaf);
        value(1, path_);
        value(3, L"Reading...");
        add(L"BUTTON", L"Read-only", 200, 108, 240, 120, 24, WS_DISABLED | WS_TABSTOP | BS_AUTOCHECKBOX);
        add(L"BUTTON", L"Hidden", 201, 240, 240, 120, 24, WS_DISABLED | WS_TABSTOP | BS_AUTOCHECKBOX);
        button(L"OK", IDOK, 288, 278, 92, true);
        button(L"Cancel", IDCANCEL, 388, 278, 92);
        io_ = std::thread([this] {
            if (!GetFileAttributesExW(path_.c_str(), GetFileExInfoStandard, &data_)) error_ = GetLastError();
            if (!error_) {
                const auto hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                SHGetFileInfoW(path_.c_str(), data_.dwFileAttributes, &type_, sizeof(type_),
                               SHGFI_TYPENAME | SHGFI_USEFILEATTRIBUTES);
                if (SUCCEEDED(hr)) CoUninitialize();
            }
            PostMessageW(dlg, metadataReady, 0, 0);
        });
    }
    void closing() override
    {
        if (io_.joinable()) {
            CancelSynchronousIo(io_.native_handle());
            io_.join();
        }
        size_.stop();
    }
    void populate()
    {
        if (error_) {
            for (int i = 2; i < 8; ++i) value(i, L"Unavailable");
            value(7, L"Cannot read attributes (error " + std::to_wstring(error_) + L")");
            return;
        }
        const DWORD a = data_.dwFileAttributes;
        const bool dir = (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
        editable_ = !(a & FILE_ATTRIBUTE_REPARSE_POINT);
        value(2, type_.szTypeName[0] ? type_.szTypeName : dir ? L"Folder" : L"File");
        if (!dir) value(3, formatBytes((static_cast<uint64_t>(data_.nFileSizeHigh) << 32) | data_.nFileSizeLow));
        else if (!editable_) value(3, L"Link target not followed");
        else {
            value(3, L"Calculating...");
            size_.start(path_, dlg, sizeReady);
        }
        value(4, formatTime(data_.ftCreationTime));
        value(5, formatTime(data_.ftLastWriteTime));
        value(6, formatTime(data_.ftLastAccessTime));
        value(7, attributesText(a));
        CheckDlgButton(dlg, 200, (a & FILE_ATTRIBUTE_READONLY) ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dlg, 201, (a & FILE_ATTRIBUTE_HIDDEN) ? BST_CHECKED : BST_UNCHECKED);
        for (int id : {200, 201}) EnableWindow(GetDlgItem(dlg, id), editable_);
    }
    void save()
    {
        if (saving_) return;
        constexpr DWORD mask = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN;
        const DWORD selected = (IsDlgButtonChecked(dlg, 200) == BST_CHECKED ? FILE_ATTRIBUTE_READONLY : 0) |
                               (IsDlgButtonChecked(dlg, 201) == BST_CHECKED ? FILE_ATTRIBUTE_HIDDEN : 0);
        if (!editable_ || (data_.dwFileAttributes & mask) == selected) { EndDialog(dlg, IDOK); return; }
        saving_ = true;
        for (int id : {200, 201, IDOK, IDCANCEL}) EnableWindow(GetDlgItem(dlg, id), FALSE);
        io_ = std::thread([this, selected] {
            error_ = 0;
            HANDLE file = CreateFileW(path_.c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (file == INVALID_HANDLE_VALUE) error_ = GetLastError();
            else {
                FILE_BASIC_INFO current{};
                if (!GetFileInformationByHandleEx(file, FileBasicInfo, &current, sizeof(current))) error_ = GetLastError();
                else if (current.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) error_ = ERROR_ACCESS_DENIED;
                else {
                    FILE_BASIC_INFO changed{};
                    changed.FileAttributes = (current.FileAttributes & ~(mask | FILE_ATTRIBUTE_NORMAL)) | selected;
                    if (!changed.FileAttributes) changed.FileAttributes = FILE_ATTRIBUTE_NORMAL;
                    if (!SetFileInformationByHandle(file, FileBasicInfo, &changed, sizeof(changed))) error_ = GetLastError();
                }
                CloseHandle(file);
            }
            PostMessageW(dlg, saved, 0, 0);
        });
    }
    bool event(UINT msg, WPARAM wp, LPARAM) override
    {
        if (msg == metadataReady) { io_.join(); populate(); }
        else if (msg == sizeReady) {
            size_.stop();
            auto text = formatBytes(size_.bytes);
            if (size_.links) text += L"  (links skipped: " + std::to_wstring(size_.links) + L")";
            if (size_.error) text = L"Partial (error " + std::to_wstring(size_.error) + L")  " + text;
            value(3, text);
        } else if (msg == saved) {
            io_.join();
            saving_ = false;
            if (!error_) EndDialog(dlg, IDOK);
            else {
                for (int id : {200, 201, IDOK, IDCANCEL}) EnableWindow(GetDlgItem(dlg, id), TRUE);
                MessageDialog::show(dlg, L"Could not change attributes (error " + std::to_wstring(error_) + L").", theme, true);
            }
        } else if (msg == WM_COMMAND && LOWORD(wp) == IDOK) save();
        else return false;
        return true;
    }
public:
    Properties(const Theme& t, Path path) : Form(t), path_(std::move(path)) {}
    ~Properties() override { closing(); }
};
} // namespace

void PropertiesDialog::show(HWND owner, const Path& path, const Theme& theme)
{
    Properties(theme, path).run(owner, L"Properties", 496, 324, IDOK);
}
} // namespace fc::ui
