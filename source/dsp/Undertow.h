#pragma once
#include <algorithm>
#include <cmath>

namespace rigx {
// Stereo-linked detector for wet returns only. The sidechain never feeds the audio path.
class Undertow {
    float rate=48000,low[2]{},pole=0,peak=0,fall=0,amount=0,threshold=1;
    float sensitivity=1,attack=0,recovery=0;
    double gain=1;
public:
    void prepare(double sr) noexcept {
        rate=float(sr);
        fall=std::exp(-1.f/(.035f*rate));
        reset();
    }
    void reset() noexcept { low[0]=low[1]=peak=0; gain=1; }
    void configure(float db,float trigger,float ms,float release,float sense,float hz) noexcept {
        if(amount==0 && db>0) { peak=0; low[0]=low[1]=0; }
        amount=1-std::pow(10.f,-db/20);
        threshold=std::pow(10.f,trigger/20);
        sensitivity=std::pow(10.f,sense/20);
        attack=-std::expm1(-1000.f/(rate*ms));
        recovery=-std::expm1(-1000.f/(rate*(db==0?5.f:release)));
        if(hz==0) low[0]=low[1]=0;
        pole=-std::expm1(-6.2831853f*hz/rate);
    }
    float tick(float left,float right) noexcept {
        if(amount==0 && gain==1) return 1;
        low[0]+=pole*(left-low[0]); low[1]+=pole*(right-low[1]);
        const float level=std::max(std::abs(left-low[0]),std::abs(right-low[1]));
        peak=std::max(level,peak*fall);
        // Sensitivity sets how quickly the full depth is reached above threshold.
        float drive=std::clamp((peak/threshold-1)*sensitivity*.5f,0.f,1.f);
        float target=1-amount*drive*drive*(3-2*drive);
        gain+=(target-gain)*(target<gain?attack:recovery);
        if(target==1 && gain>.9999f) gain=1;
        return float(gain);
    }
};
}
