#include "ui/ascii_scene.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <locale>

namespace fc::ui {
std::wstring Performance::encode() const {
    std::wostringstream stream;
    stream.imbue(std::locale::classic());
    stream << pro << ' ' << enabled << ' ' << pause << ' ' << int(scene) << ' '
           << opacity << ' ' << speed << ' ' << size << ' ' << fps << ' ' << split << ' ' << glass << ' ' << fluid << ' ' << depth;
    return stream.str();
}
Performance Performance::decode(const std::wstring& text) {
    std::wistringstream stream(text);
    stream.imbue(std::locale::classic());
    Performance p;
    int index;
    if (!(stream >> p.pro >> p.enabled >> p.pause >> index >> p.opacity >> p.speed >> p.size >> p.fps)
        || index < 0 || index > 3 || p.opacity < 1 || p.opacity > 40
        || p.speed < 25 || p.speed > 200 || p.size < 40 || p.size > 110
        || (p.fps != 15 && p.fps != 24 && p.fps != 30 && p.fps != 60)) return {};
    // The first Pro release stored only the eight fields above.
    if (!(stream >> std::ws).eof() &&
        (!(stream >> p.split >> p.glass >> p.fluid >> p.depth) || !(stream >> std::ws).eof())) return {};
    p.scene = Scene(index);
    return p;
}

namespace {
constexpr double tau = 6.283185307179586;
struct Point {
    double x,y;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(double f) const { return {x*f,y*f}; }
    Point rotate(double a) const {
        return {x*std::cos(a)-y*std::sin(a),x*std::sin(a)+y*std::cos(a)};
    }
};
double noise(unsigned n) {
    n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
    return (n & 65535)/65535.;
}
struct Artist {
    std::vector<Glyph>& out;
    double w,h,cell,t;
    Point center;
    double scale,angle=0;
    void pixel(Point q,wchar_t c,double tone,double clear=0) {
        if(q.x < -cell-clear || q.y < -cell-clear || q.x>w+cell+clear || q.y>h+cell+clear) return;
        out.push_back({q.x,q.y,c,std::clamp(int(tone+.5),0,100),clear});
    }
    void mark(Point a,wchar_t c,double tone=100) {
        pixel(center+a.rotate(angle)*scale,c,tone);
    }
    static wchar_t ink(double v) {
        return L".:;-=+xX%#@"[std::clamp(int(11*v),0,10)];
    }
    // Screen-aligned glyphs on the visible hemisphere. Spin the texture, keeping
    // the light source fixed on the sun-facing side of each planet.
    void sphere(Point pos,double r,int id) {
        pixel(pos,L' ',0,r);
        const double light=pos.x<center.x ? 1. : -1.;
        const double step=std::min(cell,r*.82);
        const int nx=int(r/step), ny=int(r/(step*1.72));
        for(int j=-ny;j<=ny;++j) for(int i=-nx;i<=nx;++i) {
            const double x=i*step/r,y=j*step*1.72/r,d=x*x+y*y;
            if(d>1) continue;
            const double z=std::sqrt(1-d);
            const double u=std::atan2(x,z)+t*(.09+.014*id);
            const double v=y+x*.13;
            double texture=std::sin(20*v+2*std::sin(4*u))+std::cos(11*u+12*y);
            if(id==4 || id==5) texture=1.5*std::sin(24*v+.48*std::sin(5*u))+std::cos(44*v);
            const double value=id<0 ? .69+.09*texture+.12*z :
                .14+.77*std::max(0.,.84*x*light+.53*z-.16*y)+.09*texture;
            pixel(pos+Point{x*r,y*r},ink(value),id<0 ? 77+19*z : 42+58*value);
        }
        if(nx<=1) pixel(pos,L'@',97);
    }
    void rings(Point pos,double r,bool front) {
        for(double k:{1.29,1.46,1.72,1.84}) {
            const int count=std::max(24,int(9*r*k/cell));
            for(int j=0;j<=count;++j) {
                const double a=(j/double(count)+(front?0:1))*tau*.5;
                Point q=Point{std::cos(a),.208*std::sin(a)}.rotate(-.39)*(k*r);
                pixel(pos+q,L'-',front?100:86);
            }
        }
    }
    void solar() {
        const int stars=std::min(460,int(w*h/(cell*cell*245)));
        for(int j=0;j<stars;++j)
            pixel({w*noise(j*3+11),h*noise(j*3+12)},j%7 ? L'.' : L'+',
                  54+26*noise(j*3+13)+12*std::sin(.55*t+j));
        auto orbit=[](double a,double r) {
            return Point{r*std::cos(a),r*.328*std::sin(a)}.rotate(-.195);
        };
        constexpr double radii[]={.135,.20,.268,.34,.468,.653,.813,1.015};
        constexpr double sizes[]={.010,.016,.021,.014,.050,.039,.023,.022};
        constexpr double start[]={3.05,-.64,1.18,3.92,.54,2.91,5.43,3.98};
        Point planets[8]{};
        for(int i=0;i<8;++i) {
            const double radius=radii[i]*scale;
            const int n=std::max(50,int(tau*radius/(cell*1.68)));
            for(int j=0;j<n;++j) {
                const double a=tau*j/n;
                const double spacing=std::hypot(std::sin(a),.328*std::cos(a));
                pixel(center+orbit(a,radius),j%13 ? L':' : L'+',
                      (68+20*std::sin(a)+14*noise(j+77*i))*(.56+.44*spacing));
            }
            planets[i]=center+orbit(start[i]+t*.42*std::pow(.135/radii[i],1.18),radius);
        }
        // Stable particles across a narrow belt between Mars and Jupiter.
        for(int j=0;j<550;++j) {
            const double r=.367+.035*(noise(j*3)+noise(j*3+1));
            pixel(center+orbit(noise(j*3+2)*tau+.038*t/r,r*scale),j%3?L'.':L':',42+46*noise(j+810));
        }
        for(int pass=0;pass<2;++pass) {
            if(pass==1) sphere(center,scale*.075,-1);
            for(int i=7;i>=0;--i) {
                if(((planets[i]-center).rotate(.195).y>=0)!=(pass==1)) continue;
                const double r=scale*sizes[i];
                if(i==5) rings(planets[i],r,false);
                sphere(planets[i],r,i);
                if(i==5) rings(planets[i],r,true);
            }
        }
    }
    // Tapered, bowed limb sections with a pale ridge and darker joint bands.
    void limb(Point a,Point b,double radius,double end,double bow) {
        Point delta=b-a;
        const double len=std::hypot(delta.x,delta.y);
        if(len<.01) return;
        Point normal{-delta.y/len,delta.x/len};
        const double step=cell/scale;
        const int n=std::max(2,int(len/(step*1.18)));
        for(int j=0;j<n;++j) {
            const double f=j/double(n);
            Point p=a+delta*f+normal*(4*f*(1-f)*bow);
            const double r=radius+(end-radius)*f;
            const double band=(f<.13 || (f>.26 && f<.33)) ? .32 : 0;
            const int count=int(r/step);
            for(int k=-count;k<=count;++k) {
                const double edge=k*step/r;
                const double shade=.78-.42*std::abs(edge)+.14*edge-band+.09*std::sin(31*f);
                mark(p+normal*(k*step),ink(shade),std::min(1.,.36+r)*98);
            }
            if(r>1.6 && j%3==1) mark(p+normal*(r+step*.55),L'.',56);
        }
    }
    void shell(Point pos,double rx,double ry,int part,Scene kind) {
        const double step=cell/scale;
        const int nx=int(rx/step),ny=int(ry/(step*1.75));
        for(int j=-ny;j<=ny;++j) for(int i=-nx;i<=nx;++i) {
            const double y=j*step*1.75/ry;
            const double x=i*step/rx/(1-(part==0?.14:.05)*y);
            const double d=x*x+y*y;
            if(d>1) continue;
            const double u=std::abs(x),z=std::sqrt(1-d);
            double value=.26+.46*z+.11*std::cos(19*u+8*y);
            if(part==0) {
                const double chevron=y+.57*u;
                if(kind==Scene::Guardian) {
                    if(std::cos(15*chevron)>.32 && u<.78) value=.94;
                    if(std::cos(15*chevron)<-.43 && u<.78) value=.15;
                } else if(kind==Scene::Hanging) {
                    value=u<.08+.42*std::abs(y) && std::abs(y)<.75 ? .96 : .26+.16*z;
                } else {
                    if(u<.18+.1*std::cos(y*9)) value=.92;
                    else if(u<.39) value=.21;
                    else value=.51+.32*std::sin(23*chevron);
                }
            } else if(part==1) {
                value=.5+.3*std::cos(14*u-5*y)+.11*z;
                if(u<.13) value=.96;
            }
            if(d>.82) value=.8;
            mark(pos+Point{i*step,j*step*1.75},ink(value),64+36*z);
        }
    }
    void spider(Scene kind) {
        const bool crawl=kind==Scene::Crawler, hanging=kind==Scene::Hanging;
        const double breath=std::sin(t*1.58);
        const double thick=hanging?.58:crawl?1.22:1.;
        // Front and rear pairs reach beyond the body. Intermediate pairs fan laterally.
        constexpr Point knees[]={{25,-33},{39,-17},{41,8},{29,28}};
        constexpr Point ankles[]={{45,-43},{57,-12},{59,24},{42,47}};
        constexpr Point tips[]={{56,-38},{69,2},{63,39},{39,56}};
        for(int side:{-1,1}) for(int i=0;i<4;++i) {
            const double phase=(crawl?3.4:1.15)*t+(i+(side>0))*tau*.5;
            const double stride=std::sin(phase)*(crawl?6.:hanging?2.7:1.5);
            const double lift=std::max(0.,std::cos(phase))*(crawl?4.4:1.1);
            auto joint=[&](Point pt,double weight) {
                if(hanging) {
                    pt.x*=1.-weight*(i==0?.47:i==3?.36:.16);
                    pt.y*=1.+weight*.25;
                }
                return Point{side*(pt.x-lift*weight),pt.y+stride*weight};
            };
            Point hip{side*7.,-2.+i*5},k=joint(knees[i],.4),a=joint(ankles[i],.82),b=joint(tips[i],1.);
            limb(hip,k,3.65*thick,2.48*thick,side*1.8);
            limb(k,a,2.78*thick,1.66*thick,-side*1.55);
            limb(a,b,1.71*thick,.14,side*.84);
            mark(k,L'@'); mark(a,L'x');
        }
        shell({0,-17},(hanging?18:crawl?14:16)+.4*breath,20+.57*breath,0,kind);
        shell({0,7},crawl?14:12,13,1,kind);
        shell({0,18},8,6,2,kind);
        for(int s:{-1,1}) {
            limb({8.*s,14},{12.*s,21+breath},1.9,1.2,-s*1.);
            limb({12.*s,21+breath},{8.*s,27},1.2,.32,s*.8);
            limb({4.*s,21},{2.*s,27},1.7,.2,-s*.8);
            mark({2.6*s,18},L'@'); mark({5.4*s,17},L'+');
        }
    }
};
}
void composeScene(std::vector<Glyph>& out,const Performance& p,double t,int width,int height,int cell) {
    out.clear();
    if(!p.active() || width<32 || height<32 || cell<1) return;
    const double w=width,h=height,zoom=p.size/90.;
    Artist a{out,w,h,double(cell),t,{w*.5,h*.47},std::min(w/163,h/126)*zoom};
    if(p.scene==Scene::Solar) {
        a.center={w*.475,h*.645};
        a.scale=std::min(w*.535,h*1.54)*zoom;
        a.solar();
        return;
    }
    if(p.scene==Scene::Hanging) {
        a.scale*=.55;
        a.center={w*.76+std::sin(t*.65)*w*.013,h*(.47+.21*std::sin(t*.32))};
        a.angle=.045*std::sin(t*.65);
        for(double y=-36*a.scale;y>-a.center.y-cell;y-=cell*1.7)
            a.mark({0,y/a.scale},L':',59);
    } else if(p.scene==Scene::Crawler) {
        const double phase=.145*t+.31;
        const double fade=.5+.5*std::cos(phase);
        const double extent=std::min(w,h)*.57;
        for(int i=0;i<10;++i) {
            auto spoke=[](double k){return Point{-std::cos(k*tau/36),-std::sin(k*tau/36)};};
            for(double r=0;r<extent;r+=cell*1.5)
                a.pixel(Point{w,h}+spoke(i)*r,L'.',65*fade*(1-r/extent));
            if(i) for(int j=2;j<10;++j) {
                const double radius=extent*j*.1;
                for(double f=0;f<1;f+=cell*7/radius)
                    a.pixel(Point{w,h}+spoke(i-f)*(radius*(1-.16*f*(1-f))),L'.',52*fade);
            }
        }
        a.scale*=.79;
        a.center={w*(.51+.182*std::cos(phase)),h*(.5-.111*std::sin(phase))};
        a.angle=std::atan2(1.65*std::sin(phase),-std::cos(phase));
    }
    a.spider(p.scene);
}
}
