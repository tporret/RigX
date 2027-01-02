#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <future>
#include <span>
#include "ModelNode.h"
#include "InputCheck.h"
#include "MidiLearnEngine.h"
#include "NativeEffects.h"
#include "PluginHostManager.h"
#include "JamEngine.h"
#include "../dsp/spatial/Performance.h"

namespace rigx
{
struct Slot
{
    SignalPath path = SignalPath::pre;
    bool occupied = false;
    struct Bypass {
        const std::atomic<bool>* flag=nullptr;
        operator bool() const noexcept { return flag && flag->load(); }
    } bypassed;
    BuiltInType type = BuiltInType::empty;
    juce::String pluginId;
    juce::File fileA, fileB;
    juce::var unavailable;
    juce::String gearType; // Editor metadata, refreshed on capture load.
};

// One producer (audio thread), one reader (editor). The UI requests one
// frame at a time. A hidden editor consumes no continuous analysis CPU.
struct PedalMonitor {
    static constexpr int size=2048;
    enum State { idle, collecting, ready };
    std::atomic<int> state{idle};
    float samples[2][size]{};
    int filled=0;
    double rate=0;
    void push(const juce::AudioBuffer<float>& audio,double sampleRate) noexcept {
        if(state.load(std::memory_order_acquire)!=collecting) return;
        const auto n=std::min(size-filled,audio.getNumSamples());
        for(int c=0;c<2;++c)
            std::copy_n(audio.getReadPointer(c),n,samples[c]+filled);
        filled+=n;
        if(filled==size) {
            filled=0;
            rate=sampleRate;
            state.store(ready,std::memory_order_release);
        }
    }

    // Editor-only scratch state follows the processor when moving a pedal.
    std::vector<float> alternate;
    bool sideB=false;
};

class GraphEngine : private juce::Timer
{
public:
    static constexpr std::size_t slotCount = RoutingPlan::limit;
    const RoutingPlan& routing() const noexcept { return plan; }
    juce::Result setTemplate(int layout);
    juce::Result resizeSection(std::size_t section, int delta);

    GraphEngine();
    ~GraphEngine() override;

    void prepareToPlay(double sampleRate, int maximumBlockSize);
    void releaseResources();
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&);

    bool setSlot(std::size_t index, SignalPath path) noexcept;
    bool setSlotBypassed(std::size_t index, bool bypassed) noexcept;
    bool clearSlot(std::size_t index);
    const Slot* getSlot(std::size_t index) const noexcept;
    std::span<const Slot> getSlots() const noexcept { return { slots.data(), plan.count }; }
    int getLatencySamples() const noexcept;
    double tailSeconds() const noexcept {
        double seconds=tail.load();
        auto grains=fractureSlots.load();
        for(std::size_t i=0;grains;++i,grains>>=1) {
            if(!(grains&1) || bypassFlags[i].load()) continue;
            const auto& p=effects[i].spatial.params;
            if(p[109]>=.5f || p[97]>=.95f || (p[115]>=.25f && p[115]<1.f)) return 1.e9;
        }
        auto loops=patinaSlots.load();
        for(std::size_t i=0;loops;++i,loops>>=1)
            if((loops&1) && !bypassFlags[i].load() && effects[i].spatial.params[96]>=.5f)
                return 1.e9;
        auto mask=cloudSlots.load();
        for(std::size_t i=0;mask;++i,mask>>=1) {
            if(!(mask&1) || bypassFlags[i].load()) continue;
            const auto& s=effects[i].spatial;
            if(s.held.load() || s.params[59]>=.5f || s.momentary.load()) return 1.e9;
            double blur=s.params[60].load();
            seconds+=.1+18*blur*blur;
        }
        return seconds;
    }
    // Fixed-latency stereo processing. Replace the slot to change its latency.
    using SlotProcess = rigx::SlotProcess;
    static constexpr std::size_t splitPosition = RoutingPlan::split, mixPosition = RoutingPlan::mix;
    juce::Result selectBuiltIn(std::size_t index, BuiltInType type,
                               const juce::File& a = {}, const juce::File& b = {});
    // Nodes retain references to their controls across routing changes.
    template<typename T>
    struct Bank
    {
        Bank() { for (std::size_t i = 0; i < slotCount; ++i) order[i] = &storage[i]; }
        T& operator[](std::size_t i) { return *order[i].load(); }
        const T& operator[](std::size_t i) const { return *order[i].load(); }
        void exchange(std::size_t a, std::size_t b) { order[a] = order[b].exchange(order[a].load()); }
    private:
        // Allocate once at graph construction. Large parameter banks must not
        // consume the host thread stack during preset preparation and recall.
        std::unique_ptr<T[]> storage = std::make_unique<T[]>(slotCount);
        std::array<std::atomic<T*>, slotCount> order {};
    };
    Bank<GateSettings> gates;
    friend class MidiLearnEngine;
    MidiLearnEngine midiLearn{*this};
    juce::MidiBuffer emptyMidi;
    PreAmpLooper looper;
    JamEngine jam;
    // 0 preserves stereo, 1 and 2 copy the selected channel to both sides.
    std::atomic<int> inputMode { 0 };
    InputCheck inputCheck;
    std::function<void()> masterLatencyChanged;
    bool masterEnabled() const noexcept { return masterOn.load(); }
    float masterReduction() const noexcept { return masterGr.load(); }
    void setMasterEnabled(bool enabled) {
        if(masterOn.exchange(enabled)!=enabled && masterLatencyChanged) masterLatencyChanged();
    }
    Bank<NativeSettings> effects;
    // Keep the growing automation table off the host thread stack.
    using HostRow = std::array<juce::AudioProcessorParameter*, spatialCount>;
    std::unique_ptr<HostRow[]> spatialHost = std::make_unique<HostRow[]>(slotCount);
    Bank<CabinetSettings> cabinets;
    Bank<ReverbIRSettings> reverbs;
    Bank<ModelSettings> models;
    juce::Result swapSlots(std::size_t, std::size_t);
    // Message thread: selection queues work; poll until the result is available.
    std::optional<juce::Result> modelLoadResult(std::size_t index);
    bool loading(std::size_t i) const { return modelSlots.at(i).loading.valid(); }
    std::array<RoutingSettings, 2> groups;
    SplitSettings& split = groups[0].split;
    std::array<PathSettings, RoutingPlan::maxPaths>& paths = groups[0].paths;

    // Message thread only. A null process restores the transparent placeholder.
    bool replaceSlot(std::size_t index, std::unique_ptr<SlotProcess> process);
    PedalMonitor* pedalMonitor(size_t index) const noexcept;
    PluginHostManager& pluginHost();
    juce::Result insertPlugin(std::size_t index, const juce::PluginDescription&);
    // Message-thread access only; invalidated by slot replacement.
    HostedEffect* hostedEffect(std::size_t index) const noexcept;
    void addGraphListener(juce::AudioProcessorListener* listener) { audioGraph.addListener(listener); }
    void removeGraphListener(juce::AudioProcessorListener* listener) { audioGraph.removeListener(listener); }

    void setPathGains(float pathA, float pathB) noexcept;

private:
    friend class RigSerializer;
    juce::Result installLooper(std::size_t, bool preserve);
    juce::Result installPlugin(std::size_t, const juce::PluginDescription&, std::unique_ptr<HostedEffect>);
    void timerCallback() override;
    spatial::Ceiling master;
    std::atomic<bool> masterOn{false};
    std::atomic<float> masterGr{0};
    bool masterRunning=false;
    std::future<std::unique_ptr<Capture>> queueCapture(BuiltInType,juce::File,double);
    juce::Result installCapture(std::size_t,BuiltInType,juce::File,std::unique_ptr<Capture>);
    // Detect rate changes even when the host switches back between message ticks.
    double lastPreparedRate=0;
    std::atomic<std::uint64_t> rateEpoch{0};
    struct ModelSlot
    {
        ModelNode* node = nullptr;
        BuiltInType requested = BuiltInType::empty;
        juce::File file;
        double installedRate = 0;
        std::uint64_t installedEpoch=0, attemptedEpoch=0;
        bool superseded=false;
        std::future<std::unique_ptr<Capture>> loading;
        juce::Result result = juce::Result::fail("No model selected.");
    };
    std::array<ModelSlot, slotCount> modelSlots;
    std::unique_ptr<juce::ThreadPool> loader;
    std::atomic<double> hostRate { 0 };
    std::atomic<int> hostBlockSize { 0 };
    std::unique_ptr<PluginHostManager> host;
    std::array<HostedEffect*, slotCount> hosted {};
    RoutingPlan plan;
    std::atomic<std::uint64_t> cloudSlots{0}, patinaSlots{0}, fractureSlots{0};
    std::atomic<double> tail { 0 };
    void updateTail();
    juce::Result applyPlan(RoutingPlan, std::size_t changeAt = slotCount, bool restoring = false);
    void exchangeSlots(std::size_t, std::size_t);

    std::array<Slot, slotCount> slots {};
    std::array<juce::AudioProcessorGraph::Node::Ptr, slotCount> slotNodes {};
    Bank<std::atomic<bool>> bypassFlags;
    juce::AudioBuffer<float> inputTap;
    juce::AudioProcessorGraph audioGraph;
    juce::AudioProcessorGraph::Node::Ptr inputNode;
    juce::AudioProcessorGraph::Node::Ptr outputNode;
    std::array<juce::AudioProcessorGraph::Node::Ptr, 4> routingNodes;
};
}
