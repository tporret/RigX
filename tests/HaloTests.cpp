#include "../source/dsp/Halo.h"
#include <cstdio>
#include <cstdlib>
#include <array>

using rigx::Halo;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(1); } } while(false)
using Buffer=std::array<float,256>;

void clocks() {
    rigx::halo::ModLFO f;
    f.tap();
    for(double interval:{.8,.4,.5,.6,.5}) {
        f.elapsed=interval;
        f.tap();
    }
    CHECK(std::abs(f.tapped-2)<1e-8);
    f.elapsed=3; f.tap();
    CHECK(f.count==0);
    f.elapsed=.4; f.tap();
    CHECK(std::abs(f.tapped-2.5)<1e-8);
    Halo h;
    h.prepare(48000,256);
    Halo::Params p;
    p.clock=2; p.division=1;
    Buffer a{},b{};
    for(double beat:{12.125,-.125,9.5}) {
        h.transport(135,beat,true);
        h.process(a,b,p);
        double end=beat*2+256*4.5/48000;
        CHECK(std::abs(h.lfo.phase-(end-std::floor(end)))<1e-10);
    }
    h.reset(); p.clock=1;
    h.process(a,b,p);
    p.tap=1;
    for(int i=0;i<75;++i) h.process(a,b,p);
    p.tap=0;
    h.process(a,b,p);
    CHECK(std::abs(h.lfo.tapped-2.5)<1e-8);
}

void exercise(double sr) {
    Halo h;
    Halo::Params p;
    Buffer a{},b{};
    for(int mode=0;mode<5;++mode)
    for(int wave=0;wave<5;++wave)
    for(int edge:{0,1}) {
        h.prepare(sr,256);
        p.mode=float(mode); p.wave=float(wave);
        p.depth=edge?100.f:0.f; p.rate=edge?15.f:.1f;
        p.cross=edge?1500.f:150.f;
        p.vibe=float(edge);
        for(int block=0;block<32;++block) {
            a.fill(0); b.fill(0);
            a[0]=4; b[0]=-4;
            h.process(a,b,p);
            for(auto* buf:{&a,&b}) for(float x:*buf)
                CHECK(std::isfinite(x) && std::abs(x)<=8.01f);
        }
    }
    for(int law:{0,1}) {
        h.prepare(sr,256);
        p.pan=float(law);
        for(int block=0;block<60;++block) {
            a.fill(.25f); b=a;
            h.process(a,b,p);
            for(size_t i=0;i<a.size();++i)
                CHECK(std::abs(law?a[i]*a[i]+b[i]*b[i]-.0625f:a[i]+b[i]-.5f)<1e-6f);
        }
    }
    h.prepare(sr,256);
    float last=0;
    for(int i=0;i<300;++i) {
        p.mode=float((i/4)%5); p.vibe=float((i/3)%2);
        p.target=float(1+(i/7)%3); p.expression=i%2?100.f:0.f;
        p.wave=float((i/3)%5);
        a.fill(.25f); b=a;
        h.process(a,b,p);
        for(float x:a) {
            if(i>0) CHECK(std::abs(x-last)<.012f);
            last=x;
        }
    }
    p.target=2; p.heel=80; p.toe=20;
    for(float pos:{0.f,100.f}) {
        p.expression=pos;
        for(int i=0;i<80;++i) h.process(a,b,p);
        CHECK(std::abs(h.depth-(pos==0?.8f:.2f))<.001f);
    }
}
int main() {
    clocks();
    for(double sr:{44100.,48000.,96000.}) exercise(sr);
}
