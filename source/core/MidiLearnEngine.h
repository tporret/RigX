#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace rigx
{
class GraphEngine;
class MidiLearnEngine final : private juce::Timer
{
public:
    struct Map
    {
        juce::String target;
        int type=0xb0, channel=1, number=0;
        bool invert=false, momentary=false;
    };
    static constexpr size_t limit=256;
    explicit MidiLearnEngine(GraphEngine&);
    ~MidiLearnEngine() override;
    static juce::String parameter(GraphEngine&,size_t,const juce::String&);
    const Map* find(const juce::String&) const;
    bool bind(Map);
    void remove(const juce::String&);
    void listen(bool on) { capture.store(on?1:0); }
    bool captured() const { return capture.load()>1; }
    bool commit(const juce::String&,bool omni);
    juce::var snapshot() const;
    static bool valid(const juce::var&);
    void restore(const juce::var&);
    void refresh();
    void prepare(double);
    bool beginBlock() noexcept;
    void process(juce::MidiBufferIterator&,juce::MidiBufferIterator,int,juce::AudioBuffer<float>&) noexcept;
    void timerCallback() override;
    std::atomic<bool> activity{false}, muted{false};
    std::atomic<int> hostProgram{-1};
    std::function<void()> onSnap;
    std::function<void(int)> onTuner;
    juce::var alternate;
    bool sideB=false;
    juce::Result swapSnapshot();
private:
    struct Table;
    GraphEngine& graph;
    std::vector<Map> maps;
    std::unique_ptr<Table[]> tables;
    int front=0, back=2;
    bool ramping=false;
    std::atomic<int> middle{1};
    std::atomic<unsigned> capture{0};
    std::atomic<int> snap{0},master{0},tuner{0};
    std::array<std::function<void(float)>,limit> hosted;
    std::array<std::atomic<uint64_t>,limit> mailbox{};
    uint32_t generation=0;
    double rate=44100;
    int64_t clock=0,lastTap=-1;
    juce::SmoothedValue<float> gain;
    void event(int,int,int,int,int) noexcept;
};
}
