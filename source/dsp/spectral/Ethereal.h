#pragma once
#include "../Undertow.h"
#include "StereoSTFT.h"
#include <vector>

namespace rigx::spectral {
class Ethereal {
public:
    Undertow duck;
    struct Params {
        float freeze=0, smear=55, shift=0, lowCut=90, highCut=11000, mix=50, output=0;
    };
    void prepare(double sampleRate,int maxBlockSize);
    void reset() noexcept;
    static constexpr int getLatencySamples() noexcept { return 2048; }
    bool holding() const noexcept { return captured; }
    void process(std::span<float>,std::span<float>,Params) noexcept;

private:
    using Bin=Frame::Bin;
    struct SmoothedValue {
        double value=0;
        double tick(double target,double amount) noexcept {
            value+=amount*(target-value);
            return value;
        }
    };
    struct Voice {
        Bin left{},right{};
        double frequency=0,rotation=0;
    };
    struct Band {
        Voice live,held;
        Bin prevL{},prevR{};
        int peak=0;
        double drift=0;
    };
    StereoSTFT stft{2048,4};
    std::vector<Band> bands;
    std::vector<Bin> sumL,sumR;
    std::vector<float> delay[2],dry[2];
    SmoothedValue blur,pitch,low,high,mix,gain;
    Params target;
    int cursor=0,block=0,frames=0;
    double slew=0,fade=0;
    bool captured=false,fresh=true;
    std::uint32_t random=47;
    void render(Frame&) noexcept;
};
}
