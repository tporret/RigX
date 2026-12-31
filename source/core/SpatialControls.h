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
    bool logHz() const { return type==BuiltInType::sculpt && unit[0]=='H'; }
    float normalize(float x,bool wide) const {
        if(logHz()) return std::log(std::clamp(x,low,high)/low)/std::log(high/low);
        return (x-value(0,wide))/(value(1,wide)-value(0,wide));
    }
    float normal() const { return normalize(initial,false); }
    float value(float n,bool wide) const {
        if(wide && type==BuiltInType::microPitchDelay && unit[0]=='c') return 24*n-12;
        if(logHz()) return low*std::pow(high/low,n);
        return low+n*(high-low);
    }
    juce::String text(float n,bool wide) const {
        if(type==BuiltInType::silence && low==-90 && n==0) return "Off";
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
    { BuiltInType::twin, "twin", "mode", "Mode", " ", 0.f, 4.f, 0.f, "Studio|Metal|Loose|Quad|Acoustic" },
    { BuiltInType::twin, "twin", "tightness", "Tightness", "%", 0.f, 100.f, 60.f },
    { BuiltInType::twin, "twin", "variation", "Variation", "%", 0.f, 100.f, 40.f },
    { BuiltInType::twin, "twin", "detune", "Detune", "ct", 0.f, 20.f, 5.f },
    { BuiltInType::twin, "twin", "attack", "Attack", "%", 0.f, 100.f, 35.f },
    { BuiltInType::twin, "twin", "width", "Width", "%", 0.f, 100.f, 100.f },
    { BuiltInType::twin, "twin", "tone", "Tone", "%", -100.f, 100.f, -10.f },
    { BuiltInType::twin, "twin", "mix", "Mix", "%", 0.f, 100.f, 50.f },
#define SCULPT_BAND(N,F) \
    { BuiltInType::sculpt,"sculpt","b" #N "_freq",#N " Frequency","Hz",40,20000,F }, \
    { BuiltInType::sculpt,"sculpt","b" #N "_gain",#N " Gain","dB",-15,15,0 }, \
    { BuiltInType::sculpt,"sculpt","b" #N "_q",#N " Q"," ",.3f,16,2 }, \
    { BuiltInType::sculpt,"sculpt","b" #N "_dyn",#N " Dynamic","",0,1,0 }, \
    { BuiltInType::sculpt,"sculpt","b" #N "_threshold",#N " Threshold","dB",-72,0,-30 }, \
    { BuiltInType::sculpt,"sculpt","b" #N "_range",#N " Range","dB",0,18,5 }, \
    { BuiltInType::sculpt,"sculpt","b" #N "_attack",#N " Attack","ms",.2f,100,8 }, \
    { BuiltInType::sculpt,"sculpt","b" #N "_release",#N " Release","ms",10,800,130 },
    SCULPT_BAND(1,90)
    SCULPT_BAND(2,240)
    SCULPT_BAND(3,650)
    SCULPT_BAND(4,1400)
    SCULPT_BAND(5,3000)
    SCULPT_BAND(6,5000)
    SCULPT_BAND(7,8500)
    SCULPT_BAND(8,14000)
#undef SCULPT_BAND
    { BuiltInType::sculpt,"sculpt","hp","High pass","Hz",20,1000,20 },
    { BuiltInType::sculpt,"sculpt","lp","Low pass","Hz",1500,20000,20000 },
    { BuiltInType::sculpt,"sculpt","auto","Auto gain","",0,1,0 },
    { BuiltInType::sculpt,"sculpt","solo","Solo"," ",0,8,0,"Off|Band 1|Band 2|Band 3|Band 4|Band 5|Band 6|Band 7|Band 8" },
    { BuiltInType::ember,"ember","low_split","Bass split","Hz",60,500,160 },
    { BuiltInType::ember,"ember","high_split","Treble split","Hz",800,8000,2400 },
    { BuiltInType::ember,"ember","quality_os","Oversampling"," ",0,1,0,"2x|4x" },
    { BuiltInType::ember,"ember","match","Auto match","",0,1,1 },
    { BuiltInType::ember,"ember","mix","Global mix","%",0,100,80 },
#define EMBER_BAND(ID,N,MODES,D,M) \
    { BuiltInType::ember,"ember",ID "_mode",N " Circuit"," ",0,4,0,MODES }, \
    { BuiltInType::ember,"ember",ID "_drive",N " Drive","dB",0,36,D }, \
    { BuiltInType::ember,"ember",ID "_tone",N " Tone","%",-100,100,0 }, \
    { BuiltInType::ember,"ember",ID "_level",N " Level","dB",-24,12,0 }, \
    { BuiltInType::ember,"ember",ID "_mix",N " Mix","%",0,100,M }, \
    { BuiltInType::ember,"ember",ID "_comp",N " Comp","%",0,100,0 }, \
    { BuiltInType::ember,"ember",ID "_solo",N " Solo","",0,1,0 }, \
    { BuiltInType::ember,"ember",ID "_bypass",N " Bypass","",0,1,0 },
    EMBER_BAND("low","Low","Clean|Tape|Tube|Transformer|Hard clip",0,100)
    EMBER_BAND("mid","Mid","Tube|British drive|Germanium|Fuzz|Silicon",12,70)
    EMBER_BAND("high","High","Tape|Exciter|Soft clip|Clean|Foldback",6,45)
#undef EMBER_BAND
    { BuiltInType::silence,"silence","gate_floor","Gate","dB",-90,-30,-90 },
    { BuiltInType::silence,"silence","pick","Pick","%",0,100,80 },
    { BuiltInType::silence,"silence","sustain","Sustain","%",0,100,65 },
    { BuiltInType::silence,"silence","delta","Delta","",0,1,0 },
#define UNDERTOW(T) \
    {BuiltInType::T,#T,"duck_amount","Duck","dB",0,36,0}, \
    {BuiltInType::T,#T,"duck_threshold","Threshold","dB",-72,0,-34}, \
    {BuiltInType::T,#T,"duck_attack","Attack","ms",.5f,150,8}, \
    {BuiltInType::T,#T,"duck_recovery","Recovery","ms",30,2500,350}, \
    {BuiltInType::T,#T,"duck_sensitivity","Sensitivity","dB",-18,18,0}, \
    {BuiltInType::T,#T,"duck_filter","Sidechain HP","Hz",0,1500,100},
    UNDERTOW(ambientFdnVerb)
    UNDERTOW(ethereal)
    UNDERTOW(bucketDelay)
    UNDERTOW(crystalsReverseDelay)
    UNDERTOW(fracture)
    UNDERTOW(irReverb)
#undef UNDERTOW
    {BuiltInType::timber,"timber","profile","Profile"," ",0,6,2,"Dreadnought|Concert|Grand Auditorium|Jumbo|Parlour|Classical nylon|Twelve-string"},
    {BuiltInType::timber,"timber","body","Body","%",0,100,50},
    {BuiltInType::timber,"timber","quack","De-Quack","%",0,100,45},
    {BuiltInType::timber,"timber","squeak","Squeak","%",0,100,40},
    {BuiltInType::timber,"timber","air","Air","%",0,100,22},
    {BuiltInType::timber,"timber","boom","Boom","%",0,100,35},
    {BuiltInType::timber,"timber","mic","Mic Blend","%",0,100,55},
    {BuiltInType::timber,"timber","distance","Distance","%",0,100,28},
    {BuiltInType::timber,"timber","width","Width","%",0,100,40},
    {BuiltInType::powerAmp,"powerAmp","tube","Tube"," ",0,3,1,"EL34|6L6|EL84|KT88"},
    {BuiltInType::powerAmp,"powerAmp","wiring","Wiring"," ",0,1,0,"Pentode|Triode"},
    {BuiltInType::powerAmp,"powerAmp","split","Inverter"," ",0,1,0,"Long-tailed pair|Cathodyne"},
    {BuiltInType::powerAmp,"powerAmp","drive","Drive","dB",-12,30,6},
    {BuiltInType::powerAmp,"powerAmp","bias","Bias","%",0,100,50},
    {BuiltInType::powerAmp,"powerAmp","sag","Sag","%",0,100,35},
    {BuiltInType::powerAmp,"powerAmp","nfb","NFB","%",0,100,45},
    {BuiltInType::powerAmp,"powerAmp","presence","Presence","%",0,100,40},
    {BuiltInType::powerAmp,"powerAmp","depth","Depth","%",0,100,35},
    {BuiltInType::powerAmp,"powerAmp","load","Load"," ",0,1,0,"Reactive|Flat"},
    {BuiltInType::powerAmp,"powerAmp","output","Output","dB",-24,12,-3},
    {BuiltInType::halo,"halo","mode","Effect"," ",0,4,0,"Optical Tremolo|Bias Tremolo|Harmonic Tremolo|Uni-Vibe|Auto-Pan"},
    {BuiltInType::halo,"halo","vibe","Vibe Mode"," ",0,1,0,"Chorus|Vibrato"},
    {BuiltInType::halo,"halo","cross","Crossover","Hz",150,1500,650},
    {BuiltInType::halo,"halo","pan","Pan Law"," ",0,1,0,"Mono-safe|Power"},
    {BuiltInType::halo,"halo","rate","Rate","Hz",0.1f,15,4},
    {BuiltInType::halo,"halo","wave","Wave"," ",0,4,0,"Sine|Triangle|Ramp up|Ramp down|Soft square"},
    {BuiltInType::halo,"halo","clock","Clock"," ",0,2,0,"Free|Tap|Host"},
    {BuiltInType::halo,"halo","division","Division"," ",0,8,0,"1/4|1/8|1/8T|1/8D|1/16|1/2|1/1|1/4T|1/4D"},
    {BuiltInType::halo,"halo","tap","Tap","",0,1,0},
    {BuiltInType::halo,"halo","depth","Depth","%",0,100,65},
    {BuiltInType::halo,"halo","mix","Mix","%",0,100,100},
    {BuiltInType::halo,"halo","target","Target"," ",0,3,0,"Off|Rate|Depth|Mix"},
    {BuiltInType::halo,"halo","expression","Expression","%",0,100,0},
    {BuiltInType::halo,"halo","heel","Heel","%",0,100,0},
    {BuiltInType::halo,"halo","toe","Toe","%",0,100,100},
};
inline constexpr size_t haloStart=std::size(spatialControls)-15;
inline constexpr size_t powerAmpStart=haloStart-11;
inline constexpr size_t timberStart=powerAmpStart-9;
static_assert(spatialControls[timberStart].type==BuiltInType::timber);
inline constexpr size_t undertowStart=timberStart-36;
static_assert(spatialControls[undertowStart].type==BuiltInType::ambientFdnVerb);
inline constexpr size_t duckIndex(BuiltInType type) {
    for(size_t j=undertowStart;j<timberStart;j+=6)
        if(spatialControls[j].type==type) return j;
    return std::size(spatialControls);
}
inline constexpr size_t hushStart=undertowStart-4;
static_assert(spatialControls[hushStart].type==BuiltInType::silence);
inline constexpr size_t emberStart=hushStart-29;
static_assert(spatialControls[emberStart].type==BuiltInType::ember);
inline constexpr size_t sculptStart=emberStart-68;
static_assert(spatialControls[sculptStart].type==BuiltInType::sculpt);
inline constexpr size_t twinStart=sculptStart-8;
static_assert(spatialControls[twinStart].type==BuiltInType::twin);
inline constexpr auto spatialCount=std::size(spatialControls);
inline constexpr size_t bigSqueezeStart=117;
// Keep the original 19 automation parameters in their 0.5.0 host positions.
inline constexpr size_t squeezeExtras=bigSqueezeStart+19;
inline constexpr size_t squeezeDelta=squeezeExtras+12;
static_assert(spatialControls[squeezeDelta].type==BuiltInType::bigSqueeze);
inline bool isSpatial(BuiltInType type) {
    return (type>=BuiltInType::ambientFdnVerb && type<=BuiltInType::silence) || type==BuiltInType::patina || type==BuiltInType::fracture || type==BuiltInType::bigSqueeze || type==BuiltInType::twin || type==BuiltInType::sculpt || type==BuiltInType::ember || type==BuiltInType::timber || type==BuiltInType::powerAmp || type==BuiltInType::halo;
}
struct SpatialState {
    // Latency is fixed at node construction. Only the message thread changes quality.
    bool detail=false, hush=false;
    FractureDisplay fracture;
    std::atomic<float> sculptCut[8]{}, sculptTrim{0};
    std::atomic<int> audition{0};
    std::atomic<float> bandReduction[3]{};
    double hostPpq=0; // Audio thread only, advanced per graph chunk.
    bool hasPpq=false;
    std::atomic<float> hostBpm{0};
    std::atomic<bool> held{false}, momentary{false};
    std::atomic<int> noiseStatus{0};
    std::atomic<float> noiseDb{-120}, suppressionDb{0};
    std::atomic<float> reduction{0};
    std::atomic<float> params[spatialCount];
    SpatialState() {
        for(size_t i=0;i<spatialCount;++i) params[i]=spatialControls[i].normal();
    }
    template<BuiltInType Type> void configure(Undertow& duck) const noexcept {
        constexpr auto start=duckIndex(Type);
        static_assert(start+6<=spatialCount);
        auto v=[&](size_t i){return spatialControls[start+i].value(params[start+i].load(),false);};
        duck.configure(v(0),v(1),v(2),v(3),v(4),v(5));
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
