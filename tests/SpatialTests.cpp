#include "Performance.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <new>

static unsigned allocations;
void* operator new(std::size_t n) {
    ++allocations;
    if(auto p=std::malloc(n)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
#define CHECK(x) do { if(!(x)) { std::printf("failed line %d: %s\n",__LINE__,#x); std::exit(1); } } while(false)
using namespace spatial;
template<class T> void check(int sr) {
    T fx;
    typename T::Params p;
    fx.prepare(sr,256);
    CHECK(fx.getLatencySamples()==0);
    std::vector<float> l(sr*4),r(sr*4);
    for(int i=0;i<sr;++i) l[i]=r[i]=.22f*std::sin(6.283185307*220*i/sr);
    auto input=l;
    p.mix=100;
    unsigned before=allocations;
    auto run=[&](int start,int end,bool bypass=false) {
        for(int i=start;i<end;i+=256) {
            int count=std::min(end-i,256);
            fx.process(std::span(l).subspan(i,count),std::span(r).subspan(i,count),p,bypass);
        }
    };
    run(0,4*sr,true);
    CHECK(l==input && r==input);
    run(0,sr*2);
    if constexpr(requires{p.freeze;}) p.freeze=1;
    run(sr*2,sr*4);
    CHECK(before==allocations);
    double diff=0,early=0,late=0;
    int crossings=0;
    for(int i=0;i<sr*4;++i) {
        CHECK(std::isfinite(l[i]) && std::isfinite(r[i]));
        diff+=std::abs(l[i]-r[i]);
        if(i>=sr*2 && i<sr*3) early+=l[i]*l[i];
        if(i>=sr*3) late+=l[i]*l[i];
        if(i>sr/2 && i<sr && l[i-1]<0 && l[i]>=0) ++crossings;
    }
    if constexpr(requires{p.freeze;}) {
        CHECK(early>.001 && late>early*.7 && late<early*1.3);
        for(auto x:l) CHECK(std::abs(x)<=1);
        p.freeze=0;
    }
    if constexpr(requires{p.pitchA;}) CHECK(diff>1);
    if constexpr(requires{p.grain;}) {
        CHECK(crossings>190 && crossings<250);
        fx.reset(); p.grain=200; p.diffusion=p.feedback=0; p.spread=100;
        std::fill(l.begin(),l.end(),0.f); r=l;
        // Reader launched at 100 ms encounters 80 ms before 60 ms at 2x.
        l[sr*6/100]=-.5f; l[sr*8/100]=.5f;
        run(0,sr/5);
        auto pulse=[&](int t) {
            float sum=0;
            for(int j=-2;j<=3;++j) sum+=l[t+j];
            return sum;
        };
        CHECK(pulse(sr*11/100)>.001f && pulse(sr*12/100)<-.001f);
    }
    if constexpr(requires{p.wide;}) {
        for(bool detune:{true,false}) {
            fx.reset(); l=input; r=input;
            p.pitchA=detune?-9.f:0.f; p.pitchB=-p.pitchA;
            p.delayA=12; p.delayB=detune?12.f:21.f;
            run(0,sr);
            double separation=0;
            for(int j=sr/2;j<sr;++j) separation+=std::abs(l[j]-r[j]);
            CHECK(separation>1);
        }
    }
    fx.reset();
    std::fill(l.begin(),l.end(),0.f); r=l;
    run(0,sr*4);
    for(int i=0;i<sr*4;++i) CHECK(l[i]==0 && r[i]==0);
}
void performance(int sr) {
    Ceiling limiter; Flux flux; Nebula cloud;
    limiter.prepare(sr,128); flux.prepare(sr,128); cloud.prepare(sr,128);
    std::vector<float> l(sr),r(sr);
    auto before=allocations;
    l[0]=.25f; r[0]=-.125f;
    limiter.process(l,r,{});
    CHECK(l[128]==.25f && r[128]==-.125f);
    // A quarter-rate sinusoid offset 45 degrees has all samples below
    // -1 dBFS but its reconstructed peaks exceed the default limit.
    for(int i=0;i<sr;++i) { l[i]=i%4<2?.8f:-.8f; r[i]=l[i]*.25f; }
    limiter.process(l,r,{});
    CHECK(limiter.reductionDb()>1.8f);
    CHECK(std::abs(l[sr-1])*std::sqrt(2.f)<.892f);
    for(int i=0;i<sr;++i) CHECK(std::abs(r[i]-.25f*l[i])<1.e-6f);
    limiter.reset();
    std::fill(l.begin(),l.end(),0.f); l[1]=8; r=l;
    limiter.process(l,r,{});
    CHECK(l[129]>.87f && l[129]<.892f);
    Flux::Params f;
    f.drive=f.envelope=0; f.resonance=.707f; f.cutoff=1000;
    for(int mode=0;mode<4;++mode) {
        flux.reset(); f.mode=float(mode);
        std::fill(l.begin(),l.end(),.25f); r=l;
        flux.process(l,r,f);
        CHECK(std::abs(l.back()-(mode==0 || mode==3?.25f:0.f))<.001f);
    }
    for(int mode=0;mode<3;++mode) {
        f.driveType=float(mode); f.resonance=12; f.depth=4; f.envelope=-4; f.drive=18;
        for(int i=0;i<sr;++i) l[i]=r[i]=.4f*std::sin(i*.03f);
        flux.process(l,r,f);
        for(float v:l) CHECK(std::isfinite(v));
        cloud.reset();
        Nebula::Params p;
        p.window=p.direction=float(mode); p.mix=100; p.density=16;
        for(int i=0;i<sr;++i) l[i]=r[i]=.4f*std::sin(i*.03f);
        cloud.process(l,r,p);
        p.freeze=1;
        for(int pass=0;pass<2;++pass) {
            std::fill(l.begin(),l.end(),0.f); r=l;
            cloud.process(l,r,p);
        }
        double energy=0,diff=0;
        for(int i=0;i<sr;++i) { energy+=l[i]*l[i]; diff+=std::abs(l[i]-r[i]); }
        CHECK(std::isfinite(energy) && energy>1 && diff>1);
        cloud.reset();
        std::fill(l.begin(),l.end(),0.f); r=l;
        cloud.process(l,r,p);
        for(auto v:l) CHECK(v==0);
    }
    CHECK(before==allocations);
}

int main(int argc,char**) {
    for(int sr:{44100,48000,96000}) {
        if(argc>1) { performance(sr); continue; }
        check<AmbientFdnVerb>(sr); check<MicroPitchDelay>(sr); check<CrystalsReverseDelay>(sr);
    }
}
