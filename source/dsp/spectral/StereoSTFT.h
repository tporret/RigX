#pragma once
#include <array>
#include <complex>
#include <cstdint>
#include <memory>
#include <span>
#include <type_traits>

namespace rigx::spectral {

enum class Window { Hann, BlackmanHarris };

struct Frame {
    using Bin = std::complex<double>;
    std::span<Bin> left, right;
    double sampleRate;
    int fftSize, hopSize;
    double frequency(int k) const noexcept { return k * sampleRate / fftSize; }
};

class StereoSTFT {
public:
    explicit StereoSTFT(int fftSize = 1024, int overlap = 4, Window window = Window::Hann);
    void prepare(double sampleRate, int maxBlockSize);
    void reset() noexcept;
    int getLatencySamples() const noexcept { return n; }
    int getHopSize() const noexcept { return hop; }

    // The callback is borrowed for this call only. No std::function or copies.
    template<class F>
    void process(std::span<float> left, std::span<float> right, F&& edit,
                 bool bypass = false) noexcept {
        static_assert(std::is_nothrow_invocable_v<F&,Frame&>);
        auto invoke = [&](Frame& frame) noexcept { edit(frame); };
        run(left,right,bypass,&invoke,[](void* ctx,Frame& frame) noexcept {
            (*static_cast<decltype(invoke)*>(ctx))(frame);
        });
    }
    void process(std::span<float> left, std::span<float> right, bool bypass = false) noexcept {
        run(left,right,bypass,nullptr,nullptr);
    }
private:
    using Bin = Frame::Bin;
    using Edit = void (*)(void*,Frame&) noexcept;
    void run(std::span<float>,std::span<float>,bool,void*,Edit) noexcept;
    void transform(Bin*,bool) const noexcept;
    void render(void*,Edit) noexcept;
    struct Channel {
        std::unique_ptr<float[]> input;
        std::unique_ptr<double[]> output;
        std::unique_ptr<Bin[]> bins;
    };
    std::array<Channel,2> channels;
    std::unique_ptr<Bin[]> roots;
    std::unique_ptr<std::uint16_t[]> reverse;
    std::unique_ptr<double[]> analysis,synthesis;
    const int n,hop;
    const Window window;
    double rate=0;
    int head=0, valid=0, untilFrame=0, fadeLength=0, wet=0;
    bool sleeping=false;
};

}
