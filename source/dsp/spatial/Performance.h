#pragma once
#include "Spatial.h"

namespace spatial {
class Ceiling : public Processor {
    static constexpr int latency=128, taps=16, ramp=96;
    float fir[3][taps]{}, pipeline[2][256]{}, history[ramp]{};
    struct Peak { float value; std::uint32_t stamp; };
    Peak queue[256]{};
    std::uint32_t time=0, first=0, end=0;
    int cursor=0;
    double gainSum=ramp;
    float reduction=0, gain=1, input=1;
public:
    struct Params { float input=0, ceiling=-1, release=120; };
    static constexpr int getLatencySamples() noexcept { return latency; }
    float reductionDb() const noexcept { return reduction; }
    void prepare(double,int);
    void reset() noexcept;
    void process(std::span<float>,std::span<float>,Params,bool=false) noexcept;
};

class Flux : public Processor {
    struct Channel { float a=0,b=0; } channel[2];
    Filter env;
    float phase=0,cut=0,q=0,mix=0,drive=0,expression=0,amount=0,depth=0;
public:
    struct Params {
        float mode=0, cutoff=650, resonance=2, driveType=0, drive=3,
              envelope=3, attack=8, release=180, rate=.7f, depth=0, expression=0, mix=100;
    };
    void prepare(double rate,int) { setup(rate); reset(); }
    void reset() noexcept;
    void process(std::span<float>,std::span<float>,Params,bool=false) noexcept;
};

class Nebula : public Processor {
    struct Grain {
        float age=0,speed=0,pan=0;
        int length=0,pos=0,window=0;
    };
    Grain voices[16]{};
    Ring capture[2];
    std::uint32_t seed=42;
    float mix=0,feedback=0,previous[2]{},wait=0;
    bool frozen=false;
    float random() noexcept {
        seed=1664525u*seed+1013904223u;
        return float(seed>>8)/8388608.f-1;
    }
public:
    struct Params {
        float mix=50, grain=240, density=5, pitch=0, jitter=5, direction=2,
              position=150, spray=180, pan=75, window=0, feedback=15, freeze=0;
    };
    void prepare(double,int);
    void reset() noexcept;
    void process(std::span<float>,std::span<float>,Params,bool=false) noexcept;
};
}
