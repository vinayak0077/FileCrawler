#include "ui/backdrop.hpp"
#include <algorithm>
#include <cmath>

namespace fc::ui {
void Backdrop::release() {
    if(frame_) DeleteDC(frame_);
    if(framePixels_) DeleteObject(framePixels_);
    frame_=nullptr;
    framePixels_=nullptr;
    if(buffer_) DeleteDC(buffer_);
    if(bitmap_) DeleteObject(bitmap_);
    if(font_) DeleteObject(font_);
    bitmap_=nullptr;
    font_=nullptr;
    buffer_=nullptr;
    dirty_=true;
}
void Backdrop::configure(HWND list, Performance value) {
    if(options_==value) return;
    if(options_.scene!=value.scene) time_=0;
    options_=value;
    BOOL animate=TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
    motion_=animate!=FALSE;
    if(!value.depth || !motion_ || !active()) dx_=dy_=0;
    easeMs_=0;
    dirty_=true;
    if(!active()) {
        release();
        std::vector<Glyph>().swap(glyphs_);
    }
    if(list) {
        sync(list);
        InvalidateRect(list,nullptr,FALSE);
    }
}
void Backdrop::sync(HWND list) {
    if(!list) return;
    if(last_) KillTimer(list,timer);
    last_=0;
    if(active() && (GetWindowLongPtrW(list,GWL_STYLE)&WS_VISIBLE)
        && (!options_.pause || !IsIconic(GetAncestor(list,GA_ROOT)))) {
        if(SetTimer(list,timer,(1000+options_.fps-1)/options_.fps,nullptr))
            last_=GetTickCount64();
    }
}
bool Backdrop::tick(HWND list) {
    if(!last_ || !active()) return false;
    const auto now=GetTickCount64();
    const double elapsed=double(std::min<ULONGLONG>(now-last_,150));
    // Ease only scene motion on navigation. Never blend over the finished
    // list: a direct hover redraw and a timer frame must have identical text.
    easeMs_=std::max(0.,easeMs_-elapsed);
    const double remaining=easeMs_/220.;
    time_+=elapsed*(1.-.75*remaining*remaining)*options_.speed/100000.;
    if(options_.depth && motion_) {
        POINT pt{};
        RECT r{};
        GetClientRect(list,&r);
        GetCursorPos(&pt);
        ScreenToClient(list,&pt);
        const bool inside=PtInRect(&r,pt)!=FALSE;
        const double range=std::min(r.right,r.bottom)*.029;
        const double ease=1-std::exp(-elapsed/145.);
        dx_+=((inside ? (1.-2.*pt.x/r.right)*range : 0.)-dx_)*ease;
        dy_+=((inside ? (1.-2.*pt.y/r.bottom)*range : 0.)-dy_)*ease;
    }
    last_=now;
    if(IsWindowVisible(list) && !IsIconic(GetAncestor(list,GA_ROOT))) {
        dirty_=true;
        return true;
    }
    return false;
}
// Animation owns a complete frame. A timer never invalidates the native list.
// Keep the clean artwork separately for ordinary partial row repaints.
HDC Backdrop::startFrame(HWND list,HDC target,int dpi,const Theme& theme,int top) {
    prepare(list,target,dpi,theme,top);
    if(!buffer_) return nullptr;
    if(!frame_) {
        frame_=CreateCompatibleDC(target);
        framePixels_=CreateCompatibleBitmap(target,width_,height_);
        if(!frame_ || !framePixels_ || !SelectObject(frame_,framePixels_)) {
            release();
            return nullptr;
        }
    }
    if(!BitBlt(frame_,0,top_,width_,height_-top_,buffer_,0,top_,SRCCOPY)) return nullptr;
    return frame_;
}
void Backdrop::present(HDC target) const {
    if(frame_) BitBlt(target,0,top_,width_,height_-top_,frame_,0,top_,SRCCOPY);
}
void Backdrop::prepare(HWND list,HDC dc,int dpi,const Theme& theme,int top) {
    if(!active()) return;
    RECT r{};
    GetClientRect(list,&r);
    const int cell=std::max(3,MulDiv(4,dpi,96));
    if(r.right<=0 || r.bottom<=top) { release(); return; }
    if(!buffer_ || width_!=r.right || height_!=r.bottom || cell_!=cell) {
        release();
        width_=r.right;
        height_=r.bottom;
        cell_=cell;
        buffer_=CreateCompatibleDC(dc);
        bitmap_=CreateCompatibleBitmap(dc,width_,height_);
        font_=CreateFontW(-2*cell,cell,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
                          FIXED_PITCH|FF_MODERN,L"Consolas");
        if(!buffer_ || !bitmap_ || !font_ || !SelectObject(buffer_,bitmap_) ||
           !SelectObject(buffer_,font_)) { release(); return; }
        SetBkMode(buffer_,TRANSPARENT);
        SetTextAlign(buffer_,TA_CENTER|TA_TOP);
    }
    if(!dirty_ && bg_==theme.bg && top_==top) return;
    dirty_=false;
    top_=top;
    bg_=theme.bg;
    SetDCBrushColor(buffer_,bg_);
    FillRect(buffer_,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    composeScene(glyphs_,options_,time_,width_,height_-top,cell);
    const int gray=(GetRValue(theme.text)+GetGValue(theme.text)+GetBValue(theme.text))/3;
    COLORREF shades[41]{};
    for (int i=0;i<=40;++i) shades[i]=blend(bg_,RGB(gray,gray,gray),i);
    int previous=-1;
    for(auto g:glyphs_) {
        // Keep the background stars farther away than the foreground glyphs.
        const double layer=options_.scene==Scene::Solar && !g.clearRadius && g.intensity<74
            ? (g.character==L'.' ? .34 : (g.character==L':' ? .62 : 1.)) : 1.;
        g.x+=dx_*layer;
        g.y+=dy_*layer;
        if(g.clearRadius>0) {
            SelectObject(buffer_,GetStockObject(NULL_PEN));
            SelectObject(buffer_,GetStockObject(DC_BRUSH));
            Ellipse(buffer_,int(g.x-g.clearRadius),int(g.y-g.clearRadius),
                    int(g.x+g.clearRadius+1),int(g.y+g.clearRadius+1));
            continue;
        }
        const int alpha=std::clamp((g.intensity*options_.opacity+50)/100,0,40);
        if(!alpha) continue;
        if(previous!=alpha) {
            SetTextColor(buffer_,shades[alpha]);
            previous=alpha;
        }
        TextOutW(buffer_,int(std::lround(g.x)),top+int(std::lround(g.y))-cell,&g.character,1);
    }
}
bool Backdrop::paint(HDC dc,RECT area) const {
    if(!buffer_) return false;
    if(dc==frame_) return true; // startFrame already copied the complete artwork
    RECT bounds{0,0,width_,height_}, clip{};
    if(!IntersectRect(&clip,&area,&bounds)) return true;
    return BitBlt(dc,clip.left,clip.top,clip.right-clip.left,clip.bottom-clip.top,
                  buffer_,clip.left,clip.top,SRCCOPY)!=FALSE;
}
}
