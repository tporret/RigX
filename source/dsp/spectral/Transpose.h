#pragma once
#include "StereoSTFT.h"
#include <vector>

namespace rigx::spectral {
class Transpose {
public:
    enum class Quality { Live, Detail };
    struct Params {
        float semitones=0, cents=0, formants=0, mix=100;
    };
    explicit Transpose(Quality q=Quality::Live)
        : stft(q==Quality::Live?1024:2048,4) {}
    void prepare(double sampleRate,int maxBlockSize);
    void reset() noexcept;
    int getLatencySamples() const noexcept { return stft.getLatencySamples(); }
    void process(std::span<float>,std::span<float>,Params) noexcept;
private:
    struct SmoothedValue {
        double current=0,step=0,target=0;
        int remaining=0;
        void set(double value,int length) noexcept;
        double advance(int samples) noexcept;
    };
    struct Channel {
        std::vector<Frame::Bin> previous,output;
        std::vector<float> delay,dry;
    };
    StereoSTFT stft;
    Channel channels[2];
    std::vector<double> power,prefix,rotation;
    std::vector<int> peaks;
    SmoothedValue pitch,blend,preserve;
    int cursor=0,block=0,ramp=0;
    bool fresh=true;
    void shift(Frame&) noexcept;
};
}
