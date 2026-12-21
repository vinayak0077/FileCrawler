#include "ui/input_dialog.hpp"
#include "ui/message_dialog.hpp"
#include "ui/notification.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
using namespace fc::ui;

void check(bool ok, int line)
{
    if (!ok) {
        std::fprintf(stderr, "Dialog test failed on line %d\n", line);
        std::exit(1);
    }
}
#define CHECK(condition) check(!!(condition), __LINE__)

enum class Action { Accept, Escape, Close, Safe, Confirm, CopySelection };
Action action;
int step;
BYTE originalKeys[256]{};

// Drive only the modal thread's queue. Never inject input into the desktop.
void CALLBACK drive(HWND, UINT, UINT_PTR timer, DWORD)
{
    const HWND dlg = GetActiveWindow();
    CHECK(dlg && GetDlgItem(dlg, IDOK) && GetDlgItem(dlg, 100));
    const HWND focus = GetFocus();
    CHECK(focus && GetParent(focus) == dlg);
    auto key = [focus](UINT vk) { CHECK(PostMessageW(focus, WM_KEYDOWN, vk, 1)); };
    switch (action) {
    case Action::Accept:
        if (step == 0) {
            CHECK(focus == GetDlgItem(dlg, 101));
            DWORD start{}, end{};
            SendMessageW(focus, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
            CHECK(start == 0 && end == 4);
            CHECK(SetWindowTextW(focus, L"\u0928\u092f\u093e.txt"));
            key(VK_TAB);
        } else if (step == 1) {
            CHECK(focus == GetDlgItem(dlg, IDOK));
            BYTE keys[256]{};
            keys[VK_SHIFT] = 0x80;
            CHECK(SetKeyboardState(keys));
            key(VK_TAB);
        } else {
            CHECK(focus == GetDlgItem(dlg, 101));
            BYTE keys[256]{};
            CHECK(SetKeyboardState(keys));
            key(VK_RETURN);
            break;
        }
        ++step;
        return;
    case Action::Safe:
        CHECK(focus == GetDlgItem(dlg, IDCANCEL));
        CHECK(LOWORD(SendMessageW(dlg, DM_GETDEFID, 0, 0)) == IDCANCEL);
        key(VK_RETURN);
        break;
    case Action::Confirm:
        if (step++ == 0) {
            CHECK(focus == GetDlgItem(dlg, IDCANCEL));
            BYTE keys[256]{};
            keys[VK_SHIFT] = 0x80;
            CHECK(SetKeyboardState(keys));
            key(VK_TAB);
            return;
        }
        CHECK(focus == GetDlgItem(dlg, IDOK));
        key(VK_SPACE);
        CHECK(PostMessageW(focus, WM_KEYUP, VK_SPACE, 0));
        break;
    case Action::Close:
        CHECK(PostMessageW(dlg, WM_CLOSE, 0, 0));
        break;
    case Action::Escape:
        key(VK_ESCAPE);
        break;
    case Action::CopySelection:
        if (step++ == 0) {
            CHECK(focus == GetDlgItem(dlg, IDOK));
            key(VK_TAB);
            return;
        }
        CHECK(focus == GetDlgItem(dlg, 100));
        CHECK(GetWindowLongW(focus, GWL_STYLE) & ES_READONLY);
        CHECK(SendMessageW(focus, EM_GETLINECOUNT, 0, 0) > 10);
        SendMessageW(focus, WM_CHAR, 1, 0);
        DWORD end{};
        SendMessageW(focus, EM_GETSEL, 0, reinterpret_cast<LPARAM>(&end));
        CHECK(end == static_cast<DWORD>(GetWindowTextLengthW(focus)));
        key(VK_ESCAPE);
        break;
    }
    CHECK(KillTimer(nullptr, timer));
    step = -1;
}

void arm(Action next)
{
    action = next;
    step = 0;
    BYTE keys[256]{};
    CHECK(SetKeyboardState(keys));
    CHECK(SetTimer(nullptr, 0, 20, drive));
}

void exercise(HWND host, const Theme& t)
{
    arm(Action::Accept);
    CHECK(promptForText(host, L"Rename", L"Name", L"file.txt", t) == L"\u0928\u092f\u093e.txt");
    CHECK(step == -1);
    arm(Action::Escape);
    CHECK(!promptForText(host, L"Rename", L"Name", L".hidden"));
    CHECK(step == -1);
    arm(Action::Safe);
    CHECK(!MessageDialog::confirm(host, L"Delete?", t, true));
    CHECK(step == -1);
    arm(Action::Confirm);
    CHECK(MessageDialog::confirm(host, L"Continue?", t));
    CHECK(step == -1);
    arm(Action::Close);
    CHECK(!MessageDialog::confirm(host, L"Delete?", t, true));
    CHECK(step == -1);
    arm(Action::CopySelection);
    MessageDialog::show(host, std::wstring(4096, L'x') + L"\r\nA & B", t, true);
    CHECK(step == -1);
    CHECK(IsWindowEnabled(host));
    Notification note;
    const auto focus = GetFocus();
    CHECK(note.show(host, L"First", t));
    const HWND first = note.handle();
    CHECK(note.show(host, L"Second", t));
    CHECK(note.handle() == first);
    SendMessageW(first, WM_TIMER, 1, 0); // stale expiry from the first message
    CHECK(note.handle() == first);
    CHECK(GetFocus() == focus);
    note.dismiss();
    CHECK(!note.handle());
    CHECK(note.show(host, L"Destructor cleanup", t));
}

DWORD resources(DWORD type)
{
    return GetGuiResources(GetCurrentProcess(), type);
}
} // namespace

int main()
{
    CHECK(GetKeyboardState(originalKeys));
    HWND host = CreateWindowExW(0, L"STATIC", L"FileCrawler UI tests", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                50, 50, 640, 480, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(host);
    exercise(host, Theme::light());
    exercise(host, Theme::dark());
    const DWORD gdi = resources(GR_GDIOBJECTS), user = resources(GR_USEROBJECTS);
    CHECK(gdi && user);
    for (int i = 0; i < 12; ++i) exercise(host, i % 2 ? Theme::dark() : Theme::light());
    CHECK(resources(GR_GDIOBJECTS) <= gdi);
    CHECK(resources(GR_USEROBJECTS) <= user);
    Notification note;
    CHECK(note.show(host, L"Expires", Theme::dark(), 1000));
    const ULONGLONG start = GetTickCount64();
    while (note.handle()) {
        CHECK(GetTickCount64() - start < 4000);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 200, QS_ALLINPUT);
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    CHECK(GetTickCount64() - start >= 900);
    CHECK(note.show(host, L"Host shutdown", Theme::light()));
    CHECK(DestroyWindow(host));
    CHECK(!note.handle());
    CHECK(SetKeyboardState(originalKeys));
}
