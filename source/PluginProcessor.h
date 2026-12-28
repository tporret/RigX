#pragma once

#include "core/GraphEngine.h"
#include "core/Tuner.h"
#include <juce_audio_utils/juce_audio_utils.h>

class RigXAudioProcessor final : public juce::AudioProcessor, private juce::AudioProcessorListener,
                                 private juce::AsyncUpdater
{
public:
    RigXAudioProcessor();
    ~RigXAudioProcessor() override;
    void prepareToPlay(double sampleRate, int maximumBlockSize) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    const juce::String getName() const override { return "RigX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return graph.tailSeconds(); }
    int getNumPrograms() override { return 128; }
    int getCurrentProgram() override { return program.load(); }
    std::atomic<int> program{0};
    void setCurrentProgram(int p) override { if(p>=0 && p<128) { program=p; graph.midiLearn.hostProgram=p; } }
    const juce::String getProgramName(int p) override { return "MIDI PC "+juce::String(p); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bool hasEditor() const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;

    rigx::GraphEngine& getGraphEngine() noexcept { return graph; }
    rigx::Tuner tuner;
    std::atomic<float> cpu { 0 };
    std::atomic<bool> inputClip {}, outputClip {};
    juce::String recallNotice;

private:
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override;
    rigx::GraphEngine graph;
    void handleAsyncUpdate() override;
    void applyPending();
    void captureSession(juce::MemoryBlock&);
    std::atomic<bool> prepared {false};
    struct SaveRequest { juce::MemoryBlock data; juce::WaitableEvent ready; };
    std::vector<std::shared_ptr<SaveRequest>> requests;
    juce::CriticalSection stateLock;
    juce::MemoryBlock pendingState,lastState;
};
