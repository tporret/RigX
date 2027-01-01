#pragma once
#include <algorithm>
#include <cmath>

namespace rigx::halo {
// Reduced 6G3 pair, common grid AC in units of U. See docs/dsp/halo/BIAS.md.
struct BiasTremolo {
    static constexpr double U=1.5*.035/.0036;
    double grid=0, k=0;
    float head=1, scale=1;
    struct Drive { float first=0,second=0; } channels[2]{};
    float cutoff=0;
    float audio(int channel,float x,float depth) noexcept {
        // Smooth only the grid drive used to estimate gain. Direct audio
        // remains undelayed and DC probes retain the original transfer.
        auto& state=channels[channel];
        auto low=[&](float input,float& z) {
            const float d=(input-z)*cutoff;
            const float y=z+d;
            z=std::abs(y+d)>1.e-25f ? y+d : 0.f;
            return y;
        };
        const float drive=low(low(x,state.first),state.second);
        return x*gain(drive,depth);
    }

    void prepare(double sr) noexcept {
        channels[0]=channels[1]={};
        const double g=std::tan(3.141592653589793*std::min(6100./sr,.4));
        cutoff=float(g/(1+g));
        grid=0;
        head=scale=1;
        k=-std::expm1(-1/(sr*220000*100e-9));
    }
    void tick(float wave,float depth) noexcept {
        grid+=k*(wave*depth-grid);
        if(std::abs(grid)<1e-25) grid=0;
        head=std::max(0.f,1.f+float(grid));
        // Keep the maximum small-signal gain at unity, including depth releases.
        scale=1/std::sqrt(std::max(head,1.f+depth));
    }
    // Differential plate current divided by the idle small-signal response.
    // Factor the difference of cubes to retain precision on decaying notes.
    static float response(float h,float drive) noexcept {
        float a=h+drive, b=h-drive;
        float p=std::sqrt(a);
        if(b<=0) return drive>0 ? a*p/(3*drive) : 0;
        float q=std::sqrt(b);
        return (2.f/3.f)*(a+p*q+b)/(p+q);
    }
    float process(float x,float depth) const noexcept {
        return x*gain(x,depth);
    }
    float gain(float x,float depth) const noexcept {
        if(depth==0 && grid==0) return 1;
        const float d=std::min(9.f,std::abs(x)*6.f*depth);
        return std::min(1.f,scale*response(head,d/float(U)));
    }
};
}
