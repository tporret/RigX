#include "ModelNode.h"
#include "FiniteAudio.h"

namespace rigx
{
static_assert(std::atomic<Capture*>::is_always_lock_free);

namespace
{
float gain(float db)
{
    return juce::Decibels::decibelsToGain(juce::jlimit(-24.0f, 24.0f, db));
}
}

ModelNode::ModelNode(ModelSettings& settings, const GateSettings& detector,
                     const juce::AudioBuffer<float>& tap, int latency, bool pedalMode)
    : controls(settings), gate(detector, tap), pedal(pedalMode), delay(2, latency) {}

ModelNode::~ModelNode()
{
    delete active;
    delete incoming;
    delete pending.load();
    collect();
}

void ModelNode::collect()
{
    delete retired.exchange(nullptr, std::memory_order_acquire);
}

void ModelNode::publish(std::unique_ptr<Capture> next)
{
    controls.captureDbu = next->inputLevelDbu;
    controls.outputDbu=next->outputLevelDbu;
    controls.loudnessDb=next->loudnessDb;
    controls.hasInput=next->hasInput;
    controls.hasOutput=next->hasOutput;
    controls.hasLoudness=next->hasLoudness;
    delete pending.exchange(next.release(), std::memory_order_acq_rel);
}

void ModelNode::prepare(double rate, int size)
{
    sampleRate = rate;
    const double k=std::tan(juce::MathConstants<double>::pi*5.0/rate);
    dcCoefficient=k/(1.0+k);
    blend.reset(rate,0.01);
    blend.setCurrentAndTargetValue(pedal?controls.pedalMix.load():1.f);
    scratch.setSize(7, size);
    leftWeight.reset(rate,.01);
    stereoMix.reset(rate,.01);
    initialRoute=true;
    delay.clear();
    cursor = 0;
    gate.prepare(rate, size);
    low = rightLow = 0;
    coefficient = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * 800.0f / static_cast<float>(rate));
    for (auto* smoother : { &inputGain, &outputGain, &highGain, &lowGain })
        smoother->reset(rate, 0.01);
    inputGain.setCurrentAndTargetValue(pedal ? gain(controls.drive) : gain(controls.inputDb));
    outputGain.setCurrentAndTargetValue(gain(pedal?controls.level:controls.outputDb));
    lowGain.setCurrentAndTargetValue(gain(pedal?controls.bass:controls.lowDb));
    highGain.setCurrentAndTargetValue(gain(pedal?controls.treble:controls.highDb));
    fade.reset(rate, 0.01);
    if (incoming && incoming->sampleRate != rate)
    {
        delete incoming;
        incoming = nullptr;
    }
    if (active && active->sampleRate != rate)
    {
        delete active;
        active = nullptr;
    }
    if (incoming)
    {
        fade.setCurrentAndTargetValue(0);
        fade.setTargetValue(1);
    }
}

void ModelNode::render(Capture& capture, int source, int destination, int count) noexcept
{
    auto* output=scratch.getWritePointer(destination);
    auto* input = scratch.getWritePointer(1);
    const auto correction=[](float db) {
        return juce::Decibels::decibelsToGain(juce::jlimit(-48.f,48.f,db));
    };
    float before=1, after=1;
    if(pedal) before=gain(12.f-capture.inputLevelDbu);
    else if(!capture.foundry || inputRef==InputReference::legacy)
        before=gain(interfaceDb-12.f)*gain(12.f-capture.inputLevelDbu);
    else if(inputRef==InputReference::manual)
        before=correction(interfaceDb-manualDb);
    else if(inputRef==InputReference::metadata && capture.hasInput)
        before=correction(interfaceDb-capture.inputLevelDbu);
    if(capture.foundry) {
        if(outputRef==OutputReference::calibrated && capture.hasOutput)
            after=correction(capture.outputLevelDbu-interfaceDb);
        if(outputRef==OutputReference::normalized && capture.hasLoudness)
            after=correction(-18.f-capture.loudnessDb);
    }
    const int ramp=std::max(1,int(sampleRate*.02));
    capture.pre.set(before,ramp);
    capture.post.set(after,ramp);
    const auto* dry=scratch.getReadPointer(source);
    for(int i=0;i<count;++i) input[i]=dry[i]*capture.pre.next();
    silenceNonFinite(input,count);
    for (int start = 0; start < count; start += capture.blockSize)
        capture.render(input + start, output + start, std::min(count - start, capture.blockSize));
    if(capture.foundry) {
        capture.dcMix.set(dcEnabled?1.f:0.f,ramp);
        // Track the DC estimate even when bypassed. Never feed bad samples into it.
        silenceNonFinite(output,count);
        for(int i=0;i<count;++i)
            output[i]=capture.removeDC(output[i],dcCoefficient)*capture.post.next();
    }
    silenceNonFinite(output, count); // Before crossfade and the persistent tone filter.
}

void ModelNode::process(juce::AudioBuffer<float>& audio) noexcept
{
    // Only the message thread destroys superseded or retired captures.
    if (! incoming && ! retired.load(std::memory_order_acquire))
    {
        incoming = pending.exchange(nullptr, std::memory_order_acquire);
        if (incoming)
        {
            fade.setCurrentAndTargetValue(0);
            fade.setTargetValue(1);
        }
    }
    if (incoming && incoming->sampleRate != sampleRate)
    {
        retired.store(incoming, std::memory_order_release);
        incoming = nullptr;
    }
    const auto count = audio.getNumSamples();
    const auto latency = latencySamples();
    const bool dryOnly = ! incoming && ! active;
    if (pedal) blend.setTargetValue(controls.pedalMix);
    if (!pedal && ! dryOnly && controls.gateEnabled)
        gate.process(audio);
    inputGain.setTargetValue(pedal ? gain(controls.drive) : gain(controls.inputDb));
    outputGain.setTargetValue(gain(pedal?controls.level:controls.outputDb));
    lowGain.setTargetValue(gain(pedal?controls.bass:controls.lowDb));
    highGain.setTargetValue(gain(pedal?controls.treble:controls.highDb));
    dcEnabled=controls.dcBlock.load();
    inputRef=controls.inputRef.load();
    outputRef=controls.outputRef.load();
    interfaceDb=controls.interfaceDbu.load();
    manualDb=controls.manualDbu.load();
    const bool paired=(active && active->right) || (incoming && incoming->right);
    const auto* target=incoming?incoming:active;
    const auto route=target && target->right ? controls.route.load() : CaptureRoute::sum;
    const float weight=route==CaptureRoute::sum?.5f:route==CaptureRoute::right?0.f:1.f;
    const float stereo=route==CaptureRoute::dual?1.f:0.f;
    if(initialRoute && !dryOnly) {
        leftWeight.setCurrentAndTargetValue(weight);
        stereoMix.setCurrentAndTargetValue(stereo);
        initialRoute=false;
    }
    leftWeight.setTargetValue(weight);
    stereoMix.setTargetValue(stereo);
    // Once used, keep the right network clocked to avoid replaying stale
    // recurrent state on re-entry. Mono-only sessions skip the extra inference.
    rightRunning=paired && (rightRunning || stereo>0);
    for(int i=0;i<count;++i) {
        float l=audio.getSample(0,i), r=audio.getSample(1,i);
        float w=leftWeight.getNextValue(), g=inputGain.getNextValue();
        float mono=w==.5f?(l+r)*.5f:std::lerp(r,l,w);
        scratch.setSample(0,i,mono*g);
        if(rightRunning) scratch.setSample(4,i,r*g);
    }
    // Align the initial dry-to-model fade with the converter's group delay.
    if ((!active || pedal) && latency > 0)
        for (int i = 0; i < count; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
                std::swap(audio.getWritePointer(ch)[i], delay.getWritePointer(ch)[cursor]);
            if (++cursor == latency)
                cursor = 0;
        }
    if (dryOnly)
        return;
    const bool haveActive = active && active->sampleRate == sampleRate;
    auto run=[&](Capture& c,int dst) {
        render(c,0,dst,count);
        if(rightRunning) {
            if(c.right) render(*c.right,4,dst+3,count);
            else scratch.copyFrom(dst+3,0,scratch,dst,0,count); // Mono side of a NAM/AIDA crossfade.
        }
    };
    float peak=0;
    if(haveActive) run(*active,2);
    if(incoming) run(*incoming,3);
    for(int i=0;i<count;++i) {
        const float t=fade.getNextValue();
        const float bass=lowGain.getNextValue(), treble=highGain.getNextValue();
        const float level=outputGain.getNextValue();
        const float amount=(haveActive?1.f:t)*blend.getNextValue();
        auto tone=[&](int pos,float& state) {
            const float old=haveActive?scratch.getSample(pos,i):0.f;
            const float next=incoming?scratch.getSample(pos+1,i):old;
            const float x=haveActive?std::lerp(old,next,t):next;
            state+=coefficient*(x-state);
            if(!std::isfinite(state) || std::abs(state)<1.e-30f) state=0;
            const float y=(bass==treble ? x*bass : state*bass+(x-state)*treble)*level;
            return std::isfinite(y)?y:0.f;
        };
        const float l=tone(2,low);
        const float r=rightRunning?std::lerp(l,tone(5,rightLow),stereoMix.getNextValue()):l;
        const float outL=amount==1.f?l:std::lerp(audio.getSample(0,i),l,amount);
        const float outR=amount==1.f?r:std::lerp(audio.getSample(1,i),r,amount);
        audio.setSample(0,i,outL);
        audio.setSample(1,i,outR);
        if(paired) peak=std::max(peak,std::max(std::abs(outL),std::abs(outR)));
    }
    if(paired && peak>controls.foundryPeak.load(std::memory_order_relaxed))
        controls.foundryPeak.store(peak,std::memory_order_relaxed);
    if (incoming && ! fade.isSmoothing())
    {
        retired.store(active, std::memory_order_release);
        active = std::exchange(incoming, nullptr);
    }
}
}
