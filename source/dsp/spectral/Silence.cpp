#include "Silence.h"
#include <algorithm>
#include <cmath>

namespace rigx::spectral {
void Silence::prepare(double rate,int block) {
    stft.prepare(rate,block);
    if(rate!=sampleRate) {
        bins.assign(getLatencySamples()/2+1,Band{});
        sampleRate=rate;
        profiled=tracking=false;
    }
    reset();
}

void Silence::reset() noexcept {
    stft.reset();
    for(auto& b:bins) {
        b.power=b.average=b.capture=0;
        b.desired=b.gain=1;
    }
    quietTime=captured=0;
    warmup=0;
    noiseDb=-120; attenuation=0;
    current=Status::Adaptive;
}

void Silence::process(std::span<float> l,std::span<float> r,Params params) noexcept {
    target=params;
    stft.process(l,r,[this](Frame& f) noexcept { render(f); });
}

void Silence::render(Frame& f) noexcept {
    const double dt=f.hopSize/f.sampleRate;
    auto coefficient=[dt](double seconds){ return 1-std::exp(-dt/seconds); };
    const double ramp=warmup?coefficient(.025):1;
    const double depth=reduction.tick(std::clamp(target.reduction,0.f,36.f),ramp);
    const double floorGain=std::pow(10.,-depth/20);
    const double offset=sensitivity.tick(std::clamp(target.sensitivity,-12.f,12.f),ramp);
    const double bias=std::pow(10.,offset/10);
    const double smooth=smoothing.tick(std::clamp(target.smoothing,0.f,100.f)*.01,ramp);
    const double wet=mix.tick(std::clamp(target.mix,0.f,100.f)*.01,ramp);
    const int count=int(bins.size());
    double total=0;
    for(int i=0;i<count;++i) {
        auto& b=bins[i];
        // One detector and gain per stereo pair preserve relative phase and pan.
        b.power=.5*(std::norm(f.left[i])+std::norm(f.right[i]));
        total+=b.power*((i==0 || i==count-1)?1:2);
    }
    // Parseval normalization for the periodic Hann window.
    const double norm=.375*f.fftSize*f.fftSize;
    const double rmsSquared=total/norm;
    warmup=std::min(4,warmup+1);
    const bool audible=warmup==4 && rmsSquared>1.e-12;
    const bool learn=target.learn>=.5f;
    if(!learn && captured>0) {
        for(auto& b:bins) b.profile=b.capture;
        profiled=true;
        captured=0;
    }
    if(learn && audible) {
        captured+=1;
        for(auto& b:bins) b.capture+=(b.power-b.capture)/captured;
    }
    bool learned=target.mode>=.5f && profiled;
    current=learn?Status::Learning:learned?Status::Profiled:Status::Adaptive;

    // Require a quiet dwell before updating. Never learn the startup zero
    // padding, digital silence or a loud sustained guitar note.
    quietTime=audible && rmsSquared<.0004?std::min(1.,quietTime+dt):0;
    bool update=quietTime>=.08;
    double down=coefficient(.18),up=coefficient(.7);
    double average=coefficient(.012+.065*smooth);
    double noise=0;
    for(int i=0;i<count;++i) {
        auto& b=bins[i];
        if(update) {
            if(!tracking) b.adaptive=b.power;
            else b.adaptive+=(b.power-b.adaptive)*(b.power>b.adaptive?up:down);
        }
        double estimate=learn && captured>0?b.capture:learned?b.profile:b.adaptive;
        noise+=estimate*((i==0 || i==count-1)?1:2);
        b.average+=average*(b.power-b.average);
        if(b.average<1.e-24) b.average=0;
        // Oversubtracted Wiener estimate with a fast onset escape path.
        double signal=std::max(b.average,.20*b.power);
        double wiener=1-bias*estimate/(signal+1.e-24);
        b.desired=learn?1.:std::clamp(wiener,floorGain,1.);
    }
    tracking|=update;
    noiseDb=float(10*std::log10(std::max(1.e-12,noise/norm)));
    double after=0;
    double open=coefficient(.001+.002*smooth),close=coefficient(.012+.14*smooth);
    for(int i=0;i<count;++i) {
        auto& b=bins[i];
        auto gainAt=[&](int k){ return bins[std::clamp(k,0,count-1)].desired; };
        double adjacent=(gainAt(i-2)+2*gainAt(i-1)+2*gainAt(i+1)+gainAt(i+2))/6;
        double goal=std::lerp(b.desired,adjacent,smooth*.65);
        // Preserve strong local peaks even if surrounded by suppressed noise.
        goal=std::max(goal,b.desired*b.desired);
        b.gain+=(goal-b.gain)*(goal>b.gain?open:close);
        // Blending before synthesis gives dry and wet identical frame delay.
        double applied=std::lerp(1.,b.gain,wet);
        f.left[i]*=applied; f.right[i]*=applied;
        after+=applied*applied*b.power*((i==0 || i==count-1)?1:2);
    }
    double gr=total>1.e-12?10*std::log10(total/std::max(after,1.e-24)):0.;
    attenuation+=float(coefficient(.08)*(gr-attenuation));
}
}
