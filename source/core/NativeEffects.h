#pragma once

#include "SpatialControls.h"

namespace rigx
{
struct NativeEffect
{
    BuiltInType type;
    const char* name;
    const char* category;
    juce::uint32 colour;
};

inline constexpr NativeEffect nativeEffects[] {
    { BuiltInType::squeeze, "Squeeze", "Dynamics", 0xff345474 },
    { BuiltInType::lift, "Lift", "Drive", 0xff795521 },
    { BuiltInType::verdant, "Verdant", "Drive", 0xff196444 },
    { BuiltInType::riot, "Riot", "Drive", 0xff842e32 },
    { BuiltInType::velvet, "Velvet", "Drive", 0xff603977 },
    { BuiltInType::contour, "Contour", "EQ", 0xff305863 },
    { BuiltInType::yellowDrive, "Yellow Drive", "Drive", 0xffa77b05 },
    { BuiltInType::chainsaw, "Chainsaw", "Drive", 0xff242326 },
    { BuiltInType::blueChorus, "Blue Chorus", "Mod", 0xff246da1 },
    { BuiltInType::dimension, "Dimension", "Mod", 0xff725592 },
    { BuiltInType::jetFlange, "Jet Flange", "Mod", 0xff643880 },
    { BuiltInType::warmPhase, "Warm Phase", "Mod", 0xff28754b },
    { BuiltInType::bucketDelay, "Bucket Delay", "Delay", 0xff8c2c50 },
    { BuiltInType::ambientFdnVerb, "Ambient FDN Verb", "Reverb", 0xff6c86bd },
    { BuiltInType::microPitchDelay, "MicroPitch Delay", "Delay", 0xff6c86bd },
    { BuiltInType::crystalsReverseDelay, "Crystals Reverse Delay", "Delay", 0xff6c86bd },
    { BuiltInType::ceiling, "Ceiling", "Dynamics", 0xffb46436 },
    { BuiltInType::flux, "Flux", "Mod", 0xff238775 },
    { BuiltInType::nebula, "Nebula", "Delay", 0xff8455af },
    { BuiltInType::transpose, "Transpose", "Utility", 0xff276e94 },
    { BuiltInType::ethereal, "Ethereal", "Reverb", 0xff514687 },
    { BuiltInType::silence, "Silence", "Dynamics", 0xff305b61 },
    { BuiltInType::patina, "PATINA", "Mod", 0xffbb6335 },
    { BuiltInType::fracture, "FRACTURE", "Delay", 0xff397eb0 },
    { BuiltInType::bigSqueeze, "Big Squeeze", "Dynamics", 0xff256575 },
    { BuiltInType::twin, "TWIN", "Mod", 0xff137c72 },
    { BuiltInType::sculpt, "SCULPT", "EQ", 0xff326c95 },
    { BuiltInType::ember, "EMBER", "Drive", 0xffc95428 },
    { BuiltInType::timber, "TIMBER", "EQ", 0xffb67938 },
    { BuiltInType::powerAmp, "FORGE", "Amp", 0xffd58344 },
    { BuiltInType::halo, "HALO", "Mod", 0xff36b6ac }
};
// Graph-owned singleton, separate from the per-slot effect factory.
inline constexpr NativeEffect looperInfo { BuiltInType::looper, "Pre-Amp Looper", "Utility", 0xff28887d };

inline const NativeEffect* nativeEffect(BuiltInType type)
{
    if (type == BuiltInType::looper) return &looperInfo;
    for (const auto& effect : nativeEffects)
        if (effect.type == type)
            return &effect;
    return nullptr;
}

struct NativeSettings
{
    SpatialState spatial;
    struct Compressor
    {
        std::atomic<float> threshold { -20 }, ratio { 4 }, attack { 10 }, release { 180 }, makeup { 0 }, mix { 1 };
    } squeeze;
    struct Boost
    {
        std::atomic<float> level { 6 }, tilt { 0 };
    } lift;
    struct Dirt
    {
        std::atomic<float> drive { 0.45f }, tone { 0.5f }, level { -9 }, bias { 0.35f }, sag { 0.4f };
        std::atomic<bool> fourX { true };
    } verdant, riot, velvet, yellowDrive;
    struct Metal : Dirt
    {
        std::atomic<float> low { 8 }, colour { 10 };
    } chainsaw;
    Dirt& dirt(BuiltInType type)
    {
        if (type == BuiltInType::yellowDrive) return yellowDrive;
        if (type == BuiltInType::chainsaw) return chainsaw;
        return type == BuiltInType::verdant ? verdant : type == BuiltInType::riot ? riot : velvet;
    }
    struct Eq
    {
        struct Band
        {
            std::atomic<float> hz, gain { 0 }, q { 1 };
            std::atomic<bool> cut { false };
        };
        Band bands[4] { { 100.f }, { 400.f }, { 2000.f }, { 8000.f } };
        std::atomic<float> output { 0 };
    } contour;
    struct Modulation
    {
        std::atomic<float> rate { 0.6f }, depth { 0.5f }, resonance { 0.3f };
    };
    struct Chorus : Modulation
    {
        std::atomic<float> mix { 0.45f };
        std::atomic<bool> stereo { false };
    } blueChorus;
    struct Dimension
    {
        std::atomic<int> mode { 1 };
        std::atomic<float> mix { 0.4f };
    } dimension;
    struct Flange : Modulation
    {
        std::atomic<float> manual { 4 };
    } jetFlange;
    Modulation warmPhase;
    struct Delay
    {
        std::atomic<float> time { 0.5f }, feedback { 0.45f }, mix { 0.35f };
        std::atomic<bool> extended { false };
        float milliseconds() const { return 20 + time * (extended ? 580.f : 280.f); }
    } bucketDelay;
};

std::unique_ptr<SlotProcess> makeNativeEffect(BuiltInType, NativeSettings&);
}
