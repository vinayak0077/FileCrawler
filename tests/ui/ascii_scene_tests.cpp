#include "ui/ascii_scene.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace fc::ui;
static void check(bool ok) {
    if (!ok) throw std::runtime_error("ASCII scene test failed");
}
int main() {
    Performance p;
    check(!p.active() && p.enabled && p.scene == Scene::Crawler);
    std::vector<Glyph> frame;
    composeScene(frame,p,0,1280,700,5);
    check(frame.empty());
    for (auto text : {L"",L"bad",L"1 1 1 4 16 100 90 30",L"1 1 1 2 16 100 90 0",
                      L"1 1 1 2 99 100 90 30",L"1 1 1 2 16 100 90 30 extra"})
        check(Performance::decode(text)==Performance{});
    auto legacy=Performance::decode(L"1 1 0 3 21 130 95 24");
    check(legacy.pro && legacy.scene==Scene::Solar && !legacy.pause && legacy.opacity==21);
    check(!legacy.split && !legacy.depth && !legacy.glass && !legacy.fluid);
    for(int mask=0;mask<16;++mask) {
        legacy.split=(mask&1)!=0;
        legacy.glass=(mask&2)!=0;
        legacy.fluid=(mask&4)!=0;
        legacy.depth=(mask&8)!=0;
        check(Performance::decode(legacy.encode())==legacy);
    }
    check(Performance::decode(L"1 1 1 3 22 100 90 30 1 1")==Performance{});
    p.pro=true;
    for(int i=0;i<4;++i) {
        p.scene=Scene(i);
        check(Performance::decode(p.encode())==p);
        composeScene(frame,p,0,1280,700,5);
        check(frame.size()>120);
        if (p.scene==Scene::Solar) {
            int discs=0;
            double largest=0;
            for (const auto& g:frame) if(g.clearRadius>0) {
                ++discs;
                if(g.clearRadius>largest) largest=g.clearRadius;
            }
            check(discs==9 && largest>45);
        }
        const auto first=frame;
        composeScene(frame,p,.5,1280,700,5);
        bool moved=frame.size()!=first.size();
        for(size_t j=0;!moved && j<frame.size();++j)
            moved=frame[j].x!=first[j].x || frame[j].y!=first[j].y;
        check(moved);
        for(int k=0;k<200;++k) {
            composeScene(frame,p,k*.21,1280,700,5);
            for(auto g:frame) {
                check(std::isfinite(g.x) && std::isfinite(g.y) && g.character>=32 && g.character<127);
                check(g.intensity>=0 && g.intensity<=100);
            }
        }
        for (int size : {40,90,110}) {
            p.size=size;
            for(int width : {32,360,1440,3840}) {
                composeScene(frame,p,9,width,810,4);
                check(!frame.empty() && frame.size()<50000);
            }
        }
        p.size=90;
        composeScene(frame,p,1,0,0,5);
        check(frame.empty());
    }
    p.enabled=false;
    p.pause=false;
    p.speed=200;
    p.size=110;
    p.opacity=40;
    p.fps=60;
    check(Performance::decode(p.encode())==p);
    composeScene(frame,p,1,1280,700,5);
    check(frame.empty());
    std::cout << "All four scenes, motion, defaults, disabled mode and preference checks passed.\n";
}
