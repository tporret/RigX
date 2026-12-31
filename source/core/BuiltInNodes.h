#pragma once
#include "../dsp/Undertow.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "RoutingPlan.h"

namespace rigx
{
enum class BuiltInType { empty, gate, dualIR, splitter, mixer, nam, aidax, hosted,
                         squeeze, lift, verdant, riot, velvet, contour, yellowDrive, chainsaw,
                         blueChorus, dimension, jetFlange, warmPhase, bucketDelay, looper, ambientFdnVerb, microPitchDelay, crystalsReverseDelay, ceiling, flux, nebula, transpose, ethereal, silence, namPedal, irReverb, patina, fracture, bigSqueeze, twin, sculpt, ember, timber, powerAmp };
enum class SplitMode { simple, crossover, leftRight };

struct GateSettings
{
    mutable std::atomic<float> reductionDb {0};
    std::atomic<float> thresholdDb { -55 }, attackMs { 1 }, holdMs { 30 }, releaseMs { 80 };
    std::atomic<bool> inputTap { false }, stereoLink { true }, rms { false };
};

struct CabinetSettings
{
    std::atomic<bool> captureIncludesCab { false };
    std::atomic<float> blend { 0.5f };
    std::atomic<bool> invertA { false }, invertB { false };
    std::atomic<float> preHP { 0 }, preLP { 0 }, postHP { 0 }, postLP { 0 };
};

struct SplitSettings
{
    std::atomic<bool> enabled { true };
    std::atomic<SplitMode> mode { SplitMode::simple };
    std::atomic<float> frequencyHz { 1000 };
};

struct PathSettings
{
    std::atomic<float> level { 1 }, pan { 0 }, blend { 0.5f };
    std::atomic<bool> invert { false }, mono { false };
};

struct RoutingSettings
{
    SplitSettings split;
    std::array<PathSettings, RoutingPlan::maxPaths> paths;
    std::atomic<bool> mixerEnabled { true };
};

struct SlotProcess
{
    virtual ~SlotProcess() = default;
    virtual int latencySamples() const noexcept { return 0; }
    virtual double tailSeconds() const noexcept { return 0; }
    virtual void resetTail() noexcept {}
    virtual void prepare(double sampleRate, int maximumBlockSize) = 0;
    virtual void release() {}
    virtual void process(juce::AudioBuffer<float>&) noexcept = 0;
};

class GateNode final : public SlotProcess
{
public:
    GateNode(const GateSettings& settings, const juce::AudioBuffer<float>& tap)
        : controls(settings), input(tap) {}
    void prepare(double, int) override;
    void process(juce::AudioBuffer<float>&) noexcept override;

private:
    const GateSettings& controls;
    const juce::AudioBuffer<float>& input;
    struct Channel { float power = 0, gain = 0; int remaining = 0; };
    std::array<Channel, 2> channels {};
    float samplesPerMs = 0, detector = 0;
};

class IRLoaderNode final : public SlotProcess
{
public:
    explicit IRLoaderNode(const CabinetSettings& settings) : controls(settings) {}
    juce::Result load(const juce::File& a, const juce::File& b);
    void prepare(double, int) override;
    void process(juce::AudioBuffer<float>&) noexcept override;

private:
    friend class IRReverbNode;
    struct Filter
    {
        void prepare(double, float);
        void apply(juce::AudioBuffer<float>&, float, bool) noexcept;
        float coefficient(float) const;
        float scale = 0;
        juce::SmoothedValue<float> pole, mix;
        float state[2] {};
    };
    const CabinetSettings& controls;
    juce::dsp::Convolution ir[2];
    juce::AudioBuffer<float> scratch, dry;
    juce::SmoothedValue<float> blend, polarityA, polarityB, cabinetMix;
    Filter preHP, preLP, postHP, postLP;
};

struct ReverbIRSettings
{
    std::atomic<float> input{0},level{0},mix{0.25f},delay{0},decay{1},lowCut{80},highCut{12000};
};

struct SpatialState;
class IRReverbNode final : public SlotProcess
{
public:
    explicit IRReverbNode(const ReverbIRSettings& s,const SpatialState* p=nullptr) : controls(s),spatial(p) {}
    juce::Result load(const juce::File&);
    void prepare(double,int) override;
    void process(juce::AudioBuffer<float>&) noexcept override;
    double tailSeconds() const noexcept override { return duration+0.25; }
    void resetTail() noexcept override;
private:
    using Engine=juce::dsp::Convolution;
    const ReverbIRSettings& controls;
    const SpatialState* spatial;
    Undertow duck;
    static constexpr int partition=512;
    juce::dsp::ConvolutionMessageQueue queue;
    Engine lanes[4]{{Engine::NonUniform{partition},queue},{Engine::NonUniform{partition},queue},
                    {Engine::NonUniform{partition},queue},{Engine::NonUniform{partition},queue}};
    IRLoaderNode::Filter hp,lp;
    juce::AudioBuffer<float> dry,early,ring;
    juce::SmoothedValue<float> input,output,mix,delay,decay;
    double duration=0;
    float samplesPerMs=0;
    int cursor=0;
};

class BuiltInNode : public juce::AudioProcessor
{
public:
    BuiltInNode(const juce::String& name, const BusesProperties& buses);
    static BusesProperties routingBuses(int inputs, int outputs);

    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    const juce::String getName() const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

private:
    juce::String nodeName;
};

class SplitterNode final : public BuiltInNode
{
public:
    SplitterNode(const RoutingSettings&, int);
    void prepareToPlay(double, int) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
private:
    const RoutingSettings& settings;
    const int width;
    std::array<juce::SmoothedValue<float>, RoutingPlan::maxPaths> mono;
    juce::dsp::LinkwitzRileyFilter<float> filter;
    juce::SmoothedValue<float> cutoff, crossover;
    float maxHz = 0;
};

class MixerNode final : public BuiltInNode
{
public:
    MixerNode(const RoutingSettings&, int);
    void prepareToPlay(double, int) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
private:
    void updateGains();
    const RoutingSettings& settings;
    const int width;
    std::array<juce::SmoothedValue<float>, RoutingPlan::maxPaths * 2> gains;
    std::array<juce::SmoothedValue<float>, RoutingPlan::maxPaths> mono;
};
}
