#pragma once
#include "../core/RigSerializer.h"

namespace rigx {
// Patches specify changes from the pedal defaults, in displayed units.
// Selector values use their zero-based index (Dimension uses 0..1).
struct PedalPreset {
    const char* name;
    std::vector<std::pair<juce::String,float>> changes;
};
inline std::vector<PedalPreset> pedalPresets(BuiltInType type)
{
    using T=BuiltInType;
    switch(type) {
        case T::gate: return {{"Fast chugs",{{"Threshold",-46.f},{"Hold",12.f},{"Release",40.f}}},
                              {"Long decay",{{"Threshold",-67.f},{"Release",320.f}}}};
        case T::squeeze: return {{"Even picking",{{"Ratio",2.f},{"Attack",18.f},{"Mix",.7f}}},
                                 {"Country snap",{{"Ratio",6.f},{"Attack",25.f},{"Release",85.f},{"Makeup",3.f}}}};
        case T::halo: return {
            {"Brown Tide",{{"mode",2.f},{"rate",3.2f},{"depth",78.f},{"cross",520.f}}},
            {"Midnight Swirl",{{"mode",3.f},{"rate",1.4f},{"depth",92.f}}}};
        case T::powerAmp: return {
            {"6L6 clean",{{"drive",0.f},{"nfb",65.f},{"sag",18.f}}},
            {"EL34 crunch",{{"tube",0.f},{"drive",15.f},{"nfb",25.f},{"sag",60.f}}}};
        case T::timber: return {
            {"Stage piezo",{{"profile",0.f},{"quack",78.f},{"boom",65.f},{"squeak",48.f},{"distance",12.f},{"width",10.f}}},
            {"Fingerstyle close",{{"profile",1.f},{"body",60.f},{"mic",72.f},{"distance",15.f},{"squeak",68.f},{"air",32.f}}},
            {"Nylon room",{{"profile",5.f},{"body",58.f},{"quack",20.f},{"mic",43.f},{"distance",62.f},{"width",56.f}}},
            {"Open twelve",{{"profile",6.f},{"body",45.f},{"air",42.f},{"boom",48.f},{"distance",40.f},{"width",82.f}}}};
        case T::ember: return {
            {"Bass furnace",{{"low_split",130.f},{"high_split",1800.f},{"mid_drive",23.f},{"mid_mix",90.f},{"mid_comp",32.f},{"high_tone",-32.f},{"mix",100.f}}},
            {"Forged rhythm",{{"low_mode",3.f},{"low_drive",3.f},{"low_mix",18.f},{"mid_mode",1.f},{"mid_drive",15.f},{"high_mode",2.f},{"high_tone",-48.f},{"high_mix",80.f},{"mix",72.f}}},
            {"Reel warmth",{{"low_mode",1.f},{"low_drive",6.f},{"mid_drive",8.f},{"high_comp",24.f},{"high_tone",-35.f},{"mix",55.f}}},
            {"Copper fuzz",{{"mid_mode",3.f},{"mid_drive",24.f},{"high_mode",4.f},{"high_drive",22.f},{"quality_os",1.f},{"mix",60.f}}}};
        case T::sculpt: return {
            {"Palm mute control",{{"hp",55.f},{"b1_dyn",1.f},{"b1_q",1.3f},{"b1_threshold",-26.f},{"b1_range",7.f},{"b1_attack",3.f}}},
            {"Cabinet cleanup",{{"hp",65.f},{"b2_gain",-2.f},{"b2_dyn",1.f},{"b2_threshold",-34.f},{"b3_gain",-1.5f},{"auto",1.f}}},
            {"Soften the pick",{{"b5_dyn",1.f},{"b5_threshold",-36.f},{"b5_attack",1.f},{"b5_release",65.f},{"b5_range",6.f}}},
            {"Smooth high gain",{{"b6_dyn",1.f},{"b6_threshold",-38.f},{"b7_dyn",1.f},{"b7_threshold",-42.f},{"lp",10500.f}}}};
        case T::twin: return {{"Locked riffs",{{"mode",1.f},{"tightness",85.f},{"detune",3.f}}},
                              {"Four takes",{{"mode",3.f},{"variation",65.f},{"tone",-18.f}}}};
        case T::bigSqueeze: return {{"Low string grip",{{"low_split",135.f},{"low_ratio",6.f},{"low_release",75.f}}},
                                   {"Clean balance",{{"low_ratio",2.f},{"mid_ratio",2.f},{"high_ratio",1.5f},{"mix",70.f}}},
                                   {"Quiet detail",{{"low_range",3.f},{"mid_upward",1.f},{"mid_ratio",2.f},
                                                    {"mid_threshold",-24.f},{"mid_range",4.f},{"mix",80.f}}},
                                   {"Bounded chugs",{{"low_range",6.f},{"low_ratio",6.f},{"low_split",175.f},
                                                      {"mid_range",2.f},{"high_ratio",1.f}}}};
        case T::lift: return {{"Bright boost",{{"Level",4.f},{"Tilt",2.f}}},{"Warm push",{{"Level",8.f},{"Tilt",-2.f}}}};
        case T::verdant: case T::yellowDrive: return {{"Tight front end",{{"Drive",.08f},{"Tone",.63f},{"Level",-4.f}}},
                                                      {"Round lead",{{"Drive",.72f},{"Tone",.38f},{"Level",-11.f}}}};
        case T::riot: return {{"Crunch",{{"Gain",.22f},{"Tone",.55f}}},{"Dark lead",{{"Gain",.69f},{"Tone",.32f}}}};
        case T::velvet: return {{"Sputter",{{"Fuzz",.81f},{"Bias",.12f},{"Sag",.73f}}},
                                {"Smooth fuzz",{{"Fuzz",.6f},{"Tone",.35f},{"Sag",.16f}}}};
        case T::chainsaw: return {{"Serrated",{{"Dist",.72f},{"Low",4.f},{"High/Color",13.f}}},
                                  {"Low growl",{{"Dist",.35f},{"Low",9.f},{"High/Color",3.f}}}};
        case T::contour: return {{"Cut mud",{{"Mid 1 Freq",280.f},{"Mid 1 Gain",-3.f},{"Mid 1 Q",1.3f}}},
                                 {"Pick presence",{{"Mid 2 Freq",2400.f},{"Mid 2 Gain",2.f},{"High Gain",-1.f}}}};
        case T::blueChorus: return {{"Slow stereo",{{"Mode",1.f},{"Rate",.32f},{"Depth",.63f}}},
                                    {"Fast shimmer",{{"Rate",2.4f},{"Depth",.22f},{"Mix",.34f}}}};
        case T::dimension: return {{"Subtle width",{{"Mode",1.f/3},{"Mix",.25f}}},
                                   {"Full spread",{{"Mode",1.f},{"Mix",.7f}}}};
        case T::jetFlange: return {{"Slow jet",{{"Rate",.16f},{"Depth",.78f},{"Resonance",.6f}}},
                                   {"Hollow sweep",{{"Manual",2.f},{"Resonance",-.55f}}}};
        case T::warmPhase: return {{"Rolling",{{"Rate",.28f},{"Depth",.75f}}},
                                   {"Fast swirl",{{"Rate",2.1f},{"Resonance",.55f}}}};
        case T::bucketDelay: return {{"Undertow lead",{{"Repeat Rate",260.f},{"Intensity",.55f},{"Echo",.44f},{"duck_amount",14.f},{"duck_recovery",260.f}}},
                                      {"Slapback",{{"Repeat Rate",95.f},{"Intensity",.14f},{"Echo",.23f}}},
                                     {"Dub repeats",{{"Repeat Rate",275.f},{"Intensity",.62f},{"Echo",.42f}}}};
        case T::ambientFdnVerb: return {{"Undertow hall",{{"decay",14.f},{"mix",46.f},{"duck_amount",12.f},{"duck_recovery",490.f}}},
                                      {"Small room",{{"decay",1.2f},{"mix",18.f},{"pre_delay",8.f}}},
                                       {"Long hall",{{"decay",12.f},{"mix",43.f},{"pre_delay",42.f}}}};
        case T::microPitchDelay: return {{"Close double",{{"delay_a",8.f},{"delay_b",17.f},{"mix",23.f}}},
                                        {"Wide echoes",{{"delay_a",220.f},{"delay_b",330.f},{"feedback",36.f}}}};
        case T::crystalsReverseDelay: return {{"Undertow reverse",{{"grain_size",460.f},{"feedback",41.f},{"mix",48.f},{"duck_amount",11.f},{"duck_recovery",330.f}}},
                                      {"Glass",{{"grain_size",180.f},{"feedback",25.f}}},
                                             {"Low tide",{{"pitch_a",-12.f},{"pitch_b",0.f},{"grain_size",620.f}}}};
        case T::ceiling: return {{"Peak guard",{{"ceiling",-2.f},{"release",70.f}}},
                                 {"Gentle lift",{{"input",3.f},{"release",220.f}}}};
        case T::flux: return {{"Slow filter",{{"cutoff",850.f},{"depth",1.7f},{"rate",.24f}}},
                              {"Funk sweep",{{"mode",2.f},{"resonance",4.f},{"envelope",4.f}}}};
        case T::nebula: return {{"Octave rain",{{"pitch",12.f},{"density",9.f},{"mix",33.f}}},
                                {"Low cloud",{{"pitch",-12.f},{"grain_size",520.f},{"mix",43.f}}}};
        case T::transpose: return {{"Whole step down",{{"coarse",-2.f}}},{"Capo three",{{"coarse",3.f}}}};
        case T::ethereal: return {{"Undertow shimmer",{{"shift",12.f},{"smear",80.f},{"mix",41.f},{"duck_amount",15.f},{"duck_recovery",680.f}}},
                                      {"Octave mist",{{"shift",12.f},{"smear",72.f},{"mix",34.f}}},
                                  {"Dark veil",{{"shift",-5.f},{"high_cut",4800.f},{"smear",85.f}}}};
        case T::silence: return {{"Light cleanup",{{"reduction",8.f},{"smoothing",67.f}}},
                                 {"Noisy stage",{{"reduction",24.f},{"sensitivity",5.f}}}};
        case T::patina: return {{"Worn cassette",{{"texture",1.f},{"wear",68.f},{"flutter",42.f},{"mix",75.f}}},
                                {"Reverse pulse",{{"motion",4.f},{"space",2.f},{"texture",0.f},{"send",53.f}}}};
        case T::fracture: return {{"Undertow bloom",{{"mode",5.f},{"mix",53.f},{"duck_amount",10.f},{"duck_recovery",620.f}}},
                                      {"Glass triplets",{{"mode",7.f},{"sync",1.f},{"division",4.f},{"scatter",3.f}}},
                                  {"Orbit down",{{"mode",4.f},{"pitch",-12.f},{"width",96.f}}}};
        case T::namPedal: return {{"Bright push",{{"Drive",3.f},{"High",2.f},{"Level",-2.f}}},
                                  {"Parallel drive",{{"Drive",6.f},{"Mix",.45f},{"Level",-3.f}}}};
        case T::irReverb: return {{"Undertow space",{{"Pre-delay",30.f},{"Mix",.42f},{"duck_amount",12.f},{"duck_recovery",420.f}}},
                                      {"Close room",{{"Pre-delay",8.f},{"Decay",.5f},{"Mix",.18f}}},
                                  {"Distant hall",{{"Pre-delay",45.f},{"Mix",.38f},{"Low cut",160.f}}}};
        case T::dualIR: return {{"Cab A focus",{{"Blend",.2f},{"Post HP",75.f}}},
                                {"Cab B focus",{{"Blend",.8f},{"Post LP",8500.f}}}};
        case T::nam: case T::aidax: return {{"Warm",{{"Low",1.f},{"High",-2.f}}},
                                           {"Bright",{{"Low",-1.f},{"High",2.f}}}};
        default: return {};
    }
}
}
