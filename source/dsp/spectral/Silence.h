#pragma once
#include "StereoSTFT.h"
#include <vector>

namespace rigx::spectral {
class Silence {
public:
    struct Params {
        float learn=0, reduction=18, sensitivity=3, smoothing=55, mix=100, mode=0;
    };
    enum class Status { Adaptive, Learning, Profiled };
    void prepare(double sampleRate,int maxBlockSize);
    // Flush signal history on bypass, retaining the session calibration.
    void reset() noexcept;
    void process(std::span<float>,std::span<float>,Params) noexcept;
    int getLatencySamples() const noexcept { return stft.getLatencySamples(); }
    Status status() const noexcept { return current; }
    float noiseFloorDb() const noexcept { return noiseDb; }
    float suppressionDb() const noexcept { return attenuation; }
    bool hasProfile() const noexcept { return profiled; }

private:
    struct SmoothedValue {
        double value=0;
        double tick(double goal,double rate) noexcept {
            return value+=rate*(goal-value);
        }
    };
    struct Band {
        double adaptive=0, profile=0, capture=0;
        double power=0, average=0, desired=1, gain=1;
    };
    StereoSTFT stft{1024,4};
    std::vector<Band> bins;
    Params target;
    SmoothedValue reduction,sensitivity,smoothing,mix;
    double sampleRate=0, quietTime=0, captured=0;
    int warmup=0;
    bool profiled=false,tracking=false;
    Status current=Status::Adaptive;
    float noiseDb=-120,attenuation=0;
    void render(Frame&) noexcept;
};
}
