#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace rigx {
// Preserve floating-point headroom and the other channel. Never clear a whole
// block for one invalid sample, or feed that sample into a recursive stage.
inline void silenceNonFinite(float* samples, int count) noexcept
{
    for (int i = 0; i < count; ++i)
        if (!std::isfinite(samples[i]))
            samples[i] = 0.f;
}

inline void silenceNonFinite(juce::AudioBuffer<float>& audio) noexcept
{
    if (audio.hasBeenCleared()) return;
    for (int ch = 0; ch < audio.getNumChannels(); ++ch)
        silenceNonFinite(audio.getWritePointer(ch), audio.getNumSamples());
}
}
