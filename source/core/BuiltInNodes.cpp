#include "BuiltInNodes.h"
#include "SpatialControls.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>

namespace rigx
{
namespace
{
void initialise(juce::SmoothedValue<float>& smoother, double rate, float value)
{
    smoother.reset(rate, 0.02);
    smoother.setCurrentAndTargetValue(value);
}
}

void GateNode::prepare(double rate, int)
{
    samplesPerMs = static_cast<float>(rate / 1000.0);
    detector = 1.0f - std::exp(-1.0f / (2.0f * samplesPerMs));
    channels = {};
}

void GateNode::process(juce::AudioBuffer<float>& audio) noexcept
{
    const auto& key = controls.inputTap.load() ? input : audio;
    const bool linked = controls.stereoLink.load(), rms = controls.rms.load();
    const float threshold = juce::Decibels::decibelsToGain(controls.thresholdDb.load());
    const int hold = juce::roundToInt(samplesPerMs * juce::jlimit(0.0f, 5000.0f, controls.holdMs.load()));
    const auto rate = [this](float ms)
    {
        return ms <= 0 ? 1.0f : 1.0f - std::exp(-1.0f / (ms * samplesPerMs));
    };
    const float attack = rate(controls.attackMs.load()), release = rate(controls.releaseMs.load());
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        float power[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = key.getSample(ch, i);
            auto& mean = channels[ch].power;
            mean += detector * (x * x - mean);
            power[ch] = rms ? mean : x * x;
        }
        if (linked)
            power[0] = power[1] = std::max(power[0], power[1]);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& c = channels[ch];
            const bool above = power[ch] >= threshold * threshold;
            if (above)
                c.remaining = hold;
            const bool open = above || c.remaining > 0;
            if (! above && c.remaining > 0)
                --c.remaining;
            c.gain += open ? attack * (1.0f - c.gain) : -release * c.gain;
            audio.setSample(ch, i, audio.getSample(ch, i) * c.gain);
        }
    }
    controls.reductionDb.store(-juce::Decibels::gainToDecibels(
        std::min(channels[0].gain,channels[1].gain),-90.f),std::memory_order_relaxed);
}

juce::Result IRLoaderNode::load(const juce::File& a, const juce::File& b)
{
    using Convolution = juce::dsp::Convolution;
    juce::WavAudioFormat wav;
    for (int i = 0; i < 2; ++i)
    {
        const auto& file = i == 0 ? a : b;
        auto stream = file.createInputStream();
        if (! stream)
            return juce::Result::fail("Cannot open cabinet IR: " + file.getFullPathName());
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(stream.release(), true));
        if (! reader || reader->numChannels < 1 || reader->numChannels > 2
            || reader->sampleRate <= 0 || reader->lengthInSamples < 1
            || reader->lengthInSamples > std::numeric_limits<int>::max() / 8)
            return juce::Result::fail("Invalid mono/stereo WAV: " + file.getFileName());
        juce::AudioBuffer<float> samples(static_cast<int>(reader->numChannels),
                                         static_cast<int>(reader->lengthInSamples));
        if (! reader->read(&samples, 0, samples.getNumSamples(), 0, true, true))
            return juce::Result::fail("Cannot decode IR: " + file.getFileName());
        ir[i].loadImpulseResponse(std::move(samples), reader->sampleRate, Convolution::Stereo::yes,
                                  Convolution::Trim::no, Convolution::Normalise::no);
    }
    return juce::Result::ok();
}

float IRLoaderNode::Filter::coefficient(float hz) const
{
    const float g = std::tan(juce::jlimit(0.0f, 1.55f, scale * hz));
    return g / (1.0f + g);
}

void IRLoaderNode::Filter::prepare(double rate, float hz)
{
    scale = juce::MathConstants<float>::pi / static_cast<float>(rate);
    state[0] = state[1] = 0;
    initialise(pole, rate, coefficient(hz));
    initialise(mix, rate, hz > 0 ? 1.0f : 0.0f);
}

void IRLoaderNode::Filter::apply(juce::AudioBuffer<float>& audio, float hz, bool high) noexcept
{
    mix.setTargetValue(hz > 0 ? 1.0f : 0.0f);
    if (hz > 0)
        pole.setTargetValue(coefficient(hz));
    else if (! mix.isSmoothing())
        return;
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const float k = pole.getNextValue(), wet = mix.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = audio.getSample(ch, i);
            const float step = k * (x - state[ch]);
            const float low = state[ch] + step;
            state[ch] = low + step;
            audio.setSample(ch, i, std::lerp(x, high ? x - low : low, wet));
        }
    }
}

void IRLoaderNode::prepare(double rate, int size)
{
    scratch.setSize(2, size);
    dry.setSize(2, size);
    initialise(cabinetMix, rate, controls.captureIncludesCab ? 0.0f : 1.0f);
    for (auto& engine : ir)
        engine.prepare({ rate, static_cast<juce::uint32>(size), 2 });
    initialise(blend, rate, juce::jlimit(0.0f, 1.0f, controls.blend.load()));
    initialise(polarityA, rate, controls.invertA ? -1.0f : 1.0f);
    initialise(polarityB, rate, controls.invertB ? -1.0f : 1.0f);
    preHP.prepare(rate, controls.preHP);
    preLP.prepare(rate, controls.preLP);
    postHP.prepare(rate, controls.postHP);
    postLP.prepare(rate, controls.postLP);
}

void IRLoaderNode::resetTail() noexcept
{
    // A bypass pauses rendering. Discard pending reflections before the next
    // enabled block, without changing IR offsets, filter settings or polarity.
    for (auto& engine : ir)
        engine.reset();
    for (auto* filter : { &preHP, &preLP, &postHP, &postLP })
        filter->state[0] = filter->state[1] = 0.f;
}

void IRLoaderNode::process(juce::AudioBuffer<float>& audio) noexcept
{
    cabinetMix.setTargetValue(controls.captureIncludesCab ? 0.0f : 1.0f);
    if (! cabinetMix.isSmoothing() && cabinetMix.getCurrentValue() == 0.0f)
        return;
    if (cabinetMix.isSmoothing())
        for (int ch = 0; ch < 2; ++ch)
            dry.copyFrom(ch, 0, audio, ch, 0, audio.getNumSamples());
    blend.setTargetValue(juce::jlimit(0.0f, 1.0f, controls.blend.load()));
    polarityA.setTargetValue(controls.invertA ? -1.0f : 1.0f);
    polarityB.setTargetValue(controls.invertB ? -1.0f : 1.0f);
    preHP.apply(audio, controls.preHP, true);
    preLP.apply(audio, controls.preLP, false);
    juce::dsp::AudioBlock<float> a(audio);
    auto b = juce::dsp::AudioBlock<float>(scratch).getSubBlock(0, a.getNumSamples());
    b.copyFrom(a);
    ir[0].process(juce::dsp::ProcessContextReplacing<float>(a));
    ir[1].process(juce::dsp::ProcessContextReplacing<float>(b));
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const float t = blend.getNextValue();
        const float ga = (1.0f - t) * polarityA.getNextValue(), gb = t * polarityB.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
            audio.setSample(ch, i, ga * audio.getSample(ch, i) + gb * scratch.getSample(ch, i));
    }
    postHP.apply(audio, controls.postHP, true);
    postLP.apply(audio, controls.postLP, false);
    if (cabinetMix.isSmoothing())
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float wet = cabinetMix.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
                audio.setSample(ch, i, std::lerp(dry.getSample(ch, i), audio.getSample(ch, i), wet));
        }
    // The fully dry early return above keeps this a one-time reset.
    if (!cabinetMix.isSmoothing() && cabinetMix.getCurrentValue() == 0.f)
        resetTail();
}

juce::Result IRReverbNode::load(const juce::File& file)
{
    juce::WavAudioFormat wav;
    auto stream=file.createInputStream();
    std::unique_ptr<juce::AudioFormatReader> reader(stream?wav.createReaderFor(stream.release(),true):nullptr);
    if (!reader || reader->numChannels<1 || reader->numChannels>2 || reader->sampleRate<8000
        || reader->sampleRate>384000 || reader->lengthInSamples<1
        || reader->lengthInSamples>reader->sampleRate*30)
        return juce::Result::fail("Choose a mono or stereo WAV impulse up to 30 seconds.");
    int n=int(reader->lengthInSamples);
    juce::AudioBuffer<float> samples(int(reader->numChannels),n);
    if (!reader->read(&samples,0,n,0,true,true))
        return juce::Result::fail("Cannot read "+file.getFileName());
    duration=n/reader->sampleRate;
    double energy=0;
    for (int c=0;c<samples.getNumChannels();++c)
    {
        double sum=0;
        for (int i=0;i<n;++i)
        {
            double x=samples.getSample(c,i);
            sum+=x*x;
        }
        if (!std::isfinite(sum)) return juce::Result::fail("Invalid IR samples.");
        energy=std::max(energy,sum);
    }
    if (energy<1.e-15) return juce::Result::fail("The impulse is silent.");
    samples.applyGain(float(1/std::sqrt(energy)));
    // Full L/R, then damped L/R. Preserve each stereo channel independently.
    for (int i=0;i<4;++i)
    {
        juce::AudioBuffer<float> mono(1,n);
        mono.copyFrom(0,0,samples,(i%2)%samples.getNumChannels(),0,n);
        if (i>=2)
            for (int j=0;j<n;++j) mono.setSample(0,j,mono.getSample(0,j)*float(std::exp(-12.0*j/n)));
        lanes[i].loadImpulseResponse(std::move(mono),reader->sampleRate,Engine::Stereo::no,
                                     Engine::Trim::no,Engine::Normalise::no);
    }
    return juce::Result::ok();
}

void IRReverbNode::prepare(double rate,int size)
{
    duck.prepare(rate);
    for (auto& lane:lanes) lane.prepare({rate,juce::uint32(size),1});
    dry.setSize(2,size);
    early.setSize(2,size);
    ring.setSize(2,int(rate*0.25)+3);
    samplesPerMs=float(rate/1000);
    initialise(input,rate,juce::Decibels::decibelsToGain(controls.input.load()));
    initialise(output,rate,juce::Decibels::decibelsToGain(controls.level.load()));
    initialise(mix,rate,controls.mix);
    initialise(delay,rate,controls.delay*samplesPerMs);
    initialise(decay,rate,controls.decay);
    hp.prepare(rate,controls.lowCut);
    lp.prepare(rate,controls.highCut);
    resetTail();
}

void IRReverbNode::resetTail() noexcept
{
    duck.reset();
    // The tail FFT runs every 512 samples. Discard a different amount of
    // leading silence per lane to stagger work without delaying the signal.
    early.clear();
    for (int i=0;i<4;++i)
    {
        lanes[i].reset();
        for (int left=i*partition/4;left>0 && early.getNumSamples()>0;)
        {
            const int n=std::min(left,early.getNumSamples());
            auto zeros=juce::dsp::AudioBlock<float>(early).getSingleChannelBlock(0).getSubBlock(0,size_t(n));
            lanes[i].process(juce::dsp::ProcessContextReplacing<float>(zeros));
            left-=n;
        }
    }
    ring.clear();
    cursor=0;
    for (auto* filter:{&hp,&lp}) filter->state[0]=filter->state[1]=0;
}

void IRReverbNode::process(juce::AudioBuffer<float>& audio) noexcept
{
    if(spatial) spatial->configure<BuiltInType::irReverb>(duck);
    int n=audio.getNumSamples(),length=ring.getNumSamples();
    input.setTargetValue(juce::Decibels::decibelsToGain(controls.input.load()));
    output.setTargetValue(juce::Decibels::decibelsToGain(controls.level.load()));
    mix.setTargetValue(controls.mix);
    delay.setTargetValue(juce::jlimit(0.f,250.f,controls.delay.load())*samplesPerMs);
    decay.setTargetValue(controls.decay);
    for (int i=0;i<n;++i)
    {
        float d=delay.getNextValue(),gain=input.getNextValue();
        int a=(cursor+length-int(d))%length,b=(a+length-1)%length;
        for (int c=0;c<2;++c)
        {
            float x=audio.getSample(c,i);
            dry.setSample(c,i,x);
            ring.setSample(c,cursor,x*gain);
            audio.setSample(c,i,std::lerp(ring.getSample(c,a),ring.getSample(c,b),d-int(d)));
        }
        cursor=(cursor+1)%length;
    }
    juce::dsp::AudioBlock<float> a(audio);
    auto b=juce::dsp::AudioBlock<float>(early).getSubBlock(0,a.getNumSamples());
    b.copyFrom(a);
    for (int i=0;i<4;++i)
    {
        auto channel=(i<2?a:b).getSingleChannelBlock(size_t(i%2));
        lanes[i].process(juce::dsp::ProcessContextReplacing<float>(channel));
    }
    for (int i=0;i<n;++i)
    {
        float t=decay.getNextValue();
        for (int c=0;c<2;++c) audio.setSample(c,i,std::lerp(early.getSample(c,i),audio.getSample(c,i),t));
    }
    hp.apply(audio,controls.lowCut,true);
    lp.apply(audio,controls.highCut,false);
    for (int i=0;i<n;++i)
    {
        float t=mix.getNextValue(),gain=output.getNextValue()*duck.tick(dry.getSample(0,i),dry.getSample(1,i));
        for (int c=0;c<2;++c) audio.setSample(c,i,std::lerp(dry.getSample(c,i),gain*audio.getSample(c,i),t));
    }
}

BuiltInNode::BuiltInNode(const juce::String& name, const BusesProperties& buses)
    : AudioProcessor(buses), nodeName(name) {}

const juce::String BuiltInNode::getName() const { return nodeName; }

bool BuiltInNode::isBusesLayoutSupported(const BusesLayout& layout) const
{
    for (bool in : { true, false })
        for (int bus = 0; bus < getBusCount(in); ++bus)
            if (layout.getChannelSet(in, bus) != juce::AudioChannelSet::stereo())
                return false;
    return true;
}

BuiltInNode::BusesProperties BuiltInNode::routingBuses(int inputs, int outputs)
{
    BusesProperties buses;
    for (int i = 0; i < inputs; ++i)
        buses = buses.withInput("Input " + juce::String(i + 1), juce::AudioChannelSet::stereo());
    for (int i = 0; i < outputs; ++i)
        buses = buses.withOutput("Output " + juce::String(i + 1), juce::AudioChannelSet::stereo());
    return buses;
}

SplitterNode::SplitterNode(const RoutingSettings& s, int n)
    : BuiltInNode("Splitter", routingBuses(1, n)), settings(s), width(n) {}

void SplitterNode::prepareToPlay(double rate, int size)
{
    const auto& controls = settings.split;
    for (int p = 0; p < width; ++p)
        initialise(mono[p], rate, settings.paths[p].mono ? 1.f : 0.f);
    maxHz = static_cast<float>(rate * 0.49);
    filter.prepare({ rate, static_cast<juce::uint32>(size), 2 });
    initialise(cutoff, rate, juce::jlimit(10.0f, maxHz, controls.frequencyHz.load()));
    filter.setCutoffFrequency(cutoff.getCurrentValue());
    initialise(crossover, rate, width == 2 && controls.enabled && controls.mode == SplitMode::crossover ? 1.0f : 0.0f);
}

void SplitterNode::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    const auto& controls = settings.split;
    cutoff.setTargetValue(juce::jlimit(10.0f, maxHz, controls.frequencyHz.load()));
    crossover.setTargetValue(width == 2 && controls.enabled && controls.mode == SplitMode::crossover ? 1.0f : 0.0f);
    if (width == 2 && controls.enabled && controls.mode == SplitMode::leftRight)
    {
        // Duplicate each take inside its own bus before any mono fold or capture.
        audio.copyFrom(2, 0, audio, 1, 0, audio.getNumSamples());
        audio.copyFrom(3, 0, audio, 1, 0, audio.getNumSamples());
        audio.copyFrom(1, 0, audio, 0, 0, audio.getNumSamples());
        if (crossover.getCurrentValue() != 0.f) filter.reset();
        crossover.setCurrentAndTargetValue(0.f);
        return;
    }
    if (! crossover.isSmoothing() && crossover.getCurrentValue() == 0.0f)
    {
        for (int ch = 2; ch < width * 2; ++ch)
            audio.copyFrom(ch, 0, audio, ch % 2, 0, audio.getNumSamples());
    }
    else
    {
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            if (cutoff.isSmoothing())
                filter.setCutoffFrequency(cutoff.getNextValue());
            const float wet = crossover.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = audio.getSample(ch, i);
                float low, high;
                filter.processSample(ch, x, low, high);
                audio.setSample(ch, i, std::lerp(x, low, wet));
                audio.setSample(ch + 2, i, std::lerp(x, high, wet));
            }
        }
        if (crossover.getCurrentValue() == 0.0f)
            filter.reset();
    }
    for (int p = 0; p < width; ++p)
    {
        auto& amount = mono[p];
        amount.setTargetValue(settings.paths[p].mono ? 1.f : 0.f);
        if (! amount.isSmoothing() && amount.getCurrentValue() == 0.f)
            continue;
        auto* left = audio.getWritePointer(2 * p);
        auto* right = audio.getWritePointer(2 * p + 1);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float difference = (right[i] - left[i]) * 0.5f * amount.getNextValue();
            left[i] += difference;
            right[i] -= difference;
        }
    }
}

MixerNode::MixerNode(const RoutingSettings& s, int n)
    : BuiltInNode("Mixer", routingBuses(n, 1)), settings(s), width(n) {}

void MixerNode::updateGains()
{
    if (! settings.mixerEnabled)
    {
        for (auto& gain : gains)
            gain.setTargetValue(1.f / float(width));
        return;
    }
    for (int i = 0; i < width; ++i)
    {
        const auto& p = settings.paths[i];
        mono[i].setTargetValue(p.mono ? 1.f : 0.f);
        const float g = p.level * juce::jlimit(0.0f, 1.0f, p.blend.load()) * (p.invert ? -1.0f : 1.0f);
        const float pan = juce::jlimit(-1.0f, 1.0f, p.pan.load());
        gains[2 * i].setTargetValue(g * (1.0f - std::max(0.0f, pan)));
        gains[2 * i + 1].setTargetValue(g * (1.0f + std::min(0.0f, pan)));
    }
}

void MixerNode::prepareToPlay(double rate, int)
{
    updateGains();
    for (auto& gain : gains)
        initialise(gain, rate, gain.getTargetValue());
    for (auto& m : mono)
        initialise(m, rate, m.getTargetValue());
}

void MixerNode::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    updateGains();
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        float left = 0, right = 0;
        for (int p = 0; p < width; ++p)
        {
            const float l = audio.getSample(2 * p, i), r = audio.getSample(2 * p + 1, i);
            const float difference = (r - l) * 0.5f * mono[p].getNextValue();
            left += (l + difference) * gains[2 * p].getNextValue();
            right += (r - difference) * gains[2 * p + 1].getNextValue();
        }
        audio.setSample(0, i, left);
        audio.setSample(1, i, right);
    }
}
}
