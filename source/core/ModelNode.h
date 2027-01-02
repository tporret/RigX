#pragma once

#include "BuiltInNodes.h"
#include "Capture.h"

namespace rigx
{
enum class InputReference { metadata, manual, off, legacy };
enum class OutputReference { raw, calibrated, normalized };
enum class CaptureRoute { sum, left, right, dual };

struct ModelSettings
{
    juce::String profileId; // Message thread only. Numeric calibration is authoritative.
    std::atomic<float> inputDb { 0 }, outputDb { 0 }, interfaceDbu { 12 }, captureDbu { 12 };
    std::atomic<InputReference> inputRef{InputReference::metadata};
    std::atomic<OutputReference> outputRef{OutputReference::raw};
    std::atomic<float> manualDbu{12}, outputDbu{0}, loudnessDb{0};
    std::atomic<bool> hasInput{false}, hasOutput{false}, hasLoudness{false};
    std::atomic<CaptureRoute> route { CaptureRoute::sum };
    std::atomic<bool> dcBlock{false};
    std::atomic<float> foundryPeak{0};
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
    void render(Capture&, int, int, int) noexcept;
    InputReference inputRef{};
    OutputReference outputRef{};
    float interfaceDb=12, manualDb=12;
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
    juce::SmoothedValue<float> leftWeight, stereoMix;
    bool initialRoute=true, rightRunning=false;
    float low = 0, rightLow=0, coefficient = 0;
    double dcCoefficient=0;
    bool dcEnabled=false;
    double sampleRate = 0;
};
}
