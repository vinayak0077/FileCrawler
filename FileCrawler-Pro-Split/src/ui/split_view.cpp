#include "ui/main_window.hpp"
#include "platform/clipboard_files.hpp"
#include "platform/directory_reader.hpp"
#include <shellapi.h>
#include <filesystem>
#include <chrono>

namespace fc::ui {
void MainWindow::stylePane() {
    if(!paneCreated_) return;
    rightAddress_.setTheme(theme_);
    rightList_.setTheme(theme_);
    paneUp_.setTheme(theme_);
    paneRefresh_.setTheme(theme_);
    SendMessageW(rightAddress_.handle(),WM_SETFONT,reinterpret_cast<WPARAM>(font_),TRUE);
}
void MainWindow::paneOptions(bool hidden,bool extensions) {
    paneHidden_=hidden;
    paneExtensions_=extensions;
    rightList_.setShowHidden(hidden);
    rightList_.setShowExtensions(extensions);
    refreshPane();
}
void MainWindow::layoutPane(RECT& list,int dpi) {
    const int unit=MulDiv(32,dpi,96);
    const bool show=performance_.pro && performance_.split && !settingsVisible_ &&
        list.right-list.left>=unit*12 && list.bottom-list.top>=unit*3;
    if(show && !paneCreated_ && !paneFailed_) {
        HINSTANCE module=GetModuleHandleW(nullptr);
        if(!rightAddress_.create(hwnd_,module).ok() ||
           !paneUp_.create(hwnd_,module,paneUpId,L'\xE74A',L"Up one folder").ok() ||
           !paneRefresh_.create(hwnd_,module,paneRefreshId,L'\xE72C',L"Refresh right folder").ok() ||
           !rightList_.create(hwnd_,module).ok()) {
            paneFailed_=true;
            notify(L"Could not open the second pane.");
            return;
        }
        paneCreated_=true;
        stylePane();
        rightList_.canEdit=[] { return false; };
        rightAddress_.onNavigate=[this](Path path) { openPaneFolder(std::move(path)); };
        rightAddress_.onError=[this](std::wstring message) { notify(message); };
        rightList_.onActivate=[this](const FileEntry& entry) {
            if(entry.isDirectory) openPaneFolder(entry.path);
            else if(reinterpret_cast<INT_PTR>(ShellExecuteW(hwnd_,L"open",entry.path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                notify(L"Could not open this file.");
        };
        rightList_.onUp=[this] {
            auto path=std::filesystem::path(rightList_.folder());
            if(!path.has_filename()) path=path.parent_path();
            if(path.has_parent_path()) openPaneFolder(path.parent_path().wstring());
        };
        rightList_.onDropFiles=[this](std::vector<Path> paths,DWORD effect,const Path& dest) {
            if(fileList_.onDropFiles) fileList_.onDropFiles(std::move(paths),effect,dest);
        };
        rightList_.onDragFinished=[this](DWORD effect) { if(effect) refreshPane(); };
        rightList_.onOpenInNewTab=[this](const FileEntry& e) {
            if(fileList_.onOpenInNewTab) fileList_.onOpenInNewTab(e);
        };
        rightList_.onContextMenu=[this](POINT at,const FileEntry* entry) {
            HMENU menu=CreatePopupMenu();
            if(!menu) return;
            if(entry) {
                AppendMenuW(menu,MF_STRING,1,L"Open");
                AppendMenuW(menu,MF_STRING,2,L"Copy\tCtrl+C");
                AppendMenuW(menu,MF_STRING,3,L"Cut\tCtrl+X");
            }
            AppendMenuW(menu,MF_STRING,4,L"Paste here\tCtrl+V");
            AppendMenuW(menu,MF_STRING,5,L"Refresh\tF5");
            const int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,at.x,at.y,0,hwnd_,nullptr);
            DestroyMenu(menu);
            if(cmd) paneCommand(cmd);
        };
    }
    if(!paneCreated_) return;
    bool changed=paneVisible_!=show;
    paneVisible_=show;
    if(changed) {
        for(HWND h:{rightAddress_.handle(),rightList_.handle(),paneUp_.handle(),paneRefresh_.handle()})
            ShowWindow(h,show?SW_SHOWNOACTIVATE:SW_HIDE);
    }
    if(!show) {
        if(changed && (!performance_.pro || !performance_.split))
            rightList_.setPerformance({});
        return;
    }
    const int gap=MulDiv(2,dpi,96);
    paneRect_=list;
    list.right=(list.left+list.right-gap)/2;
    paneRect_.left=list.right+gap;
    const auto& r=paneRect_;
    // On wide windows align both lists and put both paths in the navigation row.
    RECT nav=layout_.addressBarRect;
    bool wide=nav.right-nav.left>=unit*13;
    if(wide) {
        nav.left=(nav.left+nav.right)/2;
        layout_.addressBarRect.right=nav.left-gap*3;
    } else nav=r;
    paneUp_.setBounds(nav.left,nav.top,unit);
    paneRefresh_.setBounds(nav.right-unit,nav.top,unit);
    rightAddress_.setBounds({nav.left+unit,nav.top,nav.right-unit,nav.top+unit});
    rightList_.setBounds({r.left,wide?r.top:r.top+unit+gap,r.right,r.bottom});
    if(changed) {
        auto p=performance_;
        p.enabled=false; // keep the artwork in the primary pane
        rightList_.setPerformance(p);
        if(rightList_.folder().empty()) {
            Path path=fileList_.folder();
            if(path.empty() || isThisPc(path) || isRecycleBin(path)) {
                wchar_t home[32768]{};
                DWORD n=GetEnvironmentVariableW(L"USERPROFILE",home,32768);
                if(n && n<32768) path=home;
            }
            openPaneFolder(path);
        } else refreshPane();
    }
}
void MainWindow::openPaneFolder(Path path) {
    if(path.empty() || isThisPc(path) || isRecycleBin(path)) {
        notify(L"Choose a drive or folder in the right pane.");
        return;
    }
    if(paneRead_.valid()) { notify(L"Wait for the right folder to finish loading."); return; }
    if(!SetTimer(hwnd_,paneTimer,35,nullptr)) return;
    try {
        paneRead_=std::async(std::launch::async,[path] { return platform::DirectoryReader::read(path); });
    } catch(...) {
        KillTimer(hwnd_,paneTimer);
        notify(L"Could not start the folder reader.");
        return;
    }
    if(path!=rightList_.folder()) {
        rightList_.setLoadState(LoadState::Loading);
        if(paneVisible_ && IsWindowVisible(hwnd_)) SetFocus(rightList_.handle());
    }
}
void MainWindow::refreshPane() {
    if(!paneVisible_) return;
    if(paneRead_.valid()) { reloadPane_=true; return; }
    if(!rightList_.folder().empty()) openPaneFolder(rightList_.folder());
}
void MainWindow::finishPaneRead() {
    if(!paneRead_.valid() || paneRead_.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
    KillTimer(hwnd_,paneTimer);
    rightList_.setLoadState(LoadState::Idle);
    try {
        auto result=paneRead_.get();
        if(result.ok()) {
            const auto& listing=result.value();
            const bool same=listing.folder==rightList_.folder();
            int top=same?rightList_.topIndex():0;
            auto selected=same?rightList_.selectedName():L"";
            rightAddress_.setPath(listing.folder);
            rightList_.setListing(listing);
            if(same) rightList_.restoreView(top,selected);
            if(!paneVisible_) ShowWindow(rightList_.handle(),SW_HIDE);
        } else notify(result.error().message);
    } catch(...) { notify(L"Could not read the right folder."); }
    if(reloadPane_) { reloadPane_=false; refreshPane(); }
}
void MainWindow::paneCommand(int id) {
    if(!paneVisible_ || rightList_.loadState()!=LoadState::Idle) return;
    if(id==5) { refreshPane(); return; }
    if(id==4) {
        if(onPanePaste && !rightList_.folder().empty()) onPanePaste(rightList_.folder());
        return;
    }
    if(id==1) {
        auto entries=rightList_.selectedEntries();
        if(entries.size()==1) rightList_.onActivate(entries.front());
        return;
    }
    const auto paths=rightList_.selectedPaths();
    if(!paths.empty() && !platform::setClipboardFiles(hwnd_,paths,id==3)) notify(L"Clipboard unavailable.");
}
bool MainWindow::paneKey(MSG& msg) {
    if(!paneVisible_ || (msg.message!=WM_KEYDOWN && msg.message!=WM_SYSKEYDOWN)) return false;
    HWND focus=GetFocus();
    if(focus!=rightList_.handle() && focus!=rightAddress_.handle() && !IsChild(rightAddress_.handle(),focus)) return false;
    bool ctrl=GetKeyState(VK_CONTROL)<0;
    if(ctrl && msg.wParam=='L') { rightAddress_.beginEdit(); return true; }
    if(focus==rightList_.handle()) {
        if(msg.wParam==VK_F5) { refreshPane(); return true; }
        if(msg.message==WM_SYSKEYDOWN && msg.wParam==VK_UP) { rightList_.onUp(); return true; }
        if(ctrl && (msg.wParam=='C'||msg.wParam=='X'||msg.wParam=='V')) {
            if(!(msg.lParam&(1<<30))) paneCommand(msg.wParam=='C'?2:msg.wParam=='X'?3:4);
            return true;
        }
    }
    // The main window's accelerators act on the left folder only.
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
    return true;
}
}
