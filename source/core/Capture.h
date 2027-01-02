#pragma once

#include <filesystem>
#include <memory>
#include <string>

namespace rigx
{
class Capture
{
public:
    virtual ~Capture() = default;
    virtual void render(float* input, float* output, int count) noexcept = 0;
    // FOUNDRY owns the second independent network and rate bridge as a pair.
    std::unique_ptr<Capture> right;
    std::string gearType;
    float inputLevelDbu = 12.0f, outputLevelDbu = 0, loudnessDb = 0;
    bool foundry=false;
    bool hasInput = false, hasOutput = false, hasLoudness = false;
    // Audio-thread state belongs to each network, including both sides of a swap.
    struct Level {
        // Avoid a larger final step from accumulated float rounding at high rates.
        double current=1, target=1, step=0;
        int remaining=-1;
        void set(float value, int samples) noexcept {
            if(remaining<0) { current=target=value; remaining=0; }
            else if(value!=target) { target=value; remaining=samples; step=(target-current)/float(samples); }
        }
        float next() noexcept {
            if(remaining>0) current=--remaining ? current+step : target;
            return float(current);
        }
    } pre, post, dcMix;
    // Independent integrator for every channel and every side of a model swap.
    double dcState=0;
    float removeDC(float x,double g) noexcept {
        const double v=(double(x)-dcState)*g;
        const double low=dcState+v;
        dcState=low+v;
        if(dcState>-1.e-30 && dcState<1.e-30) dcState=0;
        const float mix=dcMix.next();
        return mix==0 ? x : float(double(x)-mix*low);
    }
    double sampleRate = 0;
    int blockSize = 0;
    int latency = 0;
};

std::unique_ptr<Capture> loadCapture(const std::filesystem::path&, bool nam, double rate, int size, bool prepareRight=false);
}
