#pragma once

#include "BuiltInNodes.h"
#include "Capture.h"

namespace rigx
{
struct ModelSettings
{
    juce::String profileId; // Message thread only. Numeric calibration is authoritative.
    std::atomic<float> inputDb { 0 }, outputDb { 0 }, interfaceDbu { 12 }, captureDbu { 12 };
    std::atomic<bool> gateEnabled { false };
    std::atomic<float> pedalMix{1},drive{0},level{0},bass{0},treble{0};
    std::atomic<float> lowDb { 0 }, highDb { 0 };
};

class ModelNode final : public SlotProcess
{
public:
    ModelNode(ModelSettings&, const GateSettings&, const juce::AudioBuffer<float>&, int latencySamples, bool pedalMode=false);
    int latencySamples() const noexcept override { return delay.getNumSamples(); }
    ~ModelNode() override;
    void prepare(double, int) override;
    void process(juce::AudioBuffer<float>&) noexcept override;
    void publish(std::unique_ptr<Capture>);
    void collect();

private:
    void render(Capture&, float*, int) noexcept;
    ModelSettings& controls;
    GateNode gate;
    const bool pedal;
    juce::SmoothedValue<float> blend;
    std::atomic<Capture*> pending {}, retired {};
    Capture* active = nullptr;
    Capture* incoming = nullptr;
    juce::AudioBuffer<float> scratch;
    juce::AudioBuffer<float> delay;
    int cursor = 0;
    juce::SmoothedValue<float> inputGain, outputGain, lowGain, highGain, fade;
    float low = 0, coefficient = 0;
    double sampleRate = 0;
};
}
