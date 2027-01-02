#include "GraphEngine.h"
#include "FiniteAudio.h"

#include <cmath>
#include <stdexcept>

namespace rigx
{
namespace
{
class SlotProcessor final : public juce::AudioProcessor
{
public:
    PedalMonitor monitor;
    SlotProcessor(const std::atomic<bool>& flag, std::unique_ptr<GraphEngine::SlotProcess> process)
        : AudioProcessor(BusesProperties()
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          bypassed(flag), wetProcess(std::move(process))
    {
        setLatencySamples(wetProcess ? wetProcess->latencySamples() : 0);
    }

    void prepareToPlay(double rate, int maximumBlockSize) override
    {
        if (! wetProcess)
            return;
        wetProcess->prepare(rate, maximumBlockSize);
        setLatencySamples(wetProcess->latencySamples());
        dryBuffer.setSize(2, maximumBlockSize, false, false, true);
        history.setSize(2, getLatencySamples());
        history.clear();
        cursor = warmup = 0;
        currentWet = bypassed.load(std::memory_order_relaxed) ? 0.0f : 1.0f;
    }

    void releaseResources() override
    {
        if (wetProcess)
            wetProcess->release();
    }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        juce::ignoreUnused(midi);
        const auto samples = buffer.getNumSamples();
        if (! wetProcess || samples == 0)
            return;

        jassert(samples <= dryBuffer.getNumSamples());
        const auto targetWet = bypassed.load(std::memory_order_relaxed) ? 0.0f : 1.0f;
        const auto latency = getLatencySamples();
        const bool skipWet = currentWet == 0.0f && targetWet == 0.0f;
        if (latency == 0 && skipWet)
            return;

        // Advance the dry delay even when fully wet, so either transition has history.
        if (latency > 0 && currentWet == 1.0f && targetWet == 1.0f)
        {
            // Only the last latency frames can be read on a future bypass.
            // Keep the cursor at the oldest frame without rendering unused dry audio.
            const int keep = juce::jmin(samples, latency);
            if (samples >= latency)
                cursor = 0;
            const int first = juce::jmin(keep, latency - cursor);
            for (int ch = 0; ch < 2; ++ch)
            {
                history.copyFrom(ch, cursor, buffer, ch, samples - keep, first);
                if (first < keep)
                    history.copyFrom(ch, 0, buffer, ch, samples - keep + first, keep - first);
            }
            cursor = (cursor + keep) % latency;
        }
        else if (latency > 0)
        {
            for (int sample = 0; sample < samples; ++sample)
            {
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto input = buffer.getSample(ch, sample);
                    (skipWet ? buffer : dryBuffer).setSample(ch, sample, history.getSample(ch, cursor));
                    history.setSample(ch, cursor, input);
                }
                if (++cursor == latency)
                    cursor = 0;
            }
        }
        else if (targetWet != currentWet)
            for (int ch = 0; ch < 2; ++ch)
                dryBuffer.copyFrom(ch, 0, buffer, ch, 0, samples);

        if (skipWet)
        {
            warmup = latency;
            return;
        }

        wetProcess->process(buffer);
        silenceNonFinite(buffer);
        monitor.push(buffer,getSampleRate());
        if (currentWet == targetWet)
            return;

        // Discard stale wet output until the resumed processor has refilled its delay.
        const int prefix = juce::jmin(warmup, samples);
        warmup -= prefix;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* wet = buffer.getWritePointer(ch);
            const auto* dry = dryBuffer.getReadPointer(ch);
            std::copy_n(dry, prefix, wet);
            for (int i = prefix; i < samples; ++i)
            {
                const auto t = static_cast<float>(i - prefix + 1) / static_cast<float>(samples - prefix);
                wet[i] = std::lerp(dry[i], wet[i], std::lerp(currentWet, targetWet, t));
            }
        }
        if (prefix == samples)
            return;
        currentWet = targetWet;
        if (currentWet == 0)
            wetProcess->resetTail();
    }

    const juce::String getName() const override { return "RigX Slot"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return wetProcess ? wetProcess->tailSeconds() : 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

private:
    const std::atomic<bool>& bypassed;
    std::unique_ptr<GraphEngine::SlotProcess> wetProcess;
    juce::AudioBuffer<float> dryBuffer, history;
    int cursor = 0, warmup = 0;
    float currentWet = 1.0f;
};

}

GraphEngine::GraphEngine()
{
    audioGraph.setPlayConfigDetails(2, 2, 44100.0, 512);

    inputNode = audioGraph.addNode(
        std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor>(
            juce::AudioProcessorGraph::AudioGraphIOProcessor::audioInputNode));
    outputNode = audioGraph.addNode(
        std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor>(
            juce::AudioProcessorGraph::AudioGraphIOProcessor::audioOutputNode));

    if (! inputNode || ! outputNode || setTemplate(RoutingPlan::dual).failed())
        throw std::runtime_error("RigX could not build the initial routing.");
}

GraphEngine::~GraphEngine()
{
    stopTimer();
}

juce::Result GraphEngine::setTemplate(int layout)
{
    RoutingPlan next;
    const auto lengths = RoutingPlan::balanced(layout, plan.count ? int(plan.count) : 12);
    if (auto r = RoutingPlan::make(layout, lengths, next); r.failed())
        return r;
    return applyPlan(std::move(next));
}

juce::Result GraphEngine::resizeSection(std::size_t section, int delta)
{
    if (section >= plan.sections.size() || (delta != 1 && delta != -1))
        return juce::Result::fail("Select a section and add or remove one slot.");
    auto sizes = plan.sizes;
    sizes[section] += delta;
    RoutingPlan next;
    if (auto r = RoutingPlan::make(plan.layout, sizes, next); r.failed())
        return r;
    const auto& s = plan.sections[section];
    const auto at = s.start + s.size - (delta < 0 ? 1 : 0);
    if (delta < 0 && slots[at].occupied)
        return juce::Result::fail("Move or remove the last effect in this section first.");
    return applyPlan(std::move(next), at);
}

juce::Result GraphEngine::applyPlan(RoutingPlan next, std::size_t changeAt, bool restoring)
{
    if (next.layout == plan.layout && next.sizes == plan.sizes)
        return juce::Result::ok();
    if (plan.count && ! juce::MessageManager::getInstance()->isThisTheMessageThread())
        return juce::Result::fail("Change routing on the message thread.");
    for (std::size_t i = 0; i < plan.count; ++i)
    {
        if (loading(i))
            return juce::Result::fail("Wait for capture loading before changing routing.");
        if (! restoring && i < next.count && changeAt == slotCount && slots[i].type == BuiltInType::looper
            && next.pathFor(i) != SignalPath::pre)
            return juce::Result::fail("Move the Pre-Amp Looper into PRE before changing routing.");
        if (! restoring && i < next.count && changeAt == slotCount && slots[i].type == BuiltInType::aidax
            && next.pathFor(i) == SignalPath::post)
            return juce::Result::fail("Move AIDA-X out of the new Post section first.");
    }
    using Graph = juce::AudioProcessorGraph;
    constexpr auto defer = Graph::UpdateKind::none;
    const auto original = audioGraph.getConnections();
    std::array<Graph::Node::Ptr, RoutingPlan::output + 1> nodes {};
    nodes[RoutingPlan::input] = inputNode;
    nodes[RoutingPlan::output] = outputNode;
    std::vector<Graph::Node::Ptr> staged;
    auto stage = [&](std::unique_ptr<juce::AudioProcessor> processor)
    {
        auto node = audioGraph.addNode(std::move(processor), std::nullopt, defer);
        if (node)
            staged.push_back(node);
        return node;
    };
    auto removeEdges = [&]
    {
        for (const auto& edge : audioGraph.getConnections())
            audioGraph.removeConnection(edge, defer);
    };
    auto rollback = [&]
    {
        removeEdges();
        for (const auto& node : staged)
            audioGraph.removeNode(node->nodeID, defer);
        for (const auto& edge : original)
            if (! audioGraph.addConnection(edge, defer))
                throw std::runtime_error("Could not restore original routing.");
        return juce::Result::fail("Could not connect routing template.");
    };
    const bool growing = next.count > plan.count;
    for (std::size_t i = 0; i < next.count; ++i)
    {
        // Inserting/removing a section tail shifts later slots without recreating their processors.
        auto old = i;
        if (i >= changeAt)
            old = growing ? (i == changeAt ? plan.count : i - 1) : i + 1;
        nodes[i] = old < plan.count ? slotNodes[old]
                                   : stage(std::make_unique<SlotProcessor>(bypassFlags[old], nullptr));
        if (! nodes[i])
            return rollback();
    }
    for (std::size_t group = 0; group < groups.size(); ++group)
        if (const int width = next.branches[group])
        {
            const auto fork = splitPosition + group * 2;
            if (width == plan.branches[group])
            {
                nodes[fork] = routingNodes[group * 2];
                nodes[fork + 1] = routingNodes[group * 2 + 1];
                continue;
            }
            nodes[fork] = stage(std::make_unique<SplitterNode>(groups[group], width));
            nodes[fork + 1] = stage(std::make_unique<MixerNode>(groups[group], width));
            if (! nodes[fork] || ! nodes[fork + 1])
                return rollback();
        }
    removeEdges();
    for (const auto& edge : next.edges)
        for (int ch = 0; ch < 2; ++ch)
            if (! audioGraph.addConnection({ { nodes[edge.from]->nodeID, 2 * edge.out + ch },
                                            { nodes[edge.to]->nodeID, 2 * edge.in + ch } }, defer))
                return rollback();

    if (growing)
    {
        for (auto i = plan.count; i > changeAt; --i)
            exchangeSlots(i, i - 1);
    }
    else
    {
        for (auto i = changeAt; i + 1 < plan.count; ++i)
            exchangeSlots(i, i + 1);
    }
    for (auto i = next.count; i < plan.count; ++i)
    {
        if (slots[i].type == BuiltInType::looper) looper.setActive(false);
        audioGraph.removeNode(slotNodes[i]->nodeID, defer);
        slotNodes[i] = nullptr;
        slots[i] = {};
        bypassFlags[i] = false;
        hosted[i] = nullptr;
        modelSlots[i] = {};
    }
    for (std::size_t i = 0; i < next.count; ++i)
    {
        slotNodes[i] = nodes[i];
        slots[i].path = next.pathFor(i);
        slots[i].bypassed.flag=&bypassFlags[i];
    }
    for (std::size_t i = 0; i < routingNodes.size(); ++i)
    {
        if (routingNodes[i] && routingNodes[i] != nodes[splitPosition + i])
            audioGraph.removeNode(routingNodes[i]->nodeID, defer);
        routingNodes[i] = nodes[splitPosition + i];
    }
    for (std::size_t group = 0; group < groups.size(); ++group)
        if (const int width = next.branches[group]; width && width != plan.branches[group])
        {
            groups[group].split.mode = SplitMode::simple;
            for (auto& path : groups[group].paths)
                path.blend = 1.f / float(width);
        }
    plan = std::move(next);
    updateTail();
    audioGraph.rebuild();
    return juce::Result::ok();
}

void GraphEngine::updateTail()
{
    midiLearn.refresh();
    std::uint64_t clouds=0;
    for(std::size_t i=0;i<plan.count;++i)
        if(slots[i].type==BuiltInType::ethereal) clouds|=std::uint64_t{1}<<i;
    cloudSlots=clouds;
    std::uint64_t loops=0;
    for(std::size_t i=0;i<plan.count;++i)
        if(slots[i].type==BuiltInType::patina) loops|=std::uint64_t{1}<<i;
    patinaSlots=loops;
    std::uint64_t grains=0;
    for(std::size_t i=0;i<plan.count;++i)
        if(slots[i].type==BuiltInType::fracture) grains|=std::uint64_t{1}<<i;
    fractureSlots=grains;
    double total = 0;
    for (std::size_t i = 0; i < plan.count; ++i)
        total += slotNodes[i]->getProcessor()->getTailLengthSeconds();
    tail.store(total);
}

void GraphEngine::prepareToPlay(double sampleRate, int maximumBlockSize)
{
    inputTap.setSize(2, maximumBlockSize);
    inputCheck.prepare(sampleRate);
    midiLearn.prepare(sampleRate);
    jam.prepare(sampleRate);
    master.prepare(sampleRate,maximumBlockSize);
    masterRunning=false; masterGr=0;
    audioGraph.setPlayConfigDetails(2, 2, sampleRate, maximumBlockSize);
    audioGraph.prepareToPlay(sampleRate, maximumBlockSize);
    hostBlockSize.store(maximumBlockSize);
    if(sampleRate!=lastPreparedRate) {
        lastPreparedRate=sampleRate;
        ++rateEpoch;
    }
    hostRate.store(sampleRate);
}

void GraphEngine::releaseResources()
{
    hostRate.store(0);
    audioGraph.releaseResources();
}

void GraphEngine::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    silenceNonFinite(buffer); // Direct graph clients also bypass the processor input stage.
    auto it=midi.begin();
    const bool moving=midiLearn.beginBlock();
    // Bound controller timing and smoothing steps even with large DAW buffers.
    const int size = (moving || !midi.isEmpty()) ? std::min(64,inputTap.getNumSamples()) : inputTap.getNumSamples();
    jassert(size > 0);
    for (int start = 0; start < buffer.getNumSamples() && size > 0; start += size)
    {
        const int count = std::min(size, buffer.getNumSamples() - start);
        juce::AudioBuffer<float> chunk(buffer.getArrayOfWritePointers(), 2, start, count);
        midiLearn.process(it,midi.end(),start,chunk);
        for (int ch = 0; ch < 2; ++ch)
            inputTap.copyFrom(ch, 0, buffer, ch, start, count);
        inputCheck.process(chunk.getReadPointer(0),chunk.getReadPointer(1),count);
        jam.schedule(looper,count);
        audioGraph.processBlock(chunk, emptyMidi);
        for(size_t i=0;i<slotCount;++i) {
            auto& state=effects[i].spatial;
            if(state.hasPpq) state.hostPpq+=count*double(state.hostBpm.load())/(60.*hostRate.load());
        }
        jam.mixAfterGraph(chunk,looper);
        silenceNonFinite(chunk); // Include routing sums and backing audio before limiting.
        if(masterEnabled())
        {
            if(!masterRunning) master.reset();
            masterRunning=true;
            master.process({chunk.getWritePointer(0),size_t(count)},
                           {chunk.getWritePointer(1),size_t(count)},{});
            masterGr=master.reductionDb();
        }
        else if(masterRunning) { masterRunning=false; masterGr=0; }
    }
    midi.clear();
}

bool GraphEngine::setSlot(std::size_t index, SignalPath path) noexcept
{
    if (index >= plan.count || path != slots[index].path)
        return false;

    slots[index].occupied = true;
    return true;
}

bool GraphEngine::setSlotBypassed(std::size_t index, bool bypassed) noexcept
{
    if (index >= plan.count)
        return false;


    if (slots[index].type == BuiltInType::looper) looper.setActive(!bypassed);
    bypassFlags[index].store(bypassed, std::memory_order_relaxed);
    return true;
}

bool GraphEngine::clearSlot(std::size_t index)
{
    if (index >= plan.count || ((slots[index].occupied || modelSlots[index].loading.valid())
                               && ! replaceSlot(index, nullptr)))
        return false;
    return setSlotBypassed(index, false);
}

const Slot* GraphEngine::getSlot(std::size_t index) const noexcept
{
    return index < plan.count ? &slots[index] : nullptr;
}

int GraphEngine::getLatencySamples() const noexcept
{
    return audioGraph.getLatencySamples()+(masterEnabled()?master.getLatencySamples():0);
}

juce::Result GraphEngine::selectBuiltIn(std::size_t index, BuiltInType type,
                                        const juce::File& a, const juce::File& b)
{
    const auto* manager = juce::MessageManager::getInstanceWithoutCreating();
    if (! manager || ! manager->isThisTheMessageThread())
        return juce::Result::fail("Select built-ins on the message thread.");
    if (index >= splitPosition && index < RoutingPlan::input && routingNodes[index - splitPosition])
    {
        auto& group = groups[(index - splitPosition) / 2];
        if (index % 2 == 0 && (type == BuiltInType::splitter || type == BuiltInType::empty))
            group.split.enabled = type == BuiltInType::splitter;
        else if (index % 2 == 1 && (type == BuiltInType::mixer || type == BuiltInType::empty))
            group.mixerEnabled = type == BuiltInType::mixer;
        else
            return juce::Result::fail("Cannot replace a routing node with an effect.");
        return juce::Result::ok();
    }
    if (index >= plan.count)
        return juce::Result::fail("Invalid routing position.");

    if (type == BuiltInType::nam || type == BuiltInType::namPedal || type == BuiltInType::aidax)
    {
        const double rate = hostRate.load();
        if (rate <= 0)
            return juce::Result::fail("Prepare audio before selecting a capture.");
        const bool nam = type != BuiltInType::aidax;
        if (! nam && slots[index].path == SignalPath::post)
            return juce::Result::fail("AIDA-X requires a Pre or parallel slot.");
        if (! a.hasFileExtension(nam ? "nam" : "aidax;json"))
            return juce::Result::fail("Incorrect capture file extension.");
        auto& slot=modelSlots[index];
        // At most one worker job and one latest request per slot.
        if(slot.loading.valid()) {
            if(slot.requested!=type || slot.file!=a) slot.superseded=true;
        } else {
            slot.loading=queueCapture(type,a,rate);
            slot.superseded=false;
        }
        slot.requested=type;
        slot.file=a;
        startTimerHz(60);
        return juce::Result::ok();
    }

    if (type == BuiltInType::looper) return installLooper(index,false);
    std::unique_ptr<SlotProcess> node;
    if (type == BuiltInType::gate)
        node = std::make_unique<GateNode>(gates[index], inputTap);
    else if (type == BuiltInType::irReverb)
    {
        auto verb=std::make_unique<IRReverbNode>(reverbs[index],&effects[index].spatial);
        if (auto result=verb->load(a); result.failed()) return result;
        node=std::move(verb);
    }
    else if (type == BuiltInType::dualIR)
    {
        auto cabinet = std::make_unique<IRLoaderNode>(cabinets[index]);
        if (auto result = cabinet->load(a, b); result.failed())
            return result;
        node = std::move(cabinet);
    }
    else if (nativeEffect(type))
        node = makeNativeEffect(type, effects[index]);
    else if (type != BuiltInType::empty)
        return juce::Result::fail("Splitter and mixer require their dedicated routing positions.");
    if (! replaceSlot(index, std::move(node)))
        return juce::Result::fail("Could not replace stereo slot.");
    slots[index].type = type;
    midiLearn.refresh();
    updateTail();
    slots[index].fileA = a;
    slots[index].fileB = b;
    return juce::Result::ok();
}

juce::Result GraphEngine::installLooper(size_t index, bool preserve)
{
    if (index >= plan.count || slots[index].path != SignalPath::pre)
        return juce::Result::fail("Pre-Amp Looper requires a PRE slot before the split.");
    for (const auto& slot : getSlots())
        if (slot.type == BuiltInType::looper)
            return juce::Result::fail("Only one Pre-Amp Looper is allowed. Move the existing block.");
    if (!preserve)
    {
        if (!looper.send(0,PreAmpLooper::Action::ResetSession))
            return juce::Result::fail("Looper transport is busy.");
        looper.dry = looper.mix = 1.f;
        looper.quantize = false;
        looper.syncMode = PreAmpLooper::SyncMode::LooperFirst;
        looper.bars = 1;
        for (auto& c : looper.channels)
        {
            c.level = 1.f;
            c.solo = c.mute = false;
        }
    }
    if (!replaceSlot(index,std::make_unique<LooperNode>(looper,inputTap)))
        return juce::Result::fail("Could not install Pre-Amp Looper.");
    slots[index].type = BuiltInType::looper;
    midiLearn.refresh();
    looper.setActive(!slots[index].bypassed);
    return juce::Result::ok();
}

std::future<std::unique_ptr<Capture>> GraphEngine::queueCapture(BuiltInType type,juce::File file,double rate)
{
    if(!loader) loader=std::make_unique<juce::ThreadPool>(1);
    auto task=std::make_shared<std::packaged_task<std::unique_ptr<Capture>()>>(
        [file,rate,type] {
            return loadCapture(std::filesystem::path(file.getFullPathName().toWideCharPointer()),
                               type!=BuiltInType::aidax,rate,512,type==BuiltInType::nam);
        });
    auto future=task->get_future();
    loader->addJob([task]{ (*task)(); });
    return future;
}

void GraphEngine::timerCallback()
{
    bool busy = false;
    for (std::size_t i = 0; i < plan.count; ++i)
    {
        if (modelSlots[i].loading.valid() || modelSlots[i].node)
        {
            busy = true;
            modelLoadResult(i);
        }
    }
    if (! busy)
        stopTimer();
}

std::optional<juce::Result> GraphEngine::modelLoadResult(std::size_t index)
{
    if (index >= plan.count || ! juce::MessageManager::getInstance()->isThisTheMessageThread())
        return juce::Result::fail("Poll a valid model slot on the message thread.");
    auto& slot = modelSlots[index];
    if(slot.node) slot.node->collect();
    const auto rate=hostRate.load();
    const auto epoch=rateEpoch.load();
    if (!slot.loading.valid()) {
        if(slot.node && rate>0 && slot.installedEpoch!=epoch && slot.attemptedEpoch!=epoch) {
            slot.attemptedEpoch=epoch;
            auto result=selectBuiltIn(index,slots[index].type,slots[index].fileA);
            if(result.failed()) return slot.result=result;
            return std::nullopt;
        }
        return slot.result;
    }
    if(rate<=0 || slot.loading.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
        return std::nullopt;
    if(slot.superseded) {
        // Drop even a failed stale job without publishing its error or metadata.
        slot.loading=queueCapture(slot.requested,slot.file,rate);
        slot.superseded=false;
        return std::nullopt;
    }
    std::unique_ptr<Capture> capture;
    try { capture=slot.loading.get(); }
    catch(const std::exception& error) {
        slot.result=juce::Result::fail("Capture load failed: "+juce::String::fromUTF8(error.what()));
        juce::Logger::writeToLog(slot.result.getErrorMessage());
        return slot.result;
    }
    if(capture->sampleRate!=rate) {
        slot.loading=queueCapture(slot.requested,slot.file,rate);
        return std::nullopt;
    }
    return installCapture(index,slot.requested,slot.file,std::move(capture));
}

juce::Result GraphEngine::installCapture(std::size_t index,BuiltInType type,juce::File file,
                                         std::unique_ptr<Capture> capture)
{
    auto& slot=modelSlots[index];
    const auto epoch=rateEpoch.load();
    const auto rate=capture->sampleRate;
    if(rate!=hostRate.load()) return slot.result=juce::Result::fail("Audio rate changed during recall.");
    const auto gearType=juce::String::fromUTF8(capture->gearType.c_str());
    if (! slot.node || (slots[index].type==BuiltInType::namPedal)!=(type==BuiltInType::namPedal) || slot.node->latencySamples() != capture->latency)
    {
        auto node = std::make_unique<ModelNode>(models[index], gates[index], inputTap, capture->latency, type==BuiltInType::namPedal);
        auto* raw = node.get();
        node->publish(std::move(capture));
        if (! replaceSlot(index, std::move(node)))
            return slot.result = juce::Result::fail("Could not install model node.");
        slot.node = raw;
    }
    else
    {
        slot.node->collect();
        slot.node->publish(std::move(capture));
    }
    slots[index].type = type;
    midiLearn.refresh();
    slots[index].gearType=gearType;
    slots[index].fileA = file;
    slot.installedRate = rate;
    slot.installedEpoch=epoch;
    slot.attemptedEpoch=slot.installedEpoch;
    if(!isTimerRunning()) startTimerHz(60);
    return slot.result = juce::Result::ok();
}

PluginHostManager& GraphEngine::pluginHost()
{
    if (! host)
        host = std::make_unique<PluginHostManager>();
    return *host;
}

HostedEffect* GraphEngine::hostedEffect(std::size_t index) const noexcept
{
    return index < plan.count ? hosted[index] : nullptr;
}

juce::Result GraphEngine::insertPlugin(std::size_t index, const juce::PluginDescription& description)
{
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread() || index >= plan.count)
        return juce::Result::fail("Insert a plugin into a valid slot on the message thread.");
    juce::String error;
    auto effect = pluginHost().create(description, hostRate.load(), hostBlockSize.load(), error);
    if (! effect)
        return juce::Result::fail(error);
    return installPlugin(index, description, std::move(effect));
}

juce::Result GraphEngine::installPlugin(std::size_t index, const juce::PluginDescription& description,
                                       std::unique_ptr<HostedEffect> effect)
{
    auto* raw = effect.get();
    if (! replaceSlot(index, std::move(effect)))
        return juce::Result::fail("Could not connect hosted effect.");
    hosted[index] = raw;
    slots[index].type = BuiltInType::hosted;
    slots[index].pluginId = description.createIdentifierString();
    midiLearn.refresh();
    return juce::Result::ok();
}

bool GraphEngine::replaceSlot(std::size_t index, std::unique_ptr<SlotProcess> process)
{
    const auto* manager = juce::MessageManager::getInstanceWithoutCreating();
    if (manager == nullptr || ! manager->isThisTheMessageThread() || index >= plan.count
        || (process && process->latencySamples() < 0))
        return false;

    // Stage all edges before retiring the old node. JUCE's render-sequence
    // exchange swaps at block boundaries and reclaims old nodes off-thread.
    constexpr auto defer = juce::AudioProcessorGraph::UpdateKind::none;
    const auto oldID = slotNodes[index]->nodeID;
    const bool occupied = process != nullptr;
    auto replacement = audioGraph.addNode(
        std::make_unique<SlotProcessor>(bypassFlags[index], std::move(process)), std::nullopt, defer);
    if (replacement == nullptr)
        return false;

    for (auto edge : audioGraph.getConnections())
    {
        if (edge.source.nodeID == oldID)
            edge.source.nodeID = replacement->nodeID;
        else if (edge.destination.nodeID == oldID)
            edge.destination.nodeID = replacement->nodeID;
        else
            continue;

        if (! audioGraph.addConnection(edge, defer))
        {
            audioGraph.removeNode(replacement->nodeID, defer);
            return false;
        }
    }
    audioGraph.removeNode(oldID, defer);
    slotNodes[index] = replacement;
    hosted[index] = nullptr;
    modelSlots[index] = {};
    slots[index].occupied = occupied;
    if (slots[index].type == BuiltInType::looper) looper.setActive(false);
    slots[index].type = BuiltInType::empty;
    slots[index].gearType.clear();
    slots[index].pluginId.clear();
    slots[index].unavailable=juce::var();
    slots[index].fileA = slots[index].fileB = juce::File();
    updateTail();
    audioGraph.rebuild();
    return true;
}

juce::Result GraphEngine::swapSlots(std::size_t a, std::size_t b)
{
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread() || a >= plan.count || b >= plan.count)
        return juce::Result::fail("Invalid slot move.");
    if (a == b)
        return juce::Result::ok();
    if (modelSlots[a].loading.valid() || modelSlots[b].loading.valid())
        return juce::Result::fail("Wait for capture loading to finish.");
    if ((slots[a].type == BuiltInType::looper && slots[b].path != SignalPath::pre)
        || (slots[b].type == BuiltInType::looper && slots[a].path != SignalPath::pre))
        return juce::Result::fail("Pre-Amp Looper must stay in PRE. Choose a slot before the split.");
    if ((slots[a].path == SignalPath::post && slots[b].type == BuiltInType::aidax)
        || (slots[b].path == SignalPath::post && slots[a].type == BuiltInType::aidax))
        return juce::Result::fail("AIDA-X requires a Pre or parallel slot.");

    constexpr auto defer = juce::AudioProcessorGraph::UpdateKind::none;
    const auto x = slotNodes[a]->nodeID, y = slotNodes[b]->nodeID;
    const auto edges = audioGraph.getConnections();
    auto disconnect = [&]
    {
        audioGraph.disconnectNode(x, defer);
        audioGraph.disconnectNode(y, defer);
    };
    auto reconnect = [&](bool swap)
    {
        for (auto edge : edges)
        {
            auto& src = edge.source.nodeID;
            auto& dst = edge.destination.nodeID;
            if (src != x && src != y && dst != x && dst != y)
                continue;
            if (swap)
            {
                src = src == x ? y : src == y ? x : src;
                dst = dst == x ? y : dst == y ? x : dst;
            }
            if (! audioGraph.addConnection(edge, defer))
                return false;
        }
        return true;
    };
    disconnect();
    if (! reconnect(true))
    {
        disconnect();
        if (! reconnect(false))
            throw std::runtime_error("Could not restore original routing.");
        return juce::Result::fail("Cannot connect these slots.");
    }
    exchangeSlots(a, b);
    updateTail();
    audioGraph.rebuild();
    return juce::Result::ok();
}

PedalMonitor* GraphEngine::pedalMonitor(size_t i) const noexcept
{
    if(i>=plan.count || !slotNodes[i]) return nullptr;
    auto* processor=dynamic_cast<SlotProcessor*>(slotNodes[i]->getProcessor());
    return processor ? &processor->monitor : nullptr;
}

void GraphEngine::exchangeSlots(std::size_t a, std::size_t b)
{
    std::swap(slotNodes[a], slotNodes[b]);
    std::swap(slots[a], slots[b]);
    std::swap(slots[a].path, slots[b].path);
    std::swap(hosted[a], hosted[b]);
    std::swap(modelSlots[a], modelSlots[b]);
    bypassFlags.exchange(a, b);
    gates.exchange(a, b);
    effects.exchange(a, b);
    cabinets.exchange(a, b);
    reverbs.exchange(a, b);
    models.exchange(a, b);
}

void GraphEngine::setPathGains(float pathA, float pathB) noexcept
{
    paths[0].level = std::isfinite(pathA) ? pathA : 0.0f;
    paths[1].level = std::isfinite(pathB) ? pathB : 0.0f;
    paths[0].blend = paths[1].blend = 1.0f;
}

}
