#include <juce_audio_processors/juce_audio_processors.h>

class Probe final : public juce::AudioProcessor
{
public:
    Probe() : AudioProcessor(BusesProperties().withInput("In", juce::AudioChannelSet::stereo(), true)
                                              .withOutput("Out", juce::AudioChannelSet::stereo(), true))
    {
        addParameter(gain);
        setLatencySamples(7);
    }
    void prepareToPlay(double, int) override { delay.clear(); position = 0; }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) override
    {
        if (audio.getNumSamples() && audio.getSample(0, 0) == 0.8125f)
            inverted = true;
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& sample = audio.getWritePointer(ch)[i];
                sample *= inverted ? -gain->get() : gain->get();
                std::swap(sample, delay.getWritePointer(ch)[position]);
            }
            position = (position + 1) % 7;
        }
    }
    const juce::String getName() const override { return "RigXProbe"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { std::abort(); }
    void getStateInformation(juce::MemoryBlock& bytes) override
    {
        juce::MemoryOutputStream out(bytes, false);
        out.writeInt(inverted ? -1 : 0);
        out.writeFloat(gain->get());
    }
    void setStateInformation(const void* bytes, int n) override
    {
        if (n != 8)
            return;
        juce::MemoryInputStream in(bytes, 8, false);
        inverted = in.readInt() == -1;
        *gain = in.readFloat();
    }

private:
    std::atomic<bool> inverted {};
    juce::AudioParameterFloat* gain = new juce::AudioParameterFloat({"gain", 1}, "Gain", 0, 1, 1);
    juce::AudioBuffer<float> delay { 2, 7 };
    int position = 0;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Probe; }
