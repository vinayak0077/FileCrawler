#include "ui/main_window.hpp"
#include <algorithm>

namespace fc::ui {
namespace {
constexpr const wchar_t* scenes[]={L"The Guardian",L"The Hanging Spider",L"The Crawler",L"Solar System"};
constexpr const wchar_t* rateNames[]={L"Save power (15 fps)",L"Balanced (24 fps)",L"Smooth (30 fps)",L"Extra smooth (60 fps)"};
constexpr int rates[]={15,24,30,60};
void rounded(HDC dc,RECT r,int radius,COLORREF color) {
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,color);
    RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,radius,radius);
}
}
void MainWindow::setPerformance(Performance p) {
    const bool restyle=(performance_.pro && performance_.glass)!=(p.pro && p.glass);
    performance_=p;
    fileList_.setPerformance(p);
    if (restyle) applyWindowChrome(theme_);
    SendMessageW(perf_[Opacity],TBM_SETPOS,TRUE,p.opacity);
    SendMessageW(perf_[Speed],TBM_SETPOS,TRUE,p.speed);
    SendMessageW(perf_[Size],TBM_SETPOS,TRUE,p.size);
    refreshPerformance();
    if (fileList_.handle()) updateLayout();
}
void MainWindow::refreshPerformance() {
    const bool page=settingsVisible_ && performancePage_;
    ShowWindow(toolButton_,settingsVisible_ && !page ? SW_SHOW : SW_HIDE);
    const auto& p=performance_;
    SetWindowTextW(perf_[PerformanceLink],page ? L"\u2039   Settings" : L"Performance     \u203a");
    SetWindowTextW(perf_[Background],scenes[int(p.scene)]);
    for(int i=0;i<4;++i) if(rates[i]==p.fps) SetWindowTextW(perf_[Fps],rateNames[i]);
    for(int i=0;i<ControlCount;++i) {
        bool visible=page && (i==Pro || (p.pro && (i<=Animate || p.enabled)));
        if(i==PerformanceLink) visible=settingsVisible_ && !crawlerPage_;
        ShowWindow(perf_[i],visible ? SW_SHOW : SW_HIDE);
        if(visible) InvalidateRect(perf_[i],nullptr,TRUE);
    }
}
void MainWindow::changePerformance(int control) {
    if(control==PerformanceLink) {
        if(performancePage_) { showCrawlerPage(false); return; }
        performancePage_=true;
        ShowWindow(firstOption_,SW_HIDE);
        ShowWindow(secondOption_,SW_HIDE);
        refreshPerformance();
        updateLayout();
        return;
    }
    if(!performancePage_) return;
    auto p=performance_;
    switch(control) {
    case Pro: p.pro=!p.pro; break;
    case Split: p.split=!p.split; break;
    case Glass: p.glass=!p.glass; break;
    case Fluid: p.fluid=!p.fluid; break;
    case Depth: p.depth=!p.depth; break;
    case Animate: p.enabled=!p.enabled; break;
    case Pause: p.pause=!p.pause; break;
    case Background: case Fps: {
        HMENU menu=CreatePopupMenu();
        if(!menu) return;
        for(int i=0;i<4;++i) {
            const bool chosen=control==Background ? int(p.scene)==i : p.fps==rates[i];
            AppendMenuW(menu,MF_STRING|(chosen?MF_CHECKED:0),i+1,control==Background?scenes[i]:rateNames[i]);
        }
        RECT r{};
        GetWindowRect(perf_[control],&r);
        const int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,hwnd_,nullptr);
        DestroyMenu(menu);
        if(choice<1 || choice>4) return;
        if(control==Background) p.scene=Scene(choice-1);
        else p.fps=rates[choice-1];
        break;
    }
    default: return;
    }
    setPerformance(p);
    if(onPerformanceChanged) onPerformanceChanged(p);
}
void MainWindow::layoutPerformance(int dpi,LONG left,LONG right,LONG top,LONG bottom) {
    if(!settingsVisible_ || crawlerPage_) return;
    auto px=[dpi](int n){return MulDiv(n,dpi,96);};
    if(!performancePage_) {
        MoveWindow(perf_[PerformanceLink],left,top+px(148),px(280),px(44),TRUE);
        return;
    }
    const int width=std::min(px(760),std::max(1,int(right-left)));
    const int gap=px(10),half=(width-gap)/2;
    int y=top+px(48);
    const int step=std::clamp((int(bottom)-y)/9,px(22),px(56));
    auto place=[&](int id,int x,int w) {
        MoveWindow(perf_[id],left+x,y,std::max(w,1),step-px(4),TRUE);
    };
    auto pair=[&](int a,int b){place(a,0,half);place(b,half+gap,half);y+=step;};
    pair(PerformanceLink,Pro);
    pair(Split,Glass);
    pair(Fluid,Depth);
    pair(Animate,Pause);
    pair(Background,Fps);
    for(int i=Opacity;i<=Size;++i) {
        place(i,px(146),width-px(146));
        y+=step;
    }
}
void MainWindow::drawPerformance(const DRAWITEMSTRUCT& item) const {
    const int id=int(item.CtlID)-perfId;
    const auto& p=performance_;
    const bool selected[]={false,p.pro,p.split,p.glass,p.fluid,p.depth,p.enabled,false,false,p.pause};
    const wchar_t* hints[]={L"",L"Enable optional features",L"Browse two folders side by side",
        L"Give the window a soft glass tint",L"Ease background motion on navigation",
        L"Move active art with your pointer",L"Show ASCII art behind files",
        L"Background design",L"Animation smoothness",L"Save power while minimised"};
    const bool toggle=id!=PerformanceLink && id!=Background && id!=Fps;
    HDC dc=item.hDC;
    const int saved=SaveDC(dc);
    RECT r=item.rcItem;
    auto px=[&](int n){return MulDiv(n,GetDpiForWindow(hwnd_),96);};
    SetDCBrushColor(dc,theme_.bg);
    FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    const bool on=selected[id];
    rounded(dc,r,px(14),item.itemState&ODS_FOCUS?theme_.accent:theme_.border);
    InflateRect(&r,-1,-1);
    rounded(dc,r,px(13),item.itemState&ODS_SELECTED?theme_.hover:on?blend(theme_.surface,theme_.accent,6):theme_.surface);
    if(font_) SelectObject(dc,font_);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,theme_.text);
    wchar_t label[96]{};
    GetWindowTextW(item.hwndItem,label,96);
    InflateRect(&r,-px(11),0);
    const int mid=(r.top+r.bottom)/2;
    if(toggle) {
        int h=std::min(px(18),int(r.bottom-r.top)-2);
        RECT track{r.right-h*2,mid-h/2,r.right,mid-h/2+h};
        rounded(dc,track,h,on?theme_.accent:blend(theme_.surface,theme_.textMuted,48));
        int x=on?track.right-h:track.left;
        rounded(dc,{x+2,track.top+2,x+h-2,track.bottom-2},h,on?theme_.bg:theme_.text);
        r.right=track.left-px(7);
    } else if(id!=PerformanceLink) {
        DrawTextW(dc,L"\u2304",-1,&r,DT_SINGLELINE|DT_RIGHT|DT_VCENTER);
        r.right-=px(22);
    }
    const UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX;
    const bool hint=id!=PerformanceLink && r.bottom-r.top>=px(38);
    RECT title=r;
    if(hint) title.bottom=mid+px(2);
    DrawTextW(dc,label,-1,&title,flags);
    if(hint) {
        r.top=mid-px(2);
        SetTextColor(dc,theme_.textMuted);
        DrawTextW(dc,hints[id],-1,&r,flags);
    }
    RestoreDC(dc,saved);
}
LRESULT MainWindow::drawSlider(const NMCUSTOMDRAW& draw) const {
    if(draw.dwDrawStage==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if(draw.dwDrawStage!=CDDS_ITEMPREPAINT) return CDRF_DODEFAULT;
    HWND slider=draw.hdr.hwndFrom;
    HDC dc=draw.hdc;
    const int saved=SaveDC(dc);
    RECT thumb{};
    SendMessageW(slider,TBM_GETTHUMBRECT,0,reinterpret_cast<LPARAM>(&thumb));
    const int x=(thumb.left+thumb.right)/2,y=(thumb.top+thumb.bottom)/2;
    const int d=MulDiv(2,GetDpiForWindow(slider),96);
    if(draw.dwItemSpec==TBCD_CHANNEL) {
        rounded(dc,{draw.rc.left,y-d,draw.rc.right,y+d},2*d,theme_.border);
        rounded(dc,{draw.rc.left,y-d,x,y+d},2*d,theme_.accent);
    } else if(draw.dwItemSpec==TBCD_THUMB) {
        const int radius=std::max(3,int(thumb.right-thumb.left)/2);
        rounded(dc,{x-radius,y-radius,x+radius,y+radius},2*radius,theme_.accent);
        if(GetFocus()==slider) rounded(dc,{x-d,y-d,x+d,y+d},2*d,theme_.bg);
    }
    RestoreDC(dc,saved);
    return CDRF_SKIPDEFAULT;
}
}
