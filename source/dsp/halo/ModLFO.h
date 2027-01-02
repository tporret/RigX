#pragma once
#include <algorithm>
#include <cmath>

namespace rigx::halo {
constexpr double tau=6.283185307179586;
inline float clean(float x) noexcept {
    return std::isfinite(x) && std::abs(x)>1.e-25f ? x : 0.f;
}
struct ModLFO {
    double phase=0, elapsed=0, intervals[4]{}, tapped=2;
    int cursor=0, count=0;
    bool armed=false, lastTap=false, started=false;
    float v=0, q=0, slew=0;
    double sr=48000, clockHz=0;
    int shape=0;
    void prepare(double sampleRate) noexcept {
        *this=ModLFO{};
        sr=sampleRate;
        slew=float(-std::expm1(-1/(sr*.002)));
    }
    // One control update per audio chunk. Tap is a toggle, both edges count.
    void begin(int clock,int division,int waveform,bool tapValue,
               double bpm,double ppq,bool hasPosition) noexcept {
        constexpr double divisions[]={1,.5,1./3,.75,.25,2,4,2./3,1.5};
        const double beats=divisions[std::clamp(division,0,8)];
        shape=waveform;
        if(started && clock==1 && tapValue!=lastTap) tap();
        lastTap=tapValue;
        clockHz=0;
        if(clock==1) clockHz=tapped/beats;
        if(clock==2 && bpm>0 && bpm<=1000) {
            clockHz=bpm/(60*beats);
            if(hasPosition && std::isfinite(ppq/beats)) lock(ppq,beats);
        }
    }
    void tick(float rate) noexcept {
        // Both outputs sample the same phase before the accumulator advances.
        const float main=wave(shape), offset=wave(shape,.25);
        v=started?clean(v+slew*(main-v)):main;
        q=started?clean(q+slew*(offset-q)):offset;
        step((clockHz>0?clockHz:rate)/sr,1/sr);
        started=true;
    }
    void tap() noexcept {
        if(!armed || elapsed>2.001+1.e-10) count=cursor=0;
        else if(elapsed<.1-1.e-10) return;
        else {
            intervals[cursor]=elapsed;
            cursor=(cursor+1)%4;
            count=std::min(count+1,4);
            double sum=0;
            for(int i=0;i<count;++i) sum+=intervals[i];
            tapped=count/sum;
        }
        armed=true;
        elapsed=phase=0;
    }
    void lock(double ppq,double beats) noexcept {
        phase=ppq/beats-std::floor(ppq/beats);
    }
    void step(double inc,double dt) noexcept {
        phase+=inc;
        phase-=std::floor(phase);
        if(elapsed<3) elapsed+=dt;
    }
    float wave(int shape,double offset=0) const noexcept {
        double t=phase+offset;
        if(t>=1) t-=1;
        switch(shape) {
            case 1: return float(1-4*std::abs(t-.5));
            case 2: return float(2*t-1);
            case 3: return float(1-2*t);
            case 4: return float(std::tanh(3*std::sin(tau*t)));
            default:return float(std::sin(tau*t));
        }
    }
};
}
