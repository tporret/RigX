#include "StereoSTFT.h"
#include "Transpose.h"
#include "Ethereal.h"
#include "Silence.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string_view>
#include <vector>

using namespace rigx::spectral;
static unsigned allocations;
void* operator new(std::size_t bytes) {
    ++allocations;
    if(auto p=std::malloc(std::max<std::size_t>(bytes,1))) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
void operator delete[](void* p,std::size_t) noexcept { std::free(p); }
#define CHECK(x) do { if(!(x)) { std::printf("failed line %d: %s\n",__LINE__,#x); std::exit(1); } } while(false)

using Audio=std::vector<float>;
static double worst[4]{};
static void verify(int index,int overlap,Window w,int rate,std::string_view test) {
    const int n=512<<index,hop=n/overlap;
    StereoSTFT stft(n,overlap,w);
    CHECK(stft.getLatencySamples()==n && stft.getHopSize()==hop);
    stft.prepare(rate,777);
    Audio l(n*5+43),r(l.size());
    if(test=="latency") {
        l[0]=1; r[hop-1]=-.75f; l[hop]=.5f; r[2*n+17]=1;
    } else {
        std::uint32_t seed=74;
        for(int i=0;i<4*n+43;++i) {
            seed=1664525u*seed+1013904223u;
            l[i]=float(seed>>8)/8388608.f-1;
            r[i]=float(.21+.35*std::sin(i*.081)+(i%2?.1:-.1));
        }
    }
    auto a=l,b=r;
    int frames=0;
    auto edit=[&](Frame& frame) noexcept {
        ++frames;
        CHECK(frame.left.size()==std::size_t(n/2+1) && frame.right.size()==frame.left.size());
        CHECK(frame.frequency(n/2)==rate*.5 && frame.hopSize==hop);
        if(test=="realtime") {
            for(auto& z:frame.left) z=std::polar(std::abs(z)*.5,std::arg(z));
            for(auto& z:frame.right) z=-z;
        }
    };
    const auto before=allocations;
    constexpr int blocks[]{1,31,257,777,3,128,64};
    for(int i=0,j=0;i<int(l.size());++j) {
        int count=std::min(blocks[j%7],int(l.size())-i);
        stft.process(std::span(l).subspan(i,count),std::span(r).subspan(i,count),edit);
        i+=count;
    }
    CHECK(frames==int(l.size())/hop);
    double error=0;
    for(int i=0;i<int(l.size());++i) {
        double x=i<n?0:a[i-n], y=i<n?0:b[i-n];
        if(test=="realtime") { x*=.5; y=-y; }
        CHECK(std::isfinite(l[i]) && std::isfinite(r[i]));
        error=std::max({error,std::abs(l[i]-x),std::abs(r[i]-y)});
    }
    CHECK(error<1.e-6);
    if(test=="latency") {
        CHECK(l[n]==1 && r[n+hop-1]==-.75f && r[3*n+17]==1);
    }
    worst[index]=std::max(worst[index],error);
    if(test=="realtime") {
        stft.reset();
        std::fill(l.begin(),l.end(),.25f); r=l;
        auto mute=[&](Frame& f) noexcept {
            ++frames;
            for(auto& z:f.left) z=0;
            for(auto& z:f.right) z=0;
        };
        stft.process(l,r,mute);
        CHECK(l.back()==0);
        std::fill(l.begin(),l.end(),.25f); r=l;
        stft.process(l,r,mute,true);
        CHECK(l.back()==.25f);
        for(int i=1;i<int(l.size());++i) CHECK(std::abs(l[i]-l[i-1])<.003f);
        auto stopped=frames;
        std::fill(l.begin(),l.end(),.25f); r=l;
        stft.process(l,r,mute,true);
        CHECK(frames==stopped);
        std::fill(l.begin(),l.end(),0.f); r=l;
        stft.process(l,r,edit);
        for(int i=0;i<int(l.size());++i) {
            CHECK(l[i]==(i<n?.25f:0.f));
            CHECK(r[i]==l[i]);
        }
        // Flush a pending non-zero overlap sum and the delayed dry signal.
        std::fill(l.begin(),l.end(),.5f); r=l;
        stft.process(l,r);
        stft.reset();
        std::fill(l.begin(),l.end(),0.f); r=l;
        stft.process(l,r);
        for(int i=0;i<int(l.size());++i) CHECK(l[i]==0 && r[i]==0);
    }
    CHECK(before==allocations);
}

static void transposeTest(int rate, Transpose::Quality quality) {
    Transpose fx(quality);
    fx.prepare(rate,257);
    Audio l(rate),r(rate);
    const auto before=allocations;
    constexpr double tau=6.283185307179586;
    // Compare the complex projection in consecutive quarter-second spans.
    auto project=[&](double hz,int start) {
        Frame::Bin sum{},osc=1,delta=std::polar(1.,-tau*hz/rate);
        for(int i=0;i<rate/4;++i) { sum+=double(l[start+i])*osc; osc*=delta; }
        return sum*(8./rate);
    };
    for(float shift:{-24.f,-12.f,-7.f,7.f,12.f,24.f}) {
        fx.reset();
        float cents=shift==-7?37.f:0.f;
        double target=440*std::exp2((shift+.01*cents)/12);
        for(int i=0;i<rate;++i) {
            l[i]=float(.25*std::sin(tau*440*i/rate));
            r[i]=-.5f*l[i];
        }
        fx.process(l,r,{shift,cents,shift==12?1.f:0.f,100});
        auto a=project(target,rate/2),b=project(target,rate*3/4);
        double error=std::remainder(std::arg(b*std::conj(a))-tau*target/4,tau)*4/tau;
        CHECK(std::abs(a)>.04 && std::abs(error)<.15);
        CHECK(std::abs(project(440,rate/2))<.015);
        for(int i=0;i<rate;++i) CHECK(std::abs(r[i]+.5f*l[i])<1.e-5f);
    }
    fx.reset();
    for(int i=0;i<rate;++i)
        l[i]=r[i]=float(.2*(std::sin(tau*330*i/rate)+std::sin(tau*660*i/rate)+std::sin(tau*990*i/rate)));
    fx.process(l,r,{7,0,0,100});
    for(double hz:{330.,660.,990.}) CHECK(std::abs(project(hz*std::exp2(7./12),rate/2))>.1);
    if(quality==Transpose::Quality::Detail && rate<=48000) {
        fx.reset();
        for(int i=0;i<rate;++i)
            l[i]=r[i]=float(.2*(std::sin(tau*220*i/rate)+std::sin(tau*277.18*i/rate)+std::sin(tau*329.63*i/rate)));
        fx.process(l,r,{-2,0,0,100});
        for(double hz:{220.,277.18,329.63}) CHECK(std::abs(project(hz*std::exp2(-2./12),rate/2))>.075);
    }
    fx.reset();
    std::fill(l.begin(),l.end(),0.f); r=l; l[17]=1;
    fx.process(l,r,{-12,0,0,0});
    for(int i=0;i<rate;++i) CHECK(l[i]==(i==17+fx.getLatencySamples()?1.f:0.f));
    CHECK(allocations==before);
}

static void etherealTest(int rate) {
    Ethereal fx;
    fx.prepare(rate,257);
    CHECK(fx.getLatencySamples()==2048);
    Audio l(rate),r(rate);
    Ethereal::Params p;
    p.mix=100; p.smear=0;
    const auto before=allocations;
    float previous=0;
    auto run=[&](bool signal) {
        for(int i=0;i<rate;++i) {
            l[i]=signal?float(.2*std::sin(6.283185307179586*330*i/rate)):0.f;
            r[i]=-.5f*l[i];
        }
        fx.process(l,r,p);
        double energy=0;
        for(int i=0;i<rate;++i) {
            CHECK(std::isfinite(l[i]) && std::abs(r[i]+.5f*l[i])<1.e-5f);
            CHECK(std::abs(l[i]-previous)<.035f);
            previous=l[i];
            if(i>rate/2) energy+=l[i]*l[i];
        }
        return std::sqrt(2*energy/rate);
    };
    CHECK(run(true)>.1);
    p.freeze=1;
    run(true);
    CHECK(fx.holding());
    double first=run(false);
    CHECK(first>.06);
    for(int i=0;i<4;++i) {
        auto energy=run(false);
        CHECK(energy>first*.5 && energy<first*1.6);
    }
    p.shift=12;
    run(false);
    int crossings=0;
    for(int i=rate/2;i<rate;++i) if(l[i-1]<=0 && l[i]>0) ++crossings;
    CHECK(std::abs(crossings-330)<5);
    p.freeze=0;
    CHECK(run(false)<1.e-6 && !fx.holding());
    fx.reset(); p.freeze=1; p.shift=0;
    CHECK(run(false)==0 && !fx.holding());
    run(true);
    CHECK(fx.holding() && run(false)>.06);
    fx.reset(); previous=0; p.freeze=0; p.smear=100;
    CHECK(run(false)==0);
    run(true);
    CHECK(run(false)>.025);
    fx.reset(); p.mix=0;
    std::fill(l.begin(),l.end(),0.f); r=l; l[17]=1;
    fx.process(l,r,p);
    for(int i=0;i<rate;++i) CHECK(l[i]==(i==2065?1.f:0.f));
    CHECK(before==allocations);
}

static void silenceTest(int rate,bool learn,int hum) {
    Silence fx;
    fx.prepare(rate,257);
    CHECK(fx.getLatencySamples()==1024);
    Silence::Params p;
    p.mode=p.learn=learn?1.f:0.f;
    Audio l(rate),r(rate);
    unsigned seed=13;
    double tau=6.283185307179586;
    auto before=allocations;
    auto run=[&](float tone,double scale) {
        for(int i=0;i<rate;++i) {
            seed=1664525u*seed+1013904223u;
            double noise=hum?.009*std::sin(tau*hum*i/rate)+.004*std::sin(tau*2*hum*i/rate)
                            :.011*(double(seed)/2147483648.-1);
            l[i]=float(scale*noise+tone*std::sin(tau*880*i/rate));
            r[i]=-.75f*l[i];
        }
        for(int i=0;i<rate;i+=257) {
            int n=std::min(rate-i,257);
            fx.process(std::span(l).subspan(i,n),std::span(r).subspan(i,n),p);
        }
        double error=0;
        for(int i=rate/2;i<rate;++i) {
            CHECK(std::isfinite(l[i]) && std::abs(r[i]+.75*l[i])<1.e-6);
            double residual=l[i]-tone*std::sin(tau*880*(i-1024)/rate);
            error+=residual*residual;
        }
        return std::sqrt(error*2/rate);
    };
    run(0,1);
    CHECK(fx.status()==(learn?Silence::Status::Learning:Silence::Status::Adaptive));
    p.learn=0;
    double clean=run(0,1);
    CHECK(fx.status()==(learn?Silence::Status::Profiled:Silence::Status::Adaptive));
    double floor=fx.noiseFloorDb();
    CHECK(floor>-60 && floor<-38 && fx.suppressionDb()>6);
    double residual=run(.2f,1);
    CHECK(std::abs(fx.noiseFloorDb()-floor)<1);
    double baseline=hum?std::sqrt(.000097/2):.011/std::sqrt(3.);
    std::printf("%d %s %s: quiet %.2f dB, tone residual improvement %.2f dB\n",
        rate,learn?"learned":"adaptive",hum==60?"60 Hz":hum==50?"50 Hz":"hiss",20*std::log10(baseline/clean),
        20*std::log10(baseline/residual));
    CHECK(clean<baseline*.45 && residual<baseline*.7);
    run(0,.45);
    if(learn) CHECK(fx.noiseFloorDb()==floor);
    else CHECK(fx.noiseFloorDb()<floor-3);
    fx.reset();
    CHECK(fx.hasProfile()==learn);
    p.mix=0;
    std::fill(l.begin(),l.end(),0.f); r=l; l[31]=1;
    fx.process(l,r,p);
    for(int i=0;i<rate;++i) CHECK(std::abs(l[i]-(i==1055?1.f:0.f))<1.e-6);
    CHECK(allocations==before);
}

int main(int argc,char** argv) {
    CHECK(argc==2);
    if(std::string_view(argv[1])=="silence") {
        for(int rate:{44100,48000,96000})
            for(bool learn:{false,true}) for(int hum:{0,50,60}) silenceTest(rate,learn,hum);
        return 0;
    }
    if(std::string_view(argv[1])=="ethereal") {
        for(int rate:{44100,48000,96000}) etherealTest(rate);
        return 0;
    }
    if(std::string_view(argv[1])=="transpose") {
        for(int rate:{44100,48000,96000})
            for(auto quality:{Transpose::Quality::Live,Transpose::Quality::Detail})
                transposeTest(rate,quality);
        return 0;
    }
    for(int i=0;i<4;++i) {
        for(int overlap:{2,4,8})
            for(auto w:{Window::Hann,Window::BlackmanHarris})
                for(int rate:{44100,48000,96000}) verify(i,overlap,w,rate,argv[1]);
        std::printf("N=%d worst absolute error %.9g\n",512<<i,worst[i]);
    }
}
