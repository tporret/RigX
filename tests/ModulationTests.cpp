#include "../source/dsp/Halo.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>

#define CHECK(c) do { if(!(c)){std::fprintf(stderr,"failed at %d: %s\n",__LINE__,#c);std::exit(1);} } while(false)
using rigx::Halo;
using namespace rigx::halo;

void matrix() {
    double worstSum=0,worstPower=0;
    for(int j=0;j<=1000;++j) for(int m=0;m<=20;++m) {
        float pos=j*.002f-1, mix=m*.05f;
        for(float l:{-1.f,0.f,.32f,1.f}) for(float r:{-1.f,0.f,.71f,1.f}) {
            auto y=AutoPanCore::process(l,r,pos,0,mix);
            CHECK(std::isfinite(y.l) && std::isfinite(y.r));
            worstSum=std::max(worstSum,std::abs(double(y.l)+y.r-l-r));
            if(!m || j==500) CHECK(y.l==l && y.r==r);
            if(m==20 && j==0) CHECK(y.r==0 && y.l==l+r);
            if(m==20 && j==1000) CHECK(y.l==0 && y.r==l+r);
        }
        auto p=AutoPanCore::process(1,1,pos,1,mix);
        double radius=std::lerp(std::sqrt(2.),1.,double(mix));
        CHECK(p.l>=0 && p.r>=0);
        worstPower=std::max(worstPower,std::abs(p.l*p.l+p.r*p.r-radius*radius));
    }
    std::printf("sum error %.9g, power error %.9g\n",worstSum,worstPower);
    CHECK(worstSum<3e-7 && worstPower<1.5e-6);
}

void clocks(double sr) {
    constexpr double beats[]={1,.5,1./3,.75,.25,2,4,2./3,1.5};
    ModLFO f;
    f.prepare(sr);
    for(int d=0;d<9;++d) for(double beat:{-4.75,0.,15.83,1.}) {
        f.begin(2,d,0,false,123,beat,true);
        double phase=beat/beats[d];
        CHECK(std::abs(f.phase-(phase-std::floor(phase)))<1e-10);
        for(int i=0;i<131;++i) f.tick(7);
        phase+=131*123/(60*sr*beats[d]);
        CHECK(std::abs(std::remainder(f.phase-phase,1.))<1e-10);
    }
    f.prepare(sr);
    f.begin(2,0,0,false,0,10,true);
    f.tick(7);
    CHECK(f.v==0 && f.q==1 && std::abs(f.phase-7/sr)<1e-12);
    f.begin(2,0,0,false,120,std::numeric_limits<double>::quiet_NaN(),true);
    f.tick(7);
    CHECK(std::abs(f.phase-9/sr)<1e-12);
    f.tap();
    for(int i=0;i<int(sr/10);++i) f.tick(1);
    f.tap();
    CHECK(f.count==1 && std::abs(f.tapped-10)<1e-8);
    f.elapsed=.05; f.tap();
    CHECK(f.count==1 && f.elapsed==.05);
    f.elapsed=2.01; f.tap();
    CHECK(f.count==0 && f.phase==0);
}

void automation(double sr) {
    Halo h;
    h.prepare(sr,127);
    Halo::Params p;
    p.mode=4; p.clock=2; p.target=2; p.heel=100; p.toe=0;
    std::array<float,127> a,b;
    float last=0;
    for(int i=0;i<600;++i) {
        p.expression=i%3?0:100;
        p.wave=float(i%5); p.division=float(i%9);
        p.pan=i<200?0:float((i/12)%2);
        p.mix=float((i*31)%101);
        h.transport(140,-1.3+i*.13,true);
        a.fill(.32f); b.fill(-.17f);
        h.process(a,b,p);
        for(size_t j=0;j<a.size();++j) {
            CHECK(std::isfinite(a[j]+b[j]));
            if(i<200) CHECK(std::abs(a[j]+b[j]-.15f)<1e-6f);
            if(i || j) CHECK(std::abs(a[j]-last)<.016f);
            last=a[j];
        }
    }
    h.reset();
    p.division=0;
    h.transport(120,.25,true);
    h.process(a,b,p);
    h.process(a,b,p);
    CHECK(std::abs(h.lfo.phase-(.25+508/sr))<1e-10);
}
int main() {
    matrix();
    for(double sr:{44100.,48000.,88200.,96000.,192000.}) {
        clocks(sr);
        automation(sr);
    }
}
