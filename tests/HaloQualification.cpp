#include "AllocationProbe.h"
#include "../source/dsp/Halo.h"
#include <array>
#include <cstdio>
#include <vector>

using rigx::Halo;
using rigx::halo::tau;
#define REQUIRE(c) do { if(!(c)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#c); std::exit(1); } } while(false)

static void checked(Halo& h,std::span<float> a,std::span<float> b,Halo::Params p) {
    checking=true;
    h.process(a,b,p);
    checking=false;
    REQUIRE(allocations==0);
    for(auto ch:{a,b}) for(float x:ch)
        REQUIRE(std::isfinite(x) && std::fpclassify(x)!=FP_SUBNORMAL && std::abs(x)<16);
}

int main() {
    int cases=0;
    double drift=0, rateError=0, tapError=0, delta=0, tail=0;
    for(int sr:{44100,48000,88200,96000,192000}) {
        const int n=sr/2;
        std::vector<float> x(n),y(n);
        for(int i=0;i<n;++i) {
            x[i]=i%4093==0?4.f:float(.6*std::sin(tau*731*i/sr));
            y[i]=float(.35*std::cos(tau*143*i/sr));
        }
        for(int mode=0;mode<5;++mode) {
            Halo::Params p;
            p.mode=float(mode); p.depth=85; p.rate=7.25f;
            Halo ref;
            ref.prepare(sr,n);
            auto l=x,r=y;
            checked(ref,l,r,p);
            for(int block:{16,32,64,128,256,512,1024,2048}) {
                Halo h;
                h.prepare(sr,block);
                REQUIRE(h.getLatencySamples()==0);
                auto a=x,b=y;
                for(int i=0;i<n;i+=block) {
                    size_t count=std::min(n-i,block);
                    checked(h,{a.data()+i,count},{b.data()+i,count},p);
                }
                for(int i=0;i<n;++i)
                    delta=std::max({delta,std::abs(double(a[i])-l[i]),std::abs(double(b[i])-r[i])});
                ++cases;
            }
        }
        rigx::halo::ModLFO f;
        for(float hz:{.1f,1.4f,15.f}) {
            f.prepare(sr);
            int wraps=0;
            for(int i=0;i<sr*12;++i) {
                double last=f.phase;
                f.tick(hz);
                wraps+=f.phase<last;
            }
            rateError=std::max(rateError,100*std::abs((wraps+f.phase)/(12.*hz)-1));
        }
        f.prepare(sr);
        f.tap();
        for(int k=0;k<5;++k) {
            for(int i=0;i<sr/2;++i) f.tick(1);
            f.tap();
        }
        tapError=std::max(tapError,std::abs(1000/f.tapped-500));
        double beat=-2.25;
        for(int i=0;i<4096;++i) {
            int count=1+i*59%511;
            double bpm=i%2?73:189;
            if(i%101==0) beat=-.125;
            f.begin(2,2,0,false,bpm,beat,true);
            for(int j=0;j<count;++j) f.tick(1);
            beat+=count*bpm/(60*sr);
            drift=std::max(drift,std::abs(std::remainder(f.phase-3*beat,1.))*20*sr/bpm);
        }
    }
    REQUIRE(cases==200 && delta<1e-6 && drift<1 && rateError<.01 && tapError<1);
    std::array<Halo,8> bank;
    std::array<float,128> a,b;
    for(auto& h:bank) h.prepare(48000,128);
    for(int i=0;i<500;++i) {
        a.fill(i%2?.75f:-.75f); b.fill(-.35f);
        for(int k=0;k<8;++k) {
            Halo::Params p;
            p.mode=float((i/8+k)%5); p.wave=float((i/3+k)%5);
            p.expression=i%2?100.f:0.f; p.target=float(1+k%3);
            p.clock=2; p.vibe=float(i%2);
            bank[k].transport(i%2?88:176,i*.135,true);
            checked(bank[k],a,b,p);
        }
    }
    for(int mode=0;mode<5;++mode) {
        Halo h;
        h.prepare(48000,128);
        Halo::Params p;
        p.mode=float(mode);
        for(int i=0;i<3750;++i) {
            a.fill(0); b.fill(0);
            if(i==0) a[0]=b[0]=4;
            checked(h,a,b,p);
            if(i>=3375) for(float z:a) tail=std::max(tail,std::abs(double(z)));
        }
    }
    std::printf("cases %d delta %.9g rate_pct %.9g host_samples %.9g tap_ms %.9g tail %.9g allocations %u\n",
                cases,delta,rateError,drift,tapError,tail,allocations);
    REQUIRE(tail<1e-7);
}
