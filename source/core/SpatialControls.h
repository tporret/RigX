#pragma once
#include "BuiltInNodes.h"

namespace rigx {
struct SpatialControl {
    BuiltInType type;
    const char *block, *id, *label, *unit;
    float low, high, initial;
    bool coarse() const { return type==BuiltInType::transpose && low==-24; }
    bool toggle() const { return !*unit; }
    bool selector() const { return choices!=nullptr; }
    const char* choices=nullptr;
    juce::StringArray options() const {
        return selector()?juce::StringArray::fromTokens(choices,"|",""):juce::StringArray{};
    }
    float normal() const { return (initial-low)/(high-low); }
    float value(float n,bool wide) const {
        if(wide && type==BuiltInType::microPitchDelay && unit[0]=='c') return 24*n-12;
        return low+n*(high-low);
    }
    juce::String text(float n,bool wide) const {
        if(coarse()) return juce::String(juce::roundToInt(value(n,false)))+" st";
        if(selector()) return options()[juce::roundToInt(n*high)];
        if(toggle()) return n>=.5f?"On":"Off";
        return juce::String(value(n,wide),2)+" "+(wide && type==BuiltInType::microPitchDelay && unit[0]=='c'?"st":unit);
    }
};
inline constexpr SpatialControl spatialControls[]{
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "mix", "Mix", "%", 0.f, 100.f, 35.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "pre_delay", "Pre-Delay", "ms", 0.f, 250.f, 24.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "decay", "Decay", "s", 0.5f, 60.f, 8.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "freeze", "Freeze", "", 0.f, 1.f, 0.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "mod_rate", "Mod Rate", "Hz", 0.05f, 5.f, 0.3f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "mod_depth", "Mod Depth", "%", 0.f, 100.f, 30.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "diffusion", "Diffusion", "%", 0.f, 100.f, 78.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "damping", "Damping", "Hz", 1000.f, 18000.f, 8500.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "hpf", "HPF", "Hz", 20.f, 1000.f, 90.f },
    { BuiltInType::ambientFdnVerb, "ambientFdnVerb", "gravity", "Gravity", "x", 0.2f, 2.f, 1.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "mix", "Mix", "%", 0.f, 100.f, 40.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "pitch_a", "Pitch A", "ct", -50.f, 50.f, -9.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "pitch_b", "Pitch B", "ct", -50.f, 50.f, 9.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "semitones", "Semitones", "", 0.f, 1.f, 0.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "delay_a", "Delay A", "ms", 1.f, 1000.f, 12.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "delay_b", "Delay B", "ms", 1.f, 1000.f, 21.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "feedback", "Feedback", "%", 0.f, 95.f, 12.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "cross_feed", "Cross-Feed", "%", 0.f, 100.f, 0.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "tone", "Tone", "Hz", 1000.f, 18000.f, 12000.f },
    { BuiltInType::microPitchDelay, "microPitchDelay", "width", "Width", "%", 0.f, 100.f, 100.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "mix", "Mix", "%", 0.f, 100.f, 38.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "grain_size", "Grain Size", "ms", 80.f, 1000.f, 300.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "pitch_a", "Pitch A", "st", -12.f, 24.f, 12.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "pitch_b", "Pitch B", "st", -12.f, 24.f, 7.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "feedback", "Feedback", "%", 0.f, 90.f, 38.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "stereo_spread", "Stereo Spread", "%", 0.f, 100.f, 90.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "diffusion", "Diffusion", "%", 0.f, 100.f, 22.f },
    { BuiltInType::crystalsReverseDelay, "crystalsReverseDelay", "lpf", "LPF", "Hz", 1000.f, 18000.f, 10000.f },
    { BuiltInType::ceiling, "ceiling", "input", "Input", "dB", -12.f, 24.f, 0.f },
    { BuiltInType::ceiling, "ceiling", "ceiling", "Ceiling", "dBTP", -24.f, 0.f, -1.f },
    { BuiltInType::ceiling, "ceiling", "release", "Release", "ms", 10.f, 1500.f, 120.f },
    { BuiltInType::flux, "flux", "mode", "Mode", " ", 0.f, 3.f, 0.f, "Low-pass|High-pass|Band-pass|Notch" },
    { BuiltInType::flux, "flux", "cutoff", "Cutoff", "Hz", 30.f, 16000.f, 650.f },
    { BuiltInType::flux, "flux", "resonance", "Resonance", "Q", 0.5f, 12.f, 2.f },
    { BuiltInType::flux, "flux", "drive_type", "Drive Type", " ", 0.f, 2.f, 0.f, "Tanh|Tape|Tube" },
    { BuiltInType::flux, "flux", "drive", "Drive", "dB", 0.f, 30.f, 3.f },
    { BuiltInType::flux, "flux", "envelope", "Envelope", "oct", -6.f, 6.f, 3.f },
    { BuiltInType::flux, "flux", "attack", "Attack", "ms", 0.5f, 200.f, 8.f },
    { BuiltInType::flux, "flux", "release", "Release", "ms", 5.f, 1500.f, 180.f },
    { BuiltInType::flux, "flux", "rate", "Rate", "Hz", 0.05f, 20.f, 0.7f },
    { BuiltInType::flux, "flux", "depth", "Depth", "oct", 0.f, 4.f, 0.f },
    { BuiltInType::flux, "flux", "expression", "Expression", "oct", -4.f, 4.f, 0.f },
    { BuiltInType::flux, "flux", "mix", "Mix", "%", 0.f, 100.f, 100.f },
    { BuiltInType::nebula, "nebula", "mix", "Mix", "%", 0.f, 100.f, 50.f },
    { BuiltInType::nebula, "nebula", "grain_size", "Grain Size", "ms", 20.f, 1000.f, 240.f },
    { BuiltInType::nebula, "nebula", "density", "Density", "voices", 1.f, 16.f, 5.f },
    { BuiltInType::nebula, "nebula", "pitch", "Pitch", "st", -24.f, 24.f, 0.f },
    { BuiltInType::nebula, "nebula", "jitter", "Jitter", "st", 0.f, 24.f, 5.f },
    { BuiltInType::nebula, "nebula", "direction", "Direction", " ", 0.f, 2.f, 2.f, "Forward|Reverse|Random" },
    { BuiltInType::nebula, "nebula", "position", "Position", "ms", 0.f, 1000.f, 150.f },
    { BuiltInType::nebula, "nebula", "spray", "Spray", "ms", 0.f, 1000.f, 180.f },
    { BuiltInType::nebula, "nebula", "pan_spread", "Pan Spread", "%", 0.f, 100.f, 75.f },
    { BuiltInType::nebula, "nebula", "window", "Window", " ", 0.f, 2.f, 0.f, "Hann|Tukey|Perc" },
    { BuiltInType::nebula, "nebula", "feedback", "Feedback", "%", 0.f, 85.f, 15.f },
    { BuiltInType::nebula, "nebula", "freeze", "Freeze", "", 0.f, 1.f, 0.f },
    { BuiltInType::transpose, "transpose", "coarse", "Coarse", "st", -24.f, 24.f, 0.f },
    { BuiltInType::transpose, "transpose", "fine", "Fine", "cents", -100.f, 100.f, 0.f },
    { BuiltInType::transpose, "transpose", "formants", "Formants", "", 0.f, 1.f, 0.f },
    { BuiltInType::transpose, "transpose", "mix", "Mix", "%", 0.f, 100.f, 100.f },
    { BuiltInType::ethereal, "ethereal", "freeze", "Freeze", "", 0.f, 1.f, 0.f },
    { BuiltInType::ethereal, "ethereal", "smear", "Smear", "%", 0.f, 100.f, 55.f },
    { BuiltInType::ethereal, "ethereal", "shift", "Spectral Shift", "st", -12.f, 12.f, 0.f },
    { BuiltInType::ethereal, "ethereal", "low_cut", "Low Cut", "Hz", 20.f, 2000.f, 90.f },
    { BuiltInType::ethereal, "ethereal", "high_cut", "High Cut", "Hz", 2000.f, 20000.f, 11000.f },
    { BuiltInType::ethereal, "ethereal", "mix", "Mix", "%", 0.f, 100.f, 50.f },
    { BuiltInType::ethereal, "ethereal", "output", "Output Level", "dB", -60.f, 12.f, 0.f },
    { BuiltInType::silence, "silence", "learn", "Learn", "", 0.f, 1.f, 0.f },
    { BuiltInType::silence, "silence", "reduction", "Reduction", "dB", 0.f, 36.f, 18.f },
    { BuiltInType::silence, "silence", "sensitivity", "Sensitivity", "dB", -12.f, 12.f, 3.f },
    { BuiltInType::silence, "silence", "smoothing", "Smoothing", "%", 0.f, 100.f, 55.f },
    { BuiltInType::silence, "silence", "mix", "Mix", "%", 0.f, 100.f, 100.f },
    { BuiltInType::silence, "silence", "mode", "Mode", " ", 0.f, 1.f, 0.f, "Adaptive|Learned Profile" },
};
inline constexpr auto spatialCount=std::size(spatialControls);
inline bool isSpatial(BuiltInType type) {
    return type>=BuiltInType::ambientFdnVerb && type<=BuiltInType::silence;
}
struct SpatialState {
    // Latency is fixed at node construction. Only the message thread changes quality.
    bool detail=false;
    std::atomic<bool> held{false}, momentary{false};
    std::atomic<int> noiseStatus{0};
    std::atomic<float> noiseDb{-120}, suppressionDb{0};
    std::atomic<float> reduction{0};
    std::atomic<float> params[spatialCount];
    SpatialState() {
        for(size_t i=0;i<spatialCount;++i) params[i]=spatialControls[i].normal();
    }
    bool wide() const noexcept { return params[13].load()>=.5f; }
    void set(size_t i,float v) noexcept {
        if(spatialControls[i].coarse()) v=std::round(v*48.f)/48.f;
        if(spatialControls[i].selector() && std::isfinite(v)) v=std::round(v*spatialControls[i].high)/spatialControls[i].high;
        if(std::isfinite(v))
            params[i]=spatialControls[i].toggle()?float(v>=.5f):std::clamp(v,0.f,1.f);
    }
};
}
