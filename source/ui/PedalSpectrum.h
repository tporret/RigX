#pragma once
#include "../core/GraphEngine.h"

namespace rigx {
struct PedalSpectrum {
    using Bars=std::array<float,48>;
    static constexpr int count=PedalMonitor::size, order=12, size=1<<order;
    static_assert(size>=count);
    juce::dsp::FFT fft{order};
    std::array<float,2*size> work{};
    std::array<float,count> window{};

    PedalSpectrum() {
        for(int i=0;i<count;++i)
            window[i]=.5f-.5f*std::cos(juce::MathConstants<float>::twoPi*i/count);
    }

    // Include both interpolated edges, even when a narrow band contains no FFT centre.
    Bars measure(const PedalMonitor& monitor) {
        Bars result{};
        for(const auto& channel:monitor.samples) {
            for(int i=0;i<count;++i) work[i]=channel[i]*window[i];
            std::fill(work.begin()+count,work.begin()+size,0.f);
            fft.performFrequencyOnlyForwardTransform(work.data(),true);
            auto sample=[&](double x) {
                const int j=std::min(int(x),size/2-1);
                return std::lerp(work[j],work[j+1],float(x-j));
            };
            double lo=40.*size/monitor.rate;
            for(size_t b=0;b<result.size() && lo<size/2;++b) {
                const double hi=std::min(double(size/2),40.*size/monitor.rate*std::pow(500.,double(b+1)/result.size()));
                float peak=std::max(sample(lo),sample(hi));
                for(int j=int(lo)+1;j<hi;++j) peak=std::max(peak,work[j]);
                const float db=juce::Decibels::gainToDecibels(peak*(4.f/count),-72.f);
                result[b]=std::max(result[b],std::min(1.f,1+db/72));
                lo=hi;
            }
        }
        return result;
    }
};
}
