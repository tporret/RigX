#include "Tuner.h"
#include <algorithm>
#include <cmath>

namespace rigx {
void Tuner::prepare(double sr) noexcept {
    if(!std::isfinite(sr) || sr<8000) { rate=0; return; }
    divisor=std::max(1,int(std::round(sr/12000.)));
    rate=sr/divisor;
    filter=float(1-std::exp(-6.283185307*1600/sr));
    ramp=float(1/(.005*sr));
    generation.fetch_add(1);
}

void Tuner::open(bool enable) noexcept {
    active=false;
    generation.fetch_add(1);
    read.store(written.load());
    head=valid=missed=0;
    lastHz=0;
    active=enable;
}

void Tuner::capture(const float* left,const float* right,int samples) noexcept {
    if(!active.load() || !rate) return;
    auto id=generation.load();
    if(id!=seen) {
        seen=id; counter=0;
        a[0]=a[1]=b[0]=b[1]=0;
    }
    unsigned w=written.load(std::memory_order_relaxed), r=read.load(std::memory_order_acquire);
    for(int i=0;i<samples;++i) {
        for(int c=0;c<2;++c) {
            float x=c?right[i]:left[i];
            a[c]+=filter*(x-a[c]);
            b[c]+=filter*(a[c]-b[c]);
        }
        if(++counter<divisor) continue;
        counter=0;
        if(w-r<capacity) fifo[w++%capacity]={b[0],b[1],rate,id};
    }
    written.store(w,std::memory_order_release);
}

void Tuner::monitor(float* left,float* right,int samples) noexcept {
    bool silent=active.load() && mute.load();
    if(!silent && level==1) return;
    for(int i=0;i<samples;++i) {
        level=silent?std::max(0.f,level-ramp):std::min(1.f,level+ramp);
        left[i]*=level;
        right[i]*=level;
    }
}

Tuner::Reading Tuner::describe(double hz) const noexcept {
    if(hz<=0 || !std::isfinite(hz)) return {};
    const double key=69+12*std::log2(hz/reference);
    int note=selected<0?int(std::round(key)):strings[tuning][selected];
    return {hz,100*(key-note),note};
}

Tuner::Reading Tuner::poll() noexcept {
    auto r=read.load(std::memory_order_relaxed), w=written.load(std::memory_order_acquire);
    if(r==w) {
        if(++missed>=4) { lastHz=0; valid=0; }
        return describe(lastHz);
    }
    missed=0;
    while(r!=w) {
        auto s=fifo[r++%capacity];
        if(epoch!=s.generation) {
            epoch=s.generation;
            analysisRate=s.rate;
            valid=head=0; lastHz=0;
        }
        history[head]=s;
        head=(head+1)%size;
        valid=std::min(valid+1,size);
    }
    read.store(r,std::memory_order_release);
    double hz=valid==size?estimate():0;
    if(hz>0 && std::abs(hz-lastHz)<hz*.01) hz=.55*hz+.45*lastHz;
    lastHz=hz;
    return describe(hz);
}

double Tuner::estimate() const noexcept {
    // Choose the stronger channel after removing DC. Summing could cancel
    // opposite-polarity stereo interfaces.
    double mean[2]{},power[2]{};
    for(auto s:history) {
        mean[0]+=s.left; mean[1]+=s.right;
        power[0]+=s.left*s.left; power[1]+=s.right*s.right;
    }
    for(int c=0;c<2;++c) {
        mean[c]/=size;
        power[c]-=size*mean[c]*mean[c];
    }
    bool right=power[1]>power[0];
    if(!(power[right]>size*1.e-7)) return 0;
    std::array<double,size> x,score{};
    for(int i=0;i<size;++i) {
        auto s=history[(head+i)%size];
        x[i]=(right?s.right:s.left)-mean[right];
    }
    // Normalized square difference. Search the first strong periodic peak,
    // then interpolate several periods apart for sub-cent resolution.
    int first=std::max(3,int(analysisRate/1400)), last=std::min(size/3,int(analysisRate/40));
    auto correlation=[&](int lag) {
        double dot=0,energy=0;
        for(int i=lag;i<size;++i) {
            double u=x[i],v=x[i-lag];
            dot+=u*v; energy+=u*u+v*v;
        }
        return 2*dot/(energy+1.e-20);
    };
    double best=0;
    int start=0;
    for(int lag=1;lag<=last+1;++lag) {
        score[lag]=correlation(lag);
        if(!start && score[lag]<0) start=std::max(lag,first);
        if(start && lag>=start && lag<=last) best=std::max(best,score[lag]);
    }
    if(!start || best<.84) return 0;
    for(int lag=start;lag<=last;++lag) {
        if(score[lag]<best*.93 || score[lag]<score[lag-1] || score[lag]<=score[lag+1]) continue;
        auto refine=[&](int k) {
            double a=correlation(k-1),b=correlation(k),c=correlation(k+1);
            return k+std::clamp(.5*(c-a)/std::max(1.e-12,2*b-a-c),-.5,.5);
        };
        double period=refine(lag);
        int multiple=std::clamp(int((size*.45)/period),1,24);
        int k=int(std::round(period*multiple));
        if(correlation(k)>.8) period=refine(k)/multiple;
        return analysisRate/period;
    }
    return 0;
}
}
