#include "ui/main_window.hpp"
#include "ui/message_dialog.hpp"
#include "ui/properties_dialog.hpp"
#include "ui/operation_dialogs.hpp"
#include <filesystem>
#include <fstream>
#include <random>

#include <ole2.h>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace fc;
using namespace fc::ui;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Window check failed at line %d\n", __LINE__); std::exit(1); } } while (0)

void CALLBACK closeWarning(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    const HWND dlg = GetActiveWindow();
    CHECK(GetDlgItem(dlg, IDOK) && GetDlgItem(dlg, 100));
    PostMessageW(dlg, WM_CLOSE, 0, 0);
}

void CALLBACK closeForm(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    HWND dlg = GetActiveWindow();
    CHECK(dlg && GetDlgItem(dlg, IDCANCEL));
    PostMessageW(dlg, WM_CLOSE, 0, 0);
}

void CALLBACK chooseZipLocation(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    HWND dlg = GetActiveWindow();
    CHECK(dlg && GetDlgItem(dlg, 106));
    wchar_t label[32]{};
    GetDlgItemTextW(dlg, 106, label, 32);
    CHECK(std::wstring(label) == L"Browse...");
    auto click = [dlg](int control) { SendDlgItemMessageW(dlg, control, BM_CLICK, 0, 0); };
    click(110); // This PC
    CHECK(GetWindowTextLengthW(GetDlgItem(dlg, 101)) == 0);
    click(112); // Suggested
    wchar_t value[32768]{};
    GetDlgItemTextW(dlg, 101, value, 32768);
    CHECK(std::filesystem::path(value).filename() == L"Demo");
    click(111); // ZIP location
    click(105);
    click(IDOK);
}

void exercise()
{
    MainWindow host;
    CHECK(host.create(GetModuleHandleW(nullptr)).ok());
    host.show(SW_SHOWNORMAL);
    const HWND window = host.handle();
    CHECK(host.sidebarCompact());
    const auto narrow = host.layout().listRect.left;
    int toggles = 0;
    host.onSidebarModeChanged = [&](bool compact) {
        ++toggles;
        CHECK(compact == host.sidebarCompact());
    };
    SendMessageW(window, WM_COMMAND, kCommandSidebar, 0);
    CHECK(!host.sidebarCompact() && host.layout().listRect.left > narrow);
    SendMessageW(window, WM_COMMAND, kCommandSidebar, 0);
    CHECK(host.sidebarCompact() && host.layout().listRect.left == narrow && toggles == 2);
    host.onSidebarModeChanged = {};
    auto& list = host.fileList();
    const HWND view = list.handle();
    Performance saved;
    host.onPerformanceChanged = [&](const Performance& p) { saved=p; };
    host.setSettingsVisible(true);
    auto clickSetting = [window](int id) {
        CHECK(IsWindowVisible(GetDlgItem(window,id)));
        SendDlgItemMessageW(window,id,BM_CLICK,0,0);
    };
    clickSetting(7100); // Performance
    CHECK(!IsWindowVisible(GetDlgItem(window,7102)));
    clickSetting(7101); // Pro
    CHECK(saved.active() && saved.scene == Scene::Crawler);
    clickSetting(7106);
    CHECK(!saved.active() && !IsWindowVisible(GetDlgItem(window,7110)));
    clickSetting(7106);
    for (int i=7102;i<=7105;++i) clickSetting(i);
    CHECK(saved.split && saved.glass && saved.fluid && saved.depth);
    CHECK(IsWindowVisible(GetDlgItem(window,7110)));
    host.setSettingsVisible(false);
    CHECK(IsWindowVisible(view));
    CHECK(host.layout().listRect.right < host.layout().statusBarRect.right);
    RECT previous{};
    GetWindowRect(window,&previous);
    SetWindowPos(window,nullptr,0,0,340,480,SWP_NOMOVE|SWP_NOZORDER);
    CHECK(host.layout().listRect.right == host.layout().statusBarRect.right);
    SetWindowPos(window,nullptr,0,0,previous.right-previous.left,previous.bottom-previous.top,SWP_NOMOVE|SWP_NOZORDER);
    CHECK(host.layout().listRect.right < host.layout().statusBarRect.right);
    for (Scene scene : {Scene::Guardian,Scene::Hanging,Scene::Crawler,Scene::Solar}) {
        saved.scene=scene;
        host.setPerformance(saved);
        SendMessageW(view,WM_TIMER,Backdrop::timer,0);
        UpdateWindow(view);
    }
    host.setSettingsVisible(true);
    clickSetting(7100);
    clickSetting(7101); // Pro off
    CHECK(!saved.pro && saved.scene == Scene::Solar);
    clickSetting(7100);
    CHECK(IsWindowVisible(GetDlgItem(window,kCommandCrawlerSettings)));
    host.setSettingsVisible(false);
    CHECK(host.layout().listRect.right == host.layout().statusBarRect.right);
    host.onPerformanceChanged={};
    SetFocus(view);
    auto& panel = host.statusBar().transfers;
    OpJob tiny;
    panel.begin(tiny, L"Copying...", false);
    CHECK(panel.reserved() == 0);
    panel.finish(L"Done");
    CHECK(panel.reserved() == 0);
    OpJob longJob;
    panel.begin(longJob, L"Extracting...", true);
    longJob.advance(123, 456);
    longJob.item(L"Test item");
    const auto until = GetTickCount64() + 1500;
    while (!panel.reserved() && GetTickCount64() < until) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
    CHECK(panel.reserved() > 0);
    panel.toggle();
    SetWindowPos(window, nullptr, 0, 0, 360, 420, SWP_NOMOVE | SWP_NOZORDER);
    CHECK(panel.reserved() <= host.layout().statusBarRect.right / 2);
    MSG cancel{};
    cancel.hwnd = GetFocus();
    cancel.message = WM_KEYDOWN;
    cancel.wParam = VK_DELETE;
    CHECK(panel.key(cancel) && longJob.cancel);
    panel.finish(L"Cancelled");
    panel.dismiss();
    SetFocus(view);
    host.notify(L"Test notification");
    const HWND note = FindWindowExW(window, nullptr, L"Static", L"Test notification");
    CHECK(note && GetFocus() == view);
    SetWindowPos(window, nullptr, 0, 0, 850, 560, SWP_NOMOVE | SWP_NOZORDER);
    RECT bounds{}, bar{};
    GetWindowRect(note, &bounds);
    GetWindowRect(host.statusBar().handle(), &bar);
    CHECK(bounds.bottom < bar.top && GetFocus() == view);
    ShowWindow(window, SW_MINIMIZE);
    CHECK(!IsWindow(note));
    ShowWindow(window, SW_RESTORE);
    for (int i = 0; i < 3; ++i) {
        SetFocus(view);
        CHECK(SetTimer(nullptr, 0, 25, closeWarning));
        MessageDialog::show(window, L"Test failure (error 5)", host.theme(), true);
        CHECK(GetFocus() == view);
    }

    namespace fs = std::filesystem;
    const auto scratch = fs::temp_directory_path() / ("FC-dialog-" + std::to_string(std::random_device{}()));
    CHECK(fs::create_directory(scratch));
    FileOp extract;
    extract.kind = FileOpKind::Extract;
    extract.destination = (scratch / "Demo").native();
    CHECK(SetTimer(nullptr, 0, 75, closeForm));
    CHECK(!archiveOptions(window, host.theme(), extract));
    CHECK(!fs::exists(extract.destination));
    extract.sources = {(scratch / "Demo.zip").native()};
    CHECK(SetTimer(nullptr, 0, 75, chooseZipLocation));
    CHECK(archiveOptions(window, host.theme(), extract));
    CHECK(extract.destination == scratch.native() && extract.openAfter);
    CHECK(fs::is_empty(scratch));
    CHECK(SetTimer(nullptr, 0, 50, closeForm));
    PropertiesDialog::show(window, scratch.native(), host.theme());
    auto pump = [](ULONGLONG ms) {
        auto end = GetTickCount64() + ms;
        while (GetTickCount64() < end) {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
            MSG event{};
            while (PeekMessageW(&event, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&event);
        }
    };
    auto& search = host.searchBox();
    int live = 0, entered = 0, escaped = 0;
    search.onLive = [&](std::wstring q) { if (!q.empty()) { ++live; CHECK(q == L"\u65e5"); } };
    search.onSearch = [&](std::wstring q) { ++entered; CHECK(q == L"a"); };
    search.onCancel = [&] { ++escaped; };
    SetFocus(search.handle());
    SetWindowTextW(search.handle(), L"a");
    SendMessageW(search.handle(), WM_KEYDOWN, VK_RETURN, 0);
    CHECK(entered == 1);
    SendMessageW(search.handle(), WM_IME_STARTCOMPOSITION, 0, 0);
    SetWindowTextW(search.handle(), L"draft");
    pump(230);
    CHECK(!live);
    SendMessageW(search.handle(), WM_IME_ENDCOMPOSITION, 0, 0);
    SetWindowTextW(search.handle(), L"b");
    const auto typed = GetTickCount64();
    SetWindowTextW(search.handle(), L"\u65e5");
    while (!live && GetTickCount64() - typed < 1500) pump(10);
    std::printf("Live delay %llu ms\n", GetTickCount64() - typed);
    CHECK(live == 1);
    SetWindowTextW(search.handle(), L"cancel");
    SendMessageW(search.handle(), WM_KEYDOWN, VK_ESCAPE, 0);
    pump(230);
    CHECK(escaped == 1 && search.text().empty() && live == 1);
    search.onLive = {};
    search.onSearch = {};
    search.onCancel = {};
    auto& preview = host.previewPane();
    FileEntry sample;
    sample.name = L"example.txt";
    sample.path = (scratch / sample.name).native();
    std::ofstream(fs::path(sample.path)) << "hello";
    preview.setSelection(&sample);
    for (int i = 0; i < 100; ++i) {
        preview.setVisible(true);
        preview.setVisible(false);
    }
    preview.setVisible(true);
    const auto child = FindWindowExW(preview.handle(), nullptr, L"Edit", nullptr);
    const auto untilReady = GetTickCount64() + 3000;
    while (GetWindowTextLengthW(child) != 5 && GetTickCount64() < untilReady) pump(10);
    CHECK(child && GetWindowTextLengthW(child) == 5);
    preview.setVisible(false);
    preview.setSelection(nullptr);
    CHECK(fs::remove(sample.path));
    CHECK(fs::remove(scratch));
    SetFocus(view);

    // No shell operation is attached. These are in-memory owner-data rows.
    Listing rows;
    rows.folder = L"C:\\FileCrawler-UI-test";
    FileEntry item;
    item.name = L"example.txt";
    item.path = rows.folder + L"\\" + item.name;
    rows.entries.push_back(item);
    // Simulate a native hover notification with an unclipped DC. Row zero
    // must not erase row one even if a new animation frame is pending.
    {
        Listing two = rows;
        FileEntry other = item;
        other.name = L"second.txt";
        other.path = rows.folder + L"\\" + other.name;
        two.entries.push_back(other);
        Performance animated;
        animated.pro = true;
        animated.depth = true;
        animated.fluid = true;
        list.setPerformance(animated);
        // App::showListing suspends redraw around both setListing and restoreView.
        // The inner restore must leave that transaction in control.
        SendMessageW(view, WM_SETREDRAW, FALSE, 0);
        const auto visibleBefore = GetWindowLongPtrW(view, GWL_STYLE) & WS_VISIBLE;
        list.setListing(two);
        list.restoreView(0, item.name);
        CHECK((GetWindowLongPtrW(view, GWL_STYLE) & WS_VISIBLE) == visibleBefore);
        SendMessageW(view, WM_SETREDRAW, TRUE, 0);
        CHECK(IsWindowVisible(view));
        UpdateWindow(view);
        RECT client{};
        GetClientRect(view, &client);
        HDC screen = GetDC(view);
        HDC mem = CreateCompatibleDC(screen);
        HBITMAP image = CreateCompatibleBitmap(screen,client.right,client.bottom);
        CHECK(mem && image);
        auto previous = SelectObject(mem,image);
        ReleaseDC(view,screen);
        for (auto mode : {ViewMode::Details, ViewMode::Medium, ViewMode::List}) {
            list.setViewMode(mode);
            UpdateWindow(view);
            RECT untouched{};
            CHECK(ListView_GetItemRect(view,1,&untouched,LVIR_BOUNDS));
            const int x=untouched.left+3, y=untouched.top+3;
            const COLORREF marker=RGB(247,13,198);
            CHECK(SetPixelV(mem,x,y,marker));
            NMLVCUSTOMDRAW event{};
            event.nmcd.hdr.code=NM_CUSTOMDRAW;
            event.nmcd.hdr.hwndFrom=view;
            event.nmcd.hdc=mem;
            event.nmcd.dwItemSpec=0;
            LRESULT reply=0;
            // Even the first four hover changes after switching views must
            // leave no pending whole-window invalidation from an animation tick.
            for (int pass=0;pass<4;++pass) {
                RECT hovered{};
                CHECK(ListView_GetItemRect(view,pass%2,&hovered,LVIR_BOUNDS));
                CHECK(!GetUpdateRect(view,nullptr,FALSE));
                SendMessageW(view,WM_MOUSEMOVE,0,MAKELPARAM(hovered.left+8,hovered.top+8));
                // Check before UpdateWindow can hide a transient hover redraw.
                CHECK(!GetUpdateRect(view,nullptr,FALSE));
                UpdateWindow(view);
                CHECK(!GetUpdateRect(view,nullptr,FALSE));
                SendMessageW(view,WM_TIMER,Backdrop::timer,0);
                CHECK(!GetUpdateRect(view,nullptr,FALSE));
            }
            for (DWORD stage : {CDDS_PREPAINT,CDDS_ITEMPREPAINT,CDDS_POSTPAINT}) {
                event.nmcd.dwDrawStage=stage;
                CHECK(list.handleNotify(&event.nmcd.hdr,reply));
                CHECK(GetPixel(mem,x,y)==marker);
            }
            if (mode==ViewMode::Details) {
                // Draw the same row with different inherited fonts. Every
                // pixel in the name column must stay put across both paths.
                RECT first{};
                CHECK(ListView_GetItemRect(view,0,&first,LVIR_BOUNDS));
                auto sampleName = [&](int stockFont) {
                    int savedDC=SaveDC(mem);
                    SelectObject(mem,GetStockObject(stockFont));
                    event.nmcd.dwDrawStage=CDDS_ITEMPREPAINT;
                    CHECK(list.handleNotify(&event.nmcd.hdr,reply));
                    std::vector<COLORREF> pixels;
                    for(int py=first.top;py<first.bottom;++py)
                        for(int px=first.left+40;px<first.left+200;++px)
                            pixels.push_back(GetPixel(mem,px,py));
                    RestoreDC(mem,savedDC);
                    return pixels;
                };
                ListView_SetItemState(view,-1,0,LVIS_SELECTED | LVIS_FOCUSED);
                UpdateWindow(view);
                const auto normal=sampleName(DEFAULT_GUI_FONT);
                CHECK(normal==sampleName(SYSTEM_FIXED_FONT));
                for (int dx : {48, 86, 140, 230}) {
                    SendMessageW(view,WM_MOUSEMOVE,0,MAKELPARAM(first.left+dx,first.top+8));
                    CHECK(normal==sampleName(DEFAULT_GUI_FONT));
                }
                SendMessageW(view,WM_MOUSELEAVE,0,0);
                CHECK(normal==sampleName(DEFAULT_GUI_FONT));
            }
        }
        SelectObject(mem,previous);
        DeleteObject(image);
        DeleteDC(mem);
        list.setPerformance({});
        list.setViewMode(ViewMode::Details);
    }
    list.setListing(rows);
    list.restoreView(0, item.name);
    int commits = 0, creations = 0;
    list.onRename = [&](const Path& path, const std::wstring& name) {
        CHECK(path == item.path && name == L"Example.txt");
        ++commits;
    };
    list.onCreate = [&](const Path& path, const std::wstring& name, bool directory) {
        CHECK(path == rows.folder && name == L"new.txt" && !directory);
        ++creations;
    };
    host.onCommand = [&](int id) {
        if (id == kCommandRename) CHECK(list.beginRename());
        if (id == kCommandNewFolder) CHECK(list.beginCreate(rows.folder, L"New folder", true));
    };
    ACCEL f2{FVIRTKEY, VK_F2, kCommandRename};
    const auto keys = CreateAcceleratorTableW(&f2, 1);
    MSG msg{};
    msg.hwnd = view;
    msg.message = WM_KEYDOWN;
    msg.wParam = VK_F2;
    CHECK(keys && TranslateAcceleratorW(window, keys, &msg));
    DestroyAcceleratorTable(keys);
    const HWND edit = GetFocus();
    CHECK(list.isRenaming() && GetParent(edit) == view);
    CHECK(HIWORD(SendMessageW(edit, EM_GETSEL, 0, 0)) == 7);
    SetWindowTextW(edit, L"Example.txt");
    list.setListing(rows);
    CHECK(GetFocus() == edit && list.isRenaming());
    SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
    CHECK(!list.isRenaming() && commits == 1 && GetFocus() == view);

    list.restoreView(0, item.name);
    RECT row{};
    CHECK(ListView_GetItemRect(view, 0, &row, LVIR_BOUNDS));
    const LPARAM pos = MAKELPARAM(row.left + MulDiv(46, GetDpiForWindow(view), 96),
                                    (row.top + row.bottom) / 2);
    // Supply mouse-up through the queue for the list view's native tracking loop.
    PostMessageW(view, WM_LBUTTONUP, 0, pos);
    SendMessageW(view, WM_LBUTTONDOWN, MK_LBUTTON, pos);
    const auto deadline = GetTickCount64() + GetDoubleClickTime() + 1500;
    while (!list.isRenaming() && GetTickCount64() < deadline) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
    CHECK(list.isRenaming());
    SetWindowTextW(GetFocus(), L"Example.txt");
    SetFocus(view);
    CHECK(commits == 2 && !list.isRenaming());

    SendMessageW(window, WM_COMMAND, kCommandNewFolder, 0);
    CHECK(list.isRenaming());
    SendMessageW(GetFocus(), WM_KEYDOWN, VK_ESCAPE, 0);
    CHECK(!list.isRenaming() && creations == 0);
    CHECK(list.beginCreate(rows.folder, L"new.txt", false));
    SetFocus(view);
    CHECK(!list.isRenaming() && creations == 0);
    CHECK(list.beginCreate(rows.folder, L"new.txt", false));
    SendMessageW(GetFocus(), WM_KEYDOWN, VK_RETURN, 0);
    CHECK(creations == 1);
    host.notify(L"Closing");
    const HWND last = FindWindowExW(window, nullptr, L"Static", L"Closing");
    CHECK(last);
    SendMessageW(window, WM_CLOSE, 0, 0);
    CHECK(!IsWindow(window) && !IsWindow(last));
}
} // namespace

int main()
{
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES};
    CHECK(InitCommonControlsEx(&controls));
    CHECK(SUCCEEDED(OleInitialize(nullptr)));
    exercise();
    OleUninitialize();
}
