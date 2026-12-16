#include "ui/properties_dialog.hpp"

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

constexpr UINT kJobDoneMessage = WM_APP + 1;  // WM_FC_JOB_DONE
constexpr int kRowCount = 8;
constexpr int kSizeRow = 3;
constexpr int kFirstValueId = 100;
constexpr int kReadOnlyId = 200;
constexpr int kHiddenId = 201;
constexpr int kRowHeight = 24;
constexpr int kLabelWidth = 80;
constexpr int kValueWidth = 340;
constexpr int kMargin = 12;
constexpr int kButtonWidth = 80;
constexpr int kButtonHeight = 26;

const wchar_t* const kLabels[kRowCount] = {L"Name:",     L"Path:",     L"Type:",     L"Size:",
                                           L"Created:",  L"Modified:", L"Accessed:", L"Attributes:"};

struct State {
    Path path;
    bool isDirectory = false;
    bool editable = false;  // true only when attributes were read and the item is not a reparse point
    DWORD attributes = 0;
    platform::FolderSizeJob job;
};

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
        {FILE_ATTRIBUTE_REPARSE_POINT, L"Reparse point"},
    };
    std::wstring text;
    for (const Flag& flag : kFlags) {
        if ((attributes & flag.bit) == 0) continue;
        if (!text.empty()) text += L", ";
        text += flag.name;
    }
    return text.empty() ? L"Normal" : text;
}

void addChild(HWND dlg, const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y,
              int w, int h, UINT dpi) {
    auto px = [dpi](int v) { return MulDiv(v, static_cast<int>(dpi), 96); };
    HWND child = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w), px(h),
                                 dlg, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 GetModuleHandleW(nullptr), nullptr);
    if (child) SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
}

void initDialog(HWND dlg, State& state) {
    const UINT dpi = GetDpiForWindow(dlg);
    const Path& path = state.path;

    // shortcut: one GetFileAttributesExW on the UI thread; a slow network path can stall here.
    WIN32_FILE_ATTRIBUTE_DATA data{};
    const bool found = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) != 0;
    const wchar_t* leaf = PathFindFileNameW(path.c_str());

    std::wstring values[kRowCount];
    values[0] = (*leaf != L'\0') ? leaf : path;
    values[1] = path;
    if (found) {
        state.isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        state.attributes = data.dwFileAttributes;
        // Reparse points are left read-only: SetFileAttributesW may act on the link target.
        state.editable = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
        SHFILEINFOW info{};
        SHGetFileInfoW(path.c_str(), data.dwFileAttributes, &info, sizeof(info),
                       SHGFI_TYPENAME | SHGFI_USEFILEATTRIBUTES);
        values[2] = info.szTypeName;
        const uint64_t size = (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
        values[3] = state.isDirectory ? L"Calculating..." : formatBytes(size);
        values[4] = formatTime(data.ftCreationTime);
        values[5] = formatTime(data.ftLastWriteTime);
        values[6] = formatTime(data.ftLastAccessTime);
        values[7] = attributesText(data.dwFileAttributes);
    } else {
        values[2] = values[3] = values[4] = values[5] = values[6] = values[7] = L"Unavailable";
    }

    const int valueX = kMargin + kLabelWidth + 8;
    for (int i = 0; i < kRowCount; ++i) {
        const int y = kMargin + i * kRowHeight;
        addChild(dlg, L"STATIC", kLabels[i], SS_LEFT | SS_NOPREFIX, 0, kMargin, y, kLabelWidth, 20, dpi);
        const DWORD style = SS_NOPREFIX | (i == 1 ? SS_PATHELLIPSIS : SS_ENDELLIPSIS);
        addChild(dlg, L"STATIC", values[i].c_str(), style, kFirstValueId + i, valueX, y, kValueWidth, 20,
                 dpi);
    }

    const int checkY = kMargin + kRowCount * kRowHeight + 4;
    addChild(dlg, L"BUTTON", L"Read-only", WS_TABSTOP | BS_AUTOCHECKBOX, kReadOnlyId, valueX, checkY, 120,
             20, dpi);
    addChild(dlg, L"BUTTON", L"Hidden", WS_TABSTOP | BS_AUTOCHECKBOX, kHiddenId, valueX + 130, checkY, 120,
             20, dpi);
    CheckDlgButton(dlg, kReadOnlyId, (state.attributes & FILE_ATTRIBUTE_READONLY) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, kHiddenId, (state.attributes & FILE_ATTRIBUTE_HIDDEN) ? BST_CHECKED : BST_UNCHECKED);
    if (!state.editable) {
        EnableWindow(GetDlgItem(dlg, kReadOnlyId), FALSE);
        EnableWindow(GetDlgItem(dlg, kHiddenId), FALSE);
    }

    const int clientW = kMargin * 2 + kLabelWidth + 8 + kValueWidth;
    const int buttonY = checkY + kRowHeight + 4;
    const int clientH = buttonY + kButtonHeight + kMargin;
    addChild(dlg, L"BUTTON", L"OK", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK,
             clientW - kMargin - 2 * kButtonWidth - 8, buttonY, kButtonWidth, kButtonHeight, dpi);
    addChild(dlg, L"BUTTON", L"Cancel", WS_TABSTOP | BS_PUSHBUTTON, IDCANCEL, clientW - kMargin - kButtonWidth,
             buttonY, kButtonWidth, kButtonHeight, dpi);

    RECT rc{0, 0, MulDiv(clientW, static_cast<int>(dpi), 96), MulDiv(clientH, static_cast<int>(dpi), 96)};
    AdjustWindowRectExForDpi(&rc, static_cast<DWORD>(GetWindowLongW(dlg, GWL_STYLE)), FALSE,
                             static_cast<DWORD>(GetWindowLongW(dlg, GWL_EXSTYLE)), dpi);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    RECT area{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (HWND owner = GetWindow(dlg, GW_OWNER)) GetWindowRect(owner, &area);
    SetWindowPos(dlg, nullptr, (area.left + area.right - w) / 2, (area.top + area.bottom - h) / 2, w, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);

    if (state.isDirectory) state.job.start(path, dlg, kJobDoneMessage);
}

// Returns false (and keeps the dialog open) if the write fails.
bool applyAttributes(HWND dlg, const State& state) {
    if (!state.editable) return true;
    DWORD attrs = state.attributes;
    auto apply = [&](int id, DWORD bit) {
        if (IsDlgButtonChecked(dlg, id) == BST_CHECKED) {
            attrs |= bit;
        } else {
            attrs &= ~bit;
        }
    };
    apply(kReadOnlyId, FILE_ATTRIBUTE_READONLY);
    apply(kHiddenId, FILE_ATTRIBUTE_HIDDEN);
    if (attrs == state.attributes) return true;
    if (SetFileAttributesW(state.path.c_str(), attrs != 0 ? attrs : FILE_ATTRIBUTE_NORMAL)) return true;
    MessageBoxW(dlg, L"Could not change the attributes.", L"Properties", MB_OK | MB_ICONWARNING);
    return false;
}

INT_PTR CALLBACK dialogProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG:
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        initDialog(dlg, *reinterpret_cast<State*>(lp));
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            const auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(dlg, DWLP_USER));
            if (state && !applyAttributes(dlg, *state)) return TRUE;
            EndDialog(dlg, 0);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, 0);
            return TRUE;
        }
        return FALSE;
    case kJobDoneMessage: {
        const std::unique_ptr<uint64_t> total(reinterpret_cast<uint64_t*>(lp));
        SetDlgItemTextW(dlg, kFirstValueId + kSizeRow, formatBytes(*total).c_str());
        return TRUE;
    }
    case WM_DESTROY: {
        auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(dlg, DWLP_USER));
        if (state) state->job.stop();
        MSG pending{};
        while (PeekMessageW(&pending, dlg, kJobDoneMessage, kJobDoneMessage, PM_REMOVE)) {
            delete reinterpret_cast<uint64_t*>(pending.lParam);
        }
        return FALSE;
    }
    default:
        return FALSE;
    }
}

}  // namespace

void PropertiesDialog::show(HWND owner, const Path& path) {
    State state;
    state.path = path;

    alignas(DWORD) unsigned char buffer[96] = {};
    auto* tmpl = reinterpret_cast<DLGTEMPLATE*>(buffer);
    tmpl->style = DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    tmpl->cx = 10;
    tmpl->cy = 10;
    // Layout after the header: menu (WORD), class (WORD), then the title.
    auto* title = reinterpret_cast<wchar_t*>(buffer + sizeof(DLGTEMPLATE) + 2 * sizeof(WORD));
    wcscpy_s(title, 16, L"Properties");

    DialogBoxIndirectParamW(GetModuleHandleW(nullptr), tmpl, owner, dialogProc,
                            reinterpret_cast<LPARAM>(&state));
}

}  // namespace fc::ui
