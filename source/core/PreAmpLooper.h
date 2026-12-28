#pragma once
#include "BuiltInNodes.h"

namespace rigx
{
class PreAmpLooper
{
public:
    enum class SyncMode { LooperFirst, DrumsFirst };
    enum class Action { Record, PlayPause, Overdub, Undo, Redo, Clear, ClearAll, ResetSession };
    enum class State { Empty, Recording, Playing, Paused, Overdubbing };
    struct Channel
    {
        std::atomic<float> level { 1 };
        std::atomic<bool> mute { false }, solo { false };
        std::atomic<State> state { State::Empty };
        std::atomic<float> progress { 0 };
        std::atomic<bool> canUndo { false }, canRedo { false }, armed { false };
    };
    std::array<Channel,4> channels;
    std::atomic<float> dry { 1 }, mix { 1 };
    std::atomic<int> bars { 1 };
    std::atomic<SyncMode> syncMode { SyncMode::LooperFirst };
    std::atomic<bool> quantize { false };
    // Audio thread only. A negative offset means wait for a later block.
    void setBarClock(bool enabledNow,int offset) noexcept { snap=enabledNow; boundary=offset; }
    double getEstimatedBpm() const noexcept { return bpm.load(); }
    int getLoopLengthSamples() const noexcept { return length.load(); }
    float getPlayheadNormalized() const noexcept { return channels[0].progress.load(); }
    bool isPlaying() const noexcept;
    bool isActive() const noexcept { return enabled.load(); }
    void setActive(bool value) noexcept { enabled = value; }
    void prepare(double);
    void sendMidi(size_t track,Action a) noexcept {
        if(track<4 && midiCount<midiEvents.size()) midiEvents[midiCount++]={track,a};
    }
    bool send(size_t track, Action) noexcept; // One message-thread producer.
    void process(juce::AudioBuffer<float>&, const juce::AudioBuffer<float>* di = nullptr) noexcept;

private:
    struct Frame { float l = 0, r = 0; };
    struct Track
    {
        std::vector<Frame> bank[2];
        std::vector<uint64_t> selected;
        int pos = 0, size = 0, start = 0, written = 0, fade = 0, fadeLength = 1;
        bool undone = false;
        State state = State::Empty;
        Frame last, tail;
        juce::SmoothedValue<float> gain;
        void flip(int begin, int end) noexcept;
        void command(Action, int ramp) noexcept;
        Frame tick(Frame, int ramp) noexcept;
    };
    std::array<Track,4> tracks;
    struct Event { size_t track; Action action; };
    bool snap=false;
    int boundary=-1;
    std::array<std::optional<Action>,4> pending {};
    void dispatch(size_t,Action) noexcept;
    std::array<Event,128> events {}, midiEvents {};
    size_t midiCount=0;
    std::atomic<unsigned> head { 0 }, tailIndex { 0 };
    std::atomic<double> bpm { 0 };
    std::atomic<int> length { 0 };
    std::atomic<bool> enabled { false };
    juce::SmoothedValue<float> monitor, wet;
    double rate = 0;
    int ramp = 1;
    void publish() noexcept;
};

struct LooperNode final : SlotProcess
{
    LooperNode(PreAmpLooper& l, const juce::AudioBuffer<float>& tap) : engine(l), di(tap) {}
    void prepare(double rate, int) override { engine.prepare(rate); }
    void process(juce::AudioBuffer<float>& b) noexcept override { engine.process(b,&di); }
    PreAmpLooper& engine;
    const juce::AudioBuffer<float>& di;
};
}
