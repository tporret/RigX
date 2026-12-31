#include "PluginProcessor.h"
#include "core/FiniteAudio.h"
#include "core/RigSerializer.h"
#include "ui/MainComponent.h"

namespace {
using namespace rigx;
// IDs stay with the physical slot. Bank indirection follows graph moves.
class SpatialParameter final : public juce::AudioProcessorParameterWithID
{
    GraphEngine& graph;
    size_t slot, index;
    const SpatialControl& spec;
    SpatialState& state() const { return graph.effects[slot].spatial; }
public:
    SpatialParameter(GraphEngine& g,size_t s,size_t i,const SpatialControl& c)
        : AudioProcessorParameterWithID(
            juce::ParameterID{"slot"+juce::String(int(s+1))+"."+c.block+"."+c.id,1},
            "Slot "+juce::String(int(s+1))+" "+c.block+" "+c.label,
            juce::AudioProcessorParameterWithIDAttributes{}),
          graph(g),slot(s),index(i),spec(c) {}
    float getValue() const override { return state().params[index].load(); }
    void setValue(float v) override { state().set(index,v); }
    float getDefaultValue() const override { return spec.normal(); }
    bool isBoolean() const override { return spec.toggle(); }
    bool isDiscrete() const override { return spec.toggle() || spec.selector() || spec.coarse(); }
    int getNumSteps() const override { return spec.coarse()?49:spec.selector()?int(spec.high)+1:spec.toggle()?2:juce::AudioProcessor::getDefaultNumParameterSteps(); }
    juce::String getText(float v,int length) const override {
        auto text=spec.text(v,state().wide());
        return length>0?text.substring(0,length):text;
    }
    float getValueForText(const juce::String& text) const override {
        if(spec.selector()) return float(std::max(0,spec.options().indexOf(text,true)))/spec.high;
        if(spec.toggle()) return float(text.equalsIgnoreCase("On") || text.getFloatValue()>=.5f);
        bool wide=state().wide();
        return std::clamp(spec.normalize(text.getFloatValue(),wide),0.f,1.f);
    }
};
}

RigXAudioProcessor::RigXAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    for(auto range : {std::pair<size_t,size_t>{0,28}, {28,55}, {55,59}, {59,66}, {66,72}, {72,97}, {97,rigx::bigSqueezeStart}, {rigx::bigSqueezeStart,rigx::squeezeExtras}, {rigx::squeezeExtras,rigx::twinStart}, {rigx::twinStart,rigx::sculptStart}, {rigx::sculptStart,rigx::emberStart}, {rigx::emberStart,rigx::hushStart}, {rigx::hushStart,rigx::undertowStart}, {rigx::undertowStart,rigx::timberStart}, {rigx::timberStart,rigx::powerAmpStart}, {rigx::powerAmpStart,rigx::haloStart}, {rigx::haloStart,rigx::spatialCount}})
    for(size_t s=0;s<rigx::GraphEngine::slotCount;++s)
        for(size_t i=range.first;i<range.second;++i)
        {
            auto* parameter=new SpatialParameter(graph,s,i,rigx::spatialControls[i]);
            graph.spatialHost[s][i]=parameter;
            addParameter(parameter);
        }
    graph.masterLatencyChanged=[this]{ setLatencySamples(graph.getLatencySamples()); };
    graph.addGraphListener(this);
}

RigXAudioProcessor::~RigXAudioProcessor()
{
    cancelPendingUpdate();
    graph.removeGraphListener(this);
}

void RigXAudioProcessor::audioProcessorChanged(juce::AudioProcessor*,
                                              const juce::AudioProcessorListener::ChangeDetails& details)
{
    // JUCE publishes graph latency when rebuilding on the message thread.
    if (details.latencyChanged && graph.getLatencySamples() != getLatencySamples())
        setLatencySamples(graph.getLatencySamples());
}

void RigXAudioProcessor::prepareToPlay(double sampleRate, int maximumBlockSize)
{
    lateBlock=false;
    for (auto& peak:peaks) peak.take();
    tuner.prepare(sampleRate);
    graph.prepareToPlay(sampleRate, maximumBlockSize);
    prepared=true;
    if (juce::MessageManager::getInstance()->isThisTheMessageThread()) applyPending();
    else triggerAsyncUpdate();
    setLatencySamples(graph.getLatencySamples());
}

void RigXAudioProcessor::releaseResources()
{
    prepared=false;
    graph.releaseResources();
}

void RigXAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                      juce::MidiBuffer& midi)
{
    const auto start = juce::Time::getHighResolutionTicks();
    const auto n = buffer.getNumSamples();
    if (n == 0)
        return;
    rigx::silenceNonFinite(buffer); // Protect input meters and tuner before channel selection.
    for (int ch=0; ch<2; ++ch) peaks[size_t(ch+0)].push(buffer.getMagnitude(ch,0,n));
    const int mode = graph.inputMode.load();
    if (mode == 1 || mode == 2)
        buffer.copyFrom(2 - mode, 0, buffer, mode - 1, 0, n);
    tuner.capture(buffer.getReadPointer(0),buffer.getReadPointer(1),n);
    float tempo = 0;
    double ppq=0;
    bool running=false;
    if (auto* transport = getPlayHead())
        if (auto position = transport->getPosition())
        {
            if (auto beat=position->getPpqPosition()) {
                ppq=*beat;
                running=position->getIsPlaying() && std::isfinite(ppq);
            }
            if (auto bpm = position->getBpm())
                tempo = static_cast<float>(*bpm);
        }
    for (size_t i=0; i<rigx::GraphEngine::slotCount; ++i)
    {
        auto& state=graph.effects[i].spatial;
        state.hostBpm.store(tempo, std::memory_order_relaxed);
        state.hostPpq=ppq;
        state.hasPpq=running;
    }
    graph.processBlock(buffer, midi);
    tuner.monitor(buffer.getWritePointer(0),buffer.getWritePointer(1),n);
    for (int ch=0; ch<2; ++ch) peaks[size_t(ch+2)].push(buffer.getMagnitude(ch,0,n));
    const auto duration = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
    const auto load=static_cast<float>(duration*getSampleRate()/n);
    if (load>=1.f && !isNonRealtime()) lateBlock.store(true,std::memory_order_relaxed);
    cpu.store(0.9f*cpu.load()+0.1f*load);
}

void RigXAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    if (juce::MessageManager::getInstance()->isThisTheMessageThread())
        return captureSession(destination);
    // Some hosts save on a worker. Never call a hosted editor or plugin from
    // that thread, or hold a lock while waiting for the message thread.
    auto request=std::make_shared<SaveRequest>();
    {
        const juce::ScopedLock lock(stateLock);
        if (pendingState.getSize()) { destination=pendingState; return; }
        requests.push_back(request);
    }
    triggerAsyncUpdate();
    if (request->ready.wait(2000)) destination=request->data;
    else
    {
        const juce::ScopedLock lock(stateLock);
        if (lastState.getSize()) destination=lastState;
        juce::Logger::writeToLog("RigX: host blocked session capture. Using last completed state.");
    }
}

void RigXAudioProcessor::captureSession(juce::MemoryBlock& destination)
{
    {
        const juce::ScopedLock lock(stateLock);
        if (pendingState.getSize()) { destination=pendingState; return; }
    }
    juce::var data;
    if (auto result=rigx::RigSerializer::capture(graph,data);result.failed())
    {
        juce::Logger::writeToLog(result.getErrorMessage());
        const juce::ScopedLock lock(stateLock);
        if (lastState.getSize()) { destination=lastState; return; }
    }
    const auto json = juce::JSON::toString(data,true);
    destination.replaceAll(json.toRawUTF8(),
                           static_cast<std::size_t>(json.getNumBytesAsUTF8()));
    const juce::ScopedLock lock(stateLock);
    lastState=destination;
}

void RigXAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
    {
        juce::Logger::writeToLog("RigX: ignored empty rig state");
        return;
    }

    {
        const juce::ScopedLock lock(stateLock);
        pendingState.replaceAll(data,size_t(sizeInBytes));
    }
    if (juce::MessageManager::getInstance()->isThisTheMessageThread()) applyPending();
    else triggerAsyncUpdate();
}

void RigXAudioProcessor::handleAsyncUpdate()
{
    applyPending();
    std::vector<std::shared_ptr<SaveRequest>> saves;
    {
        const juce::ScopedLock lock(stateLock);
        saves.swap(requests);
    }
    if (saves.empty()) return;
    juce::MemoryBlock state;
    captureSession(state);
    for (auto& save:saves) { save->data=state; save->ready.signal(); }
}

void RigXAudioProcessor::applyPending()
{
    if (!prepared) return;
    juce::MemoryBlock payload;
    {
        const juce::ScopedLock lock(stateLock);
        payload.swapWith(pendingState);
    }
    if (!payload.getSize()) return;
    auto data=juce::JSON::parse(juce::String::fromUTF8(static_cast<const char*>(payload.getData()),int(payload.getSize())));
    auto* editor=dynamic_cast<RigXAudioProcessorEditor*>(getActiveEditor());
    if (editor) editor->beginHostRecall();
    auto result=int(data["schemaVersion"])==1
        ? (rigx::RigSerializer::deserialize(data,graph) ? juce::Result::ok() : juce::Result::fail("Invalid legacy state."))
        : rigx::RigSerializer::restore(data,graph,true);
    recallNotice=result.getErrorMessage();
    if (result.wasOk())
    {
        const juce::ScopedLock lock(stateLock);
        lastState=payload;
    }
    else juce::Logger::writeToLog("RigX: "+recallNotice);
    if (editor) editor->endHostRecall(result);
    setLatencySamples(graph.getLatencySamples());
}

bool RigXAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* RigXAudioProcessor::createEditor()
{
    return new RigXAudioProcessorEditor(*this);
}

bool RigXAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RigXAudioProcessor();
}
