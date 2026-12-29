#pragma once
#include "BuiltInNodes.h"
#include "../dsp/FractureDisplay.h"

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
    { BuiltInType::patina, "patina", "character", "Character", " ", 0.f, 5.f, 2.f, "Off|Drive|Sweeten|Fuzz|Resonance|Swell" },
    { BuiltInType::patina, "patina", "gain", "Gain", "%", 0.f, 100.f, 32.f },
    { BuiltInType::patina, "patina", "tone", "Tone", "%", 0.f, 100.f, 62.f },
    { BuiltInType::patina, "patina", "blend", "Blend", "%", 0.f, 100.f, 65.f },
    { BuiltInType::patina, "patina", "motion", "Motion", " ", 0.f, 5.f, 2.f, "Off|Vibrato|Chorus|Phaser|Tremolo|Pitch" },
    { BuiltInType::patina, "patina", "rate", "Rate", "%", 0.f, 100.f, 22.f },
    { BuiltInType::patina, "patina", "depth", "Depth", "%", 0.f, 100.f, 24.f },
    { BuiltInType::patina, "patina", "width", "Width", "%", 0.f, 100.f, 70.f },
    { BuiltInType::patina, "patina", "space", "Space", " ", 0.f, 5.f, 1.f, "Off|Delay|Reverse|Reverb|Shimmer|Diffusion" },
    { BuiltInType::patina, "patina", "time", "Time", "%", 0.f, 100.f, 45.f },
    { BuiltInType::patina, "patina", "decay", "Decay", "%", 0.f, 100.f, 40.f },
    { BuiltInType::patina, "patina", "send", "Send", "%", 0.f, 100.f, 25.f },
    { BuiltInType::patina, "patina", "texture", "Texture", " ", 0.f, 5.f, 1.f, "Off|Cassette|Vinyl|Bitcrush|Glitch|Broken Tape" },
    { BuiltInType::patina, "patina", "wear", "Wear", "%", 0.f, 100.f, 30.f },
    { BuiltInType::patina, "patina", "flutter", "Flutter", "%", 0.f, 100.f, 25.f },
    { BuiltInType::patina, "patina", "amount", "Amount", "%", 0.f, 100.f, 55.f },
    { BuiltInType::patina, "patina", "order", "Order", " ", 0.f, 23.f, 0.f, "C M S T|C M T S|C S M T|C S T M|C T M S|C T S M|M C S T|M C T S|M S C T|M S T C|M T C S|M T S C|S C M T|S C T M|S M C T|S M T C|S T C M|S T M C|T C M S|T C S M|T M C S|T M S C|T S C M|T S M C" },
    { BuiltInType::patina, "patina", "drift", "Drift", "%", 0.f, 100.f, 20.f },
    { BuiltInType::patina, "patina", "age", "Age", "%", 0.f, 100.f, 30.f },
    { BuiltInType::patina, "patina", "mix", "Mix", "%", 0.f, 100.f, 80.f },
    { BuiltInType::patina, "patina", "tempo", "Tempo", "BPM", 40.f, 240.f, 120.f },
    { BuiltInType::patina, "patina", "sync", "Sync", " ", 0.f, 2.f, 0.f, "Free|Clock|Host" },
    { BuiltInType::patina, "patina", "tap", "Tap", "", 0.f, 1.f, 0.f },
    { BuiltInType::patina, "patina", "gesture", "Gesture", " ", 0.f, 2.f, 0.f, "Off|Record|Play" },
    { BuiltInType::patina, "patina", "capture", "Capture", "", 0.f, 1.f, 0.f },
    { BuiltInType::fracture, "fracture", "mode", "Mode", " ", 0.f, 10.f, 1.f, "Mosaic|Cloud|Cascade|Shards|Orbit|Bloom|Fracture|Arp|Reverse|Dust|Freeze" },
    { BuiltInType::fracture, "fracture", "size", "Size", "ms", 30.f, 1200.f, 260.f },
    { BuiltInType::fracture, "fracture", "density", "Density", "Hz", 1.f, 32.f, 9.f },
    { BuiltInType::fracture, "fracture", "position", "Position", "ms", 0.f, 32000.f, 350.f },
    { BuiltInType::fracture, "fracture", "scatter", "Scatter", "%", 0.f, 100.f, 22.f },
    { BuiltInType::fracture, "fracture", "pitch", "Pitch", "st", -24.f, 24.f, 0.f },
    { BuiltInType::fracture, "fracture", "width", "Width", "%", 0.f, 100.f, 76.f },
    { BuiltInType::fracture, "fracture", "wobble", "Wobble", "%", 0.f, 100.f, 18.f },
    { BuiltInType::fracture, "fracture", "feedback", "Feedback", "%", 0.f, 85.f, 24.f },
    { BuiltInType::fracture, "fracture", "filter", "Filter", "Hz", 100.f, 18000.f, 8500.f },
    { BuiltInType::fracture, "fracture", "reverb", "Reverb", "%", 0.f, 100.f, 28.f },
    { BuiltInType::fracture, "fracture", "mix", "Mix", "%", 0.f, 100.f, 55.f },
    { BuiltInType::fracture, "fracture", "hold", "Hold", "", 0.f, 1.f, 0.f },
    { BuiltInType::fracture, "fracture", "reverse", "Reverse", "", 0.f, 1.f, 0.f },
    { BuiltInType::fracture, "fracture", "bloom", "Bloom", "", 0.f, 1.f, 0.f },
    { BuiltInType::fracture, "fracture", "sync", "Sync", " ", 0.f, 2.f, 0.f, "Free|Clock|Host" },
    { BuiltInType::fracture, "fracture", "tempo", "Tempo", "BPM", 40.f, 240.f, 120.f },
    { BuiltInType::fracture, "fracture", "division", "Division", " ", 0.f, 4.f, 2.f, "1/4|1/8|1/16|1/32|1/8 triplet" },
    { BuiltInType::fracture, "fracture", "phrase", "Phrase", " ", 0.f, 4.f, 0.f, "Stop|Record|Play|Overdub|Clear" },
    { BuiltInType::fracture, "fracture", "level", "Level", "%", 0.f, 100.f, 85.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_split", "Bass split", "Hz", 60.0f, 500.0f, 160.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_split", "Treble split", "Hz", 800.0f, 8000.0f, 2400.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_threshold", "Low Threshold", "dB", -60.0f, 0.0f, -22.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_ratio", "Low Ratio", ":1", 1.0f, 20.0f, 4.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_attack", "Low Attack", "ms", 0.2f, 100.0f, 4.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_release", "Low Release", "ms", 15.0f, 800.0f, 105.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_makeup", "Low Makeup", "dB", -12.0f, 12.0f, 0.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_threshold", "Mid Threshold", "dB", -60.0f, 0.0f, -16.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_ratio", "Mid Ratio", ":1", 1.0f, 20.0f, 1.6f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_attack", "Mid Attack", "ms", 0.2f, 100.0f, 18.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_release", "Mid Release", "ms", 15.0f, 800.0f, 150.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_makeup", "Mid Makeup", "dB", -12.0f, 12.0f, 0.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_threshold", "High Threshold", "dB", -60.0f, 0.0f, -12.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_ratio", "High Ratio", ":1", 1.0f, 20.0f, 1.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_attack", "High Attack", "ms", 0.2f, 100.0f, 28.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_release", "High Release", "ms", 15.0f, 800.0f, 100.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_makeup", "High Makeup", "dB", -12.0f, 12.0f, 0.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mix", "Mix", "%", 0.0f, 100.0f, 100.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "output", "Output", "dB", -24.0f, 12.0f, 0.0f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_range", "Low Range", "dB", 0.f, 60.f, 60.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_upward", "Low Upward", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_solo", "Low Solo", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "low_bypass", "Low Bypass", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_range", "Mid Range", "dB", 0.f, 60.f, 60.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_upward", "Mid Upward", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_solo", "Mid Solo", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "mid_bypass", "Mid Bypass", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_range", "High Range", "dB", 0.f, 60.f, 60.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_upward", "High Upward", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_solo", "High Solo", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "high_bypass", "High Bypass", "", 0.f, 1.f, 0.f },
    { BuiltInType::bigSqueeze, "bigSqueeze", "delta", "Delta", "", 0.f, 1.f, 0.f },
};
inline constexpr auto spatialCount=std::size(spatialControls);
inline constexpr size_t bigSqueezeStart=117;
// Keep the original 19 automation parameters in their 0.5.0 host positions.
inline constexpr size_t squeezeExtras=bigSqueezeStart+19;
inline constexpr size_t squeezeDelta=squeezeExtras+12;
static_assert(spatialControls[squeezeDelta].type==BuiltInType::bigSqueeze);
inline bool isSpatial(BuiltInType type) {
    return (type>=BuiltInType::ambientFdnVerb && type<=BuiltInType::silence) || type==BuiltInType::patina || type==BuiltInType::fracture || type==BuiltInType::bigSqueeze;
}
struct SpatialState {
    // Latency is fixed at node construction. Only the message thread changes quality.
    bool detail=false;
    FractureDisplay fracture;
    std::atomic<float> bandReduction[3]{};
    std::atomic<float> hostBpm{0};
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
