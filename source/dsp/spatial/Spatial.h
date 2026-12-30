#pragma once
#include "../Undertow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace spatial {
class Ring {
    float* data = nullptr;
    int size = 0, head = 0;
public:
    Ring() = default;
    Ring(const Ring&) = delete;
    Ring& operator=(const Ring&) = delete;
    ~Ring() { delete[] data; }
    void prepare(float samples) {
        const int n = int(samples)+8;
        auto* next = new float[n]{};
        delete[] data;
        data = next; size = n; head = 0;
    }
    void reset() noexcept { std::fill_n(data,size,0.f); head = 0; }
    void push(float x) noexcept {
        data[head] = std::abs(x)<1.e-24f ? 0.f : x;
        if (++head == size) head = 0;
    }
    float read(float age) const noexcept {
        int i = head-int(age);
        if (i<0) i+=size;
        return std::lerp(data[i],data[i ? i-1 : size-1],age-int(age));
    }
};

struct Filter {
    float z = 0;
    float tick(float x,float a) noexcept {
        z += a*(x-z);
        if (std::abs(z)<1.e-24f) z=0;
        return z;
    }
};

struct Processor {
    static constexpr int getLatencySamples() noexcept { return 0; }
protected:
    float sr=0, slew=0;
    bool fresh=true;
    void setup(double rate) {
        sr=float(rate);
        slew=1-std::exp(-100.f/sr);
    }
    float pole(float hz) const noexcept { return 1-std::exp(-6.2831853f*hz/sr); }
};

class AmbientFdnVerb : public Processor {
public:
    rigx::Undertow duck;
private:
    std::array<Ring,8> line;
    Ring pre[2], diffuser[2][3];
    Filter low[8], bass[8];
    float gain[8]{}, size=1, depth=0, mix=0, predelay=0;
    double phase=0;
public:
    struct Params {
        float mix=35, preDelay=24, decay=8, freeze=0, rate=.3f, depth=30,
              diffusion=78, lpf=8500, hpf=90, size=1;
    };
    void prepare(double,int);
    void reset() noexcept;
    void process(std::span<float>,std::span<float>,Params,bool bypass=false) noexcept;
};

class MicroPitchDelay : public Processor {
    struct Voice {
        Ring line;
        Filter tone;
        double phase=0;
        float ratio=1, delay=0, next=0, fade=1;
    } voices[2];
    float mix=0, feedback=0, width=1, cross=0;
public:
    struct Params {
        float mix=40, pitchA=-9, pitchB=9, wide=0, delayA=12, delayB=21,
              feedback=12, cross=0, lpf=12000, width=100;
    };
    void prepare(double,int);
    void reset() noexcept;
    void process(std::span<float>,std::span<float>,Params,bool bypass=false) noexcept;
};

class CrystalsReverseDelay : public Processor {
public:
    rigx::Undertow duck;
private:
    struct Grain { double age=1, step=1; };
    struct Channel {
        Ring line, smear;
        Filter tone;
        Grain grains[2];
    } channels[2];
    double phase=0;
    float mix=0, feedback=0, spread=1, diffusion=0;
public:
    struct Params {
        float mix=38, grain=300, pitchA=12, pitchB=7, feedback=38, spread=90,
              diffusion=22, lpf=10000;
    };
    void prepare(double,int);
    void reset() noexcept;
    void process(std::span<float>,std::span<float>,Params,bool bypass=false) noexcept;
};
}
