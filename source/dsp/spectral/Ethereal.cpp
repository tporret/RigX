#include "Ethereal.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rigx::spectral {
void Ethereal::prepare(double rate,int maxBlock) {
    block=0;
    stft.prepare(rate,maxBlock);
    for(int i=0;i<2;++i) {
        delay[i].resize(getLatencySamples());
        dry[i].resize(maxBlock);
    }
    bands.resize(getLatencySamples()/2+1);
    sumL.resize(bands.size()); sumR.resize(bands.size());
    slew=1-std::exp(-1/(.015*rate));
    block=maxBlock;
    reset();
}
void Ethereal::reset() noexcept {
    stft.reset();
    for(auto& d:delay) std::fill(d.begin(),d.end(),0.f);
    std::fill(bands.begin(),bands.end(),Band{});
    cursor=frames=0; fresh=true; captured=false; fade=0; random=47;
}
void Ethereal::render(Frame& f) noexcept {
    constexpr double pi=std::numbers::pi;
    const double dt=f.hopSize/f.sampleRate, step=2*pi*f.hopSize/f.fftSize;
    const double smooth=frames?1-std::exp(-dt/.025):1;
    const double smear=blur.tick(target.smear*.01,smooth);
    const double ratio=std::exp2(pitch.tick(target.shift,smooth)/12);
    const double hp=low.tick(target.lowCut,smooth), lp=high.tick(target.highCut,smooth);
    const double attack=1-std::exp(-dt/(.0001+.12*smear*smear));
    const double release=1-std::exp(-dt/(.0001+2.5*smear*smear));
    const int last=f.fftSize/2;
    std::fill(sumL.begin(),sumL.end(),Bin{});
    std::fill(sumR.begin(),sumR.end(),Bin{});
    double energy=0;
    for(int k=1;k<last;++k) {
        auto& b=bands[k];
        auto& v=b.live;
        auto l=f.left[k],r=f.right[k];
        const auto cross=l*std::conj(b.prevL)+r*std::conj(b.prevR);
        b.prevL=l; b.prevR=r;
        double input=std::norm(l)+std::norm(r);
        double old=std::norm(v.left)+std::norm(v.right);
        if(input>1.e-18 && input>old*.0001) {
            // The stereo cross product estimates the shared phase advance.
            v.frequency=std::norm(cross)>1.e-32?k+std::remainder(std::arg(cross)-step*k,2*pi)/step:k;
            v.frequency=std::clamp(v.frequency,0.,double(last));
            auto follow=[&](Bin x,Bin previous) {
                double mag=std::abs(x), prior=std::abs(previous);
                if(mag<1.e-12) return previous*std::polar(1-release,step*v.frequency);
                return x*(std::lerp(prior,mag,mag>prior?attack:release)/mag);
            };
            v.left=follow(l,v.left); v.right=follow(r,v.right);
        } else if(old>1.e-24) {
            auto advance=std::polar(1-release,step*v.frequency);
            v.left*=advance; v.right*=advance;
        } else v={};
        energy+=std::norm(v.left)+std::norm(v.right);
    }
    // Recalling an armed preset must not permanently capture startup silence.
    frames=energy>1.e-8?std::min(frames+1,4):0;
    bool freeze=target.freeze>=.5f;
    bool capture=freeze && !captured && frames>=4;
    if(capture) captured=true;
    fade=std::clamp(fade+(freeze && captured?dt:-dt)/.08,0.,1.);
    if(!freeze && fade==0) captured=false;
    const double weight=.5-.5*std::cos(pi*fade);
    // Give each local peak and its Hann side lobes one trajectory. Independent
    // walks inside a lobe would produce deep, periodic cancellation.
    if(capture) {
        auto power=[&](int k) {
            auto& v=bands[k].live;
            return std::norm(v.left)+std::norm(v.right);
        };
        for(int k=1;k<last;++k) {
            auto& b=bands[k];
            int peak=k;
            for(int j=std::max(1,k-2);j<=std::min(last-1,k+2);++j)
                if(power(j)>power(peak)) peak=j;
            b.held=b.live;
            b.held.frequency=bands[peak].live.frequency;
            b.peak=peak;
            b.drift=0;
        }
    }
    if(captured && !capture)
        for(int k=1;k<last;++k) {
            auto& b=bands[k];
            random=random*1664525u+1013904223u;
            b.drift+=dt*5*((double(random)/2147483648.-1)-b.drift);
        }
    for(int k=1;k<last;++k) {
        auto& b=bands[k];
        if(captured && !capture) {
            auto rotate=std::polar(1.,step*b.held.frequency+dt*24*bands[b.peak].drift);
            b.held.left*=rotate; b.held.right*=rotate;
        }
        auto add=[&](Voice& v,double amount) {
            if(v.left==Bin{} && v.right==Bin{}) return;
            double delta=v.frequency*(ratio-1);
            v.rotation=std::remainder(v.rotation+step*delta,2*pi);
            int offset=int(std::round(delta)),dest=k+offset;
            if(dest<=0 || dest>=last || amount==0 || ratio*v.frequency>=last) return;
            double hz=f.frequency(dest),a=hp/hz,d=hz/lp;
            double filter=1/std::sqrt((1+a*a*a*a)*(1+d*d*d*d));
            auto rot=std::polar(amount*filter,v.rotation+(offset%2)*pi);
            sumL[dest]+=v.left*rot; sumR[dest]+=v.right*rot;
        };
        add(b.live,1-weight);
        if(captured) add(b.held,weight);
    }
    std::copy(sumL.begin(),sumL.end(),f.left.begin());
    std::copy(sumR.begin(),sumR.end(),f.right.begin());
}
void Ethereal::process(std::span<float> l,std::span<float> r,Params p) noexcept {
    if(!block || l.size()!=r.size() || l.empty()) return;
    target=p;
    target.smear=std::clamp(p.smear,0.f,100.f);
    target.shift=std::clamp(p.shift,-12.f,12.f);
    target.lowCut=std::clamp(p.lowCut,20.f,2000.f);
    target.highCut=std::clamp(p.highCut,2000.f,20000.f);
    double level=std::pow(10.,std::clamp(p.output,-60.f,12.f)/20.);
    double blend=std::clamp(p.mix,0.f,100.f)*.01;
    while(!l.empty()) {
        auto count=std::min(l.size(),std::size_t(block));
        for(std::size_t i=0;i<count;++i) {
            dry[0][i]=delay[0][cursor]; dry[1][i]=delay[1][cursor];
            delay[0][cursor]=l[i]; delay[1][cursor]=r[i];
            cursor=(cursor+1)%getLatencySamples();
        }
        stft.process(l.first(count),r.first(count),[this](Frame& f) noexcept { render(f); });
        for(std::size_t i=0;i<count;++i) {
            float g=float(gain.tick(level,fresh?1:slew));
            float m=float(mix.tick(blend,fresh?1:slew));
            fresh=false;
            const float duckGain=duck.tick(dry[0][i],dry[1][i]);
            l[i]=g*std::lerp(dry[0][i],duckGain*l[i],m);
            r[i]=g*std::lerp(dry[1][i],duckGain*r[i],m);
        }
        l=l.subspan(count); r=r.subspan(count);
    }
}
}
