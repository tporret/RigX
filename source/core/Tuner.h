#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace rigx {
class Tuner {
public:
    struct Reading { double hz=0, cents=0; int midi=-1; };
    static constexpr int strings[4][6] {
        {40,45,50,55,59,64}, {38,45,50,55,59,64},
        {39,44,49,54,58,63}, {38,45,50,55,57,62}
    };
    // Editor preferences belong to this instance, independent of rig recall.
    int reference=440, tuning=0, selected=-1;
    std::atomic<bool> mute{false};
    void prepare(double sampleRate) noexcept;
    void capture(const float* left,const float* right,int samples) noexcept;
    void monitor(float* left,float* right,int samples) noexcept;

    void open(bool enable) noexcept;
    Reading poll() noexcept;
    Reading describe(double hz) const noexcept;

private:
    struct Sample { float left,right; double rate; unsigned generation; };
    static constexpr unsigned capacity=8192;
    std::unique_ptr<Sample[]> fifo=std::make_unique<Sample[]>(capacity);
    std::atomic<unsigned> written{0},read{0},generation{0};
    std::atomic<bool> active{false};
    // Audio thread only
    double rate=0;
    float a[2]{},b[2]{},filter=0,level=1,ramp=1;
    int divisor=1,counter=0;
    unsigned seen=0;
    // UI thread only
    static constexpr int size=1280;
    std::array<Sample,size> history{};
    int head=0,valid=0,missed=0;
    double lastHz=0,analysisRate=0;
    unsigned epoch=0;
    double estimate() const noexcept;
};
}
