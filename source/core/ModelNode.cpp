#include "ModelNode.h"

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
    delete pending.exchange(next.release(), std::memory_order_acq_rel);
}

void ModelNode::prepare(double rate, int size)
{
    sampleRate = rate;
    blend.reset(rate,0.01);
    blend.setCurrentAndTargetValue(pedal?controls.pedalMix.load():1.f);
    scratch.setSize(4, size);
    delay.clear();
    cursor = 0;
    gate.prepare(rate, size);
    low = 0;
    coefficient = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * 800.0f / static_cast<float>(rate));
    for (auto* smoother : { &inputGain, &outputGain, &highGain, &lowGain })
        smoother->reset(rate, 0.01);
    inputGain.setCurrentAndTargetValue(pedal ? gain(controls.drive) : gain(controls.inputDb) * gain(controls.interfaceDbu - 12.0f));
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

void ModelNode::render(Capture& capture, float* output, int count) noexcept
{
    auto* input = scratch.getWritePointer(1);
    juce::FloatVectorOperations::copyWithMultiply(input, scratch.getReadPointer(0),
                                                  gain(12.0f - capture.inputLevelDbu), count);
    for (int start = 0; start < count; start += capture.blockSize)
        capture.render(input + start, output + start, std::min(count - start, capture.blockSize));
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
    inputGain.setTargetValue(pedal ? gain(controls.drive) : gain(controls.inputDb) * gain(controls.interfaceDbu - 12.0f));
    outputGain.setTargetValue(gain(pedal?controls.level:controls.outputDb));
    lowGain.setTargetValue(gain(pedal?controls.bass:controls.lowDb));
    highGain.setTargetValue(gain(pedal?controls.treble:controls.highDb));
    for (int i = 0; i < count; ++i)
        scratch.setSample(0, i, (audio.getSample(0, i) + audio.getSample(1, i)) * 0.5f * inputGain.getNextValue());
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
    if (haveActive)
        render(*active, scratch.getWritePointer(2), count);
    if (incoming)
        render(*incoming, scratch.getWritePointer(3), count);
    for (int i = 0; i < count; ++i)
    {
        const float t = fade.getNextValue();
        const float old = haveActive ? scratch.getSample(2, i) : 0.0f;
        const float next = incoming ? scratch.getSample(3, i) : old;
        const float x = haveActive ? std::lerp(old, next, t) : next;
        low += coefficient * (x - low);
        const float y = (low * lowGain.getNextValue() + (x - low) * highGain.getNextValue())
                        * outputGain.getNextValue();
        const float amount=(haveActive?1.f:t)*blend.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
            audio.setSample(ch, i, std::lerp(audio.getSample(ch, i), y, amount));
    }
    if (incoming && ! fade.isSmoothing())
    {
        retired.store(active, std::memory_order_release);
        active = std::exchange(incoming, nullptr);
    }
}
}
