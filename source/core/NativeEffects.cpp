#include "NativeEffects.h"
#include "Performance.h"
#include "Transpose.h"
#include "Ethereal.h"
#include "../dsp/Patina.h"
#include "../dsp/Halo.h"
#include "../dsp/Fracture.h"
#include "Silence.h"
#include "../dsp/Hush.h"
#include "../dsp/Twin.h"
#include "../dsp/Sculpt.h"
#include "../dsp/Ember.h"
#include "../dsp/Timber.h"
#include "../dsp/PowerAmp.h"

namespace rigx
{
namespace
{
using Audio = juce::AudioBuffer<float>;
using Settings = NativeSettings;
constexpr float twoPi = juce::MathConstants<float>::twoPi;

float gain(float db) { return juce::Decibels::decibelsToGain(db); }

struct Ramp : juce::SmoothedValue<float>
{
    void prepare(double rate, float value)
    {
        reset(rate, 0.02);
        setCurrentAndTargetValue(value);
    }
};

struct Pole
{
    float state[2] {};
    float low(int ch, float x, float amount)
    {
        return state[ch] += amount * (x - state[ch]);
    }
};

struct Squeeze final : SlotProcess
{
    explicit Squeeze(Settings& settings) : s(settings.squeeze),meter(settings.spatial.reduction) {}
    std::atomic<float>& meter;
    const Settings::Compressor& s;
    Ramp threshold, slope, attack, release, makeup, mix;
    float ms = 0, reduction = 0;

    float coefficient(float time) const { return -std::expm1(-ms / time); }
    void prepare(double rate, int) override
    {
        ms = float(1000 / rate);
        reduction = 0; meter=0;
        threshold.prepare(rate, s.threshold);
        slope.prepare(rate, 1 - 1 / s.ratio);
        attack.prepare(rate, coefficient(s.attack));
        release.prepare(rate, coefficient(s.release));
        makeup.prepare(rate, s.makeup);
        mix.prepare(rate, s.mix);
    }
    void process(Audio& audio) noexcept override
    {
        threshold.setTargetValue(s.threshold);
        slope.setTargetValue(1 - 1 / s.ratio);
        attack.setTargetValue(coefficient(s.attack));
        release.setTargetValue(coefficient(s.release));
        makeup.setTargetValue(s.makeup);
        mix.setTargetValue(s.mix);
        auto* l = audio.getWritePointer(0);
        auto* r = audio.getWritePointer(1);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const auto peak = std::max(std::abs(l[i]), std::abs(r[i]));
            const float over = juce::Decibels::gainToDecibels(peak) - threshold.getNextValue();
            const float knee = std::max(0.f, over + 4);
            const float target = slope.getNextValue() * (over >= 4 ? over : knee * knee / 16);
            const float a = attack.getNextValue();
            // Optical recovery slows after deeper compression.
            const float b = release.getNextValue() / (1 + 0.08f * reduction);
            reduction += (target - reduction) * (target > reduction ? a : b);
            const float g = std::lerp(1.f, gain(makeup.getNextValue() - reduction), mix.getNextValue());
            l[i] *= g;
            r[i] *= g;
        }
        meter=reduction;
    }
};

struct BigSqueeze final : SlotProcess
{
    explicit BigSqueeze(SpatialState& controls) : state(controls) {}
    SpatialState& state;
    juce::dsp::LinkwitzRileyFilter<float> lowSplit, highSplit, alignLow;
    Ramp lowHz, highHz, mix, output, delta;
    float ms=0, maxHz=0;
    struct Band {
        Ramp threshold, slope, attack, release, makeup, range, enabled, audible;
        float reduction=0, envelope=0, meter=0, fall=0;
        bool upward=false;
        float process(float left,float right,float blend) noexcept {
            const float peak=std::max(std::abs(left),std::abs(right));
            // A peak follower keeps upward gain from surging at zero crossings.
            envelope=std::max(peak,envelope*fall);
            const float level=juce::Decibels::gainToDecibels(upward?envelope:peak);
            const float over=(level-threshold.getNextValue())*(upward?-1.f:1.f);
            const float knee=std::max(0.f,over+3);
            const float amount=slope.getNextValue()*(over>=3 ? over : knee*knee/12);
            const float limit=range.getNextValue();
            // Fade the lift out at the noise floor and never boost more than 12 dB.
            const float lift=std::clamp((level+80.f)/15.f,0.f,1.f);
            const float target=upward ? -std::min({amount,limit,12.f})*lift : std::min(amount,limit);
            const float a=attack.getNextValue(), b=release.getNextValue();
            reduction+=(target-reduction)*(std::abs(target)>std::abs(reduction)?a:b);
            reduction=std::clamp(reduction,-std::min(limit,12.f),limit);
            const float active=enabled.getNextValue();
            meter=reduction*active;
            return std::lerp(1.f,gain(makeup.getNextValue()-reduction),blend*active);
        }
    } bands[3];

    float value(size_t offset) const noexcept {
        const auto i=bigSqueezeStart+offset;
        return spatialControls[i].value(state.params[i].load(),false);
    }
    void update(double rate=0) noexcept {
        auto set=[rate](Ramp& ramp,float x) {
            if(rate>0) ramp.prepare(rate,x);
            else ramp.setTargetValue(x);
        };
        set(delta,value(squeezeDelta-bigSqueezeStart));
        const bool soloed[]={value(21)>.5f,value(25)>.5f,value(29)>.5f};
        const bool solo=soloed[0] || soloed[1] || soloed[2];
        set(lowHz,std::min(maxHz,value(0)));
        set(highHz,std::min(maxHz,value(1)));
        for(size_t i=0;i<3;++i) {
            auto& b=bands[i];
            const auto j=2+5*i;
            set(b.threshold,value(j));
            set(b.slope,1-1/value(j+1));
            set(b.attack,-std::expm1(-ms/value(j+2)));
            set(b.release,-std::expm1(-ms/value(j+3)));
            set(b.makeup,value(j+4));
            const auto extra=19+4*i;
            set(b.range,value(extra));
            b.upward=value(extra+1)>.5f;
            set(b.audible,(!solo || soloed[i])?1.f:0.f);
            set(b.enabled,1-value(extra+3));
            if(rate>0) b.fall=std::exp(-ms/35.f);
        }
        set(mix,value(17)*.01f);
        set(output,gain(value(18)));
    }
    void prepare(double rate,int block) override {
        ms=float(1000/rate);
        maxHz=float(.45*rate);
        update(rate);
        for(auto* filter:{&lowSplit,&highSplit,&alignLow})
            filter->prepare({rate,juce::uint32(block),2});
        alignLow.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
        lowSplit.setCutoffFrequency(lowHz.getCurrentValue());
        highSplit.setCutoffFrequency(highHz.getCurrentValue());
        alignLow.setCutoffFrequency(highHz.getCurrentValue());
        resetTail();
    }
    void resetTail() noexcept override {
        lowSplit.reset(); highSplit.reset(); alignLow.reset();
        for(int i=0;i<3;++i) {
            bands[i].reduction=bands[i].meter=bands[i].envelope=0;
            state.bandReduction[i]=0;
        }
    }
    void process(Audio& audio) noexcept override {
        if(audio.getNumChannels()<2) return;
        update();
        auto* l=audio.getWritePointer(0);
        auto* r=audio.getWritePointer(1);
        for(int n=0;n<audio.getNumSamples();++n) {
            if(lowHz.isSmoothing()) lowSplit.setCutoffFrequency(lowHz.getNextValue());
            if(highHz.isSmoothing()) {
                const float hz=highHz.getNextValue();
                highSplit.setCutoffFrequency(hz);
                alignLow.setCutoffFrequency(hz);
            }
            float signal[3][2];
            for(int c=0;c<2;++c) {
                float upper;
                lowSplit.processSample(c,c?r[n]:l[n],signal[0][c],upper);
                highSplit.processSample(c,upper,signal[1][c],signal[2][c]);
                // Match the second crossover's phase on the bass path.
                signal[0][c]=alignLow.processSample(c,signal[0][c]);
            }
            // Blend inside each band so dry and compressed audio stay aligned.
            const float blend=mix.getNextValue(), trim=output.getNextValue();
            const float listen=delta.getNextValue();
            float left=0,right=0;
            for(int i=0;i<3;++i) {
                const float wet=bands[i].process(signal[i][0],signal[i][1],blend);
                // Difference against the phase-matched dry band, before output trim.
                const float g=bands[i].audible.getNextValue()*std::lerp(wet,1.f-wet,listen);
                left+=signal[i][0]*g;
                right+=signal[i][1]*g;
            }
            l[n]=left*trim; r[n]=right*trim;
        }
        for(int i=0;i<3;++i) state.bandReduction[i]=bands[i].meter;
    }
};

struct Lift final : SlotProcess
{
    explicit Lift(const Settings::Boost& controls) : s(controls) {}
    const Settings::Boost& s;
    Ramp level, tilt;
    Pole bass;
    float pivot = 0;
    void prepare(double rate, int) override
    {
        bass = {};
        pivot = 1 - std::exp(-twoPi * 800 / float(rate));
        level.prepare(rate, gain(s.level));
        tilt.prepare(rate, gain(s.tilt));
    }
    void process(Audio& audio) noexcept override
    {
        level.setTargetValue(gain(s.level));
        tilt.setTargetValue(gain(s.tilt));
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float g = level.getNextValue(), t = tilt.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = 2 * std::tanh(0.5f * audio.getSample(ch, i));
                const float low = bass.low(ch, x, pivot);
                audio.setSample(ch, i, g * (low / t + (x - low) * t));
            }
        }
    }
};

// Resonant band return, equivalent to the tuned branch of a gyrator EQ.
struct Resonator
{
    float g = 0, k = 0, norm = 0;
    float first[2] {}, second[2] {};
    Ramp amount;
    void prepare(double rate, float hz, float q, float db)
    {
        g = std::tan(juce::MathConstants<float>::pi * std::min(0.45f, hz / float(rate)));
        k = 1 / q;
        norm = 1 / (1 + g * (g + k));
        first[0] = first[1] = second[0] = second[1] = 0;
        amount.prepare(rate, gain(db) - 1);
    }
    float band(int ch, float x)
    {
        const float b = norm * (first[ch] + g * (x - second[ch]));
        first[ch] = 2 * b - first[ch];
        second[ch] += 2 * g * b;
        return k * b;
    }
};

struct Dirt final : SlotProcess
{
    using OS = juce::dsp::Oversampling<float>;
    struct Path
    {
        explicit Path(int stages) : os(2, stages, OS::filterHalfBandFIREquiripple, true, true) {}
        OS os;
        Audio output;
        void render(Audio& input, BuiltInType type, Ramp bias)
        {
            auto block = os.processSamplesUp(juce::dsp::AudioBlock<const float>(input));
            const auto factor = os.getOversamplingFactor();
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* data = block.getChannelPointer(ch);
                if (type == BuiltInType::velvet)
                {
                    auto channelBias = bias;
                    for (std::size_t i = 0; i < block.getNumSamples(); i += factor)
                    {
                        const float offset = 2 * channelBias.getNextValue() - 1;
                        const float idle = std::tanh(offset);
                        for (std::size_t j = i; j < i + factor; ++j)
                            data[j] = std::tanh(2.5f * (std::tanh(data[j] + offset) - idle));
                    }
                }
                else if (type == BuiltInType::verdant)
                    for (std::size_t i = 0; i < block.getNumSamples(); ++i)
                        data[i] = std::tanh(data[i]);
                else if (type == BuiltInType::yellowDrive)
                    for (std::size_t i = 0; i < block.getNumSamples(); ++i)
                    {
                        const float knee = data[i] < 0 ? 0.58f : 1.f;
                        data[i] = knee * std::tanh(data[i] / knee);
                    }
                else if (type == BuiltInType::chainsaw)
                    for (std::size_t i = 0; i < block.getNumSamples(); ++i)
                        data[i] = std::clamp(2.8f * std::tanh(data[i]), -0.9f, 0.9f);
                else
                    juce::FloatVectorOperations::clip(data, data, -1.f, 1.f, int(block.getNumSamples()));
            }
            auto out = juce::dsp::AudioBlock<float>(output).getSubBlock(0, input.getNumSamples());
            os.processSamplesDown(out);
        }
    };

    Dirt(BuiltInType kind, Settings& controls, int highStages = 2)
        : type(kind), s(controls.dirt(kind)), metal(controls.chainsaw), four(highStages)
    {
        // SlotProcessor queries latency before prepare(). JUCE computes the
        // fractional compensation during initProcessing, as in Ember.
        four.os.initProcessing(1);
    }
    BuiltInType type;
    const Settings::Dirt& s;
    const Settings::Metal& metal;
    Resonator bottom, bite;
    Path twice { 1 }, four;
    Audio padding;
    int cursor = 0, warmup = 0;
    bool high = false;
    Ramp drive, tone, level, bias, sag, quality;
    Pole bass, dc, treble, envelope;
    float scale = 0, pre = 0, blocker = 0, recovery = 0;
    int latencySamples() const noexcept override { return juce::roundToInt(four.os.getLatencyInSamples()); }
    float inputGain() const
    {
        const float range = type == BuiltInType::verdant || type == BuiltInType::yellowDrive ? 32.f
                          : type == BuiltInType::riot ? 42.f : 50.f;
        return gain(3 + range * s.drive);
    }
    float cutoff() const { return 1 - std::exp(-scale * 700 * std::pow(16.f, s.tone.load())); }
    void prepare(double rate, int size) override
    {
        for (auto* path : { &twice, &four })
        {
            path->os.initProcessing(size);
            path->output.setSize(2, size);
        }
        padding.setSize(2, latencySamples() - juce::roundToInt(twice.os.getLatencyInSamples()));
        padding.clear();
        cursor = warmup = 0;
        bass = dc = treble = envelope = {};
        scale = twoPi / float(rate);
        pre = 1 - std::exp(-scale * (type == BuiltInType::verdant ? 650 : type == BuiltInType::riot ? 140 : 45));
        if (type == BuiltInType::yellowDrive)
            pre = 1 - std::exp(-scale * 720);
        if (type == BuiltInType::chainsaw)
        {
            bottom.prepare(rate, 90, 2, metal.low);
            bite.prepare(rate, 1200, 2.4f, metal.colour);
        }
        blocker = 1 - std::exp(-scale * 18);
        recovery = 1 - std::exp(-scale * 4);
        drive.prepare(rate, inputGain());
        tone.prepare(rate, cutoff());
        level.prepare(rate, gain(s.level));
        bias.prepare(rate, s.bias);
        sag.prepare(rate, s.sag);
        high = s.fourX;
        quality.prepare(rate, high ? 1.f : 0.f);
    }
    void process(Audio& audio) noexcept override
    {
        if (audio.getNumSamples() == 0)
            return;
        drive.setTargetValue(inputGain());
        tone.setTargetValue(cutoff());
        level.setTargetValue(gain(s.level));
        bias.setTargetValue(s.bias);
        sag.setTargetValue(s.sag);
        if (type == BuiltInType::chainsaw)
        {
            bottom.amount.setTargetValue(gain(metal.low) - 1);
            bite.amount.setTargetValue(gain(metal.colour) - 1);
        }
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float g = drive.getNextValue(), depth = sag.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = audio.getSample(ch, i);
                const float low = bass.low(ch, x, pre);
                float y = g * (x - (type == BuiltInType::verdant ? 0.87f : 1.f) * low);
                if (type == BuiltInType::velvet)
                    y /= 1 + 10 * depth * envelope.low(ch, std::abs(x), recovery);
                audio.setSample(ch, i, y);
            }
        }
        // Match both FIR delays and refill the idle path before fading it in.
        if (high != s.fourX.load())
        {
            high = ! high;
            warmup = 2 * latencySamples();
        }
        const bool both = warmup > 0 || quality.isSmoothing();
        if (! high || both)
            twice.render(audio, type, bias);
        if (high || both)
            four.render(audio, type, bias);
        bias.skip(audio.getNumSamples());
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            if (warmup > 0 && --warmup == 0)
                quality.setTargetValue(high ? 1.f : 0.f);
            const float mix = quality.getNextValue(), lp = tone.getNextValue(), g = level.getNextValue();
            const float lowGain = bottom.amount.getNextValue(), highGain = bite.amount.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
            {
                float x = 0;
                if (! high || both)
                {
                    x = twice.output.getSample(ch, i);
                    if (padding.getNumSamples())
                        std::swap(x, padding.getWritePointer(ch)[cursor]);
                }
                if (high || both)
                    x = std::lerp(x, four.output.getSample(ch, i), mix);
                float ac = x - dc.low(ch, x, blocker);
                if (type == BuiltInType::chainsaw)
                    ac = 0.32f * (ac + lowGain * bottom.band(ch, ac) + highGain * bite.band(ch, ac));
                audio.setSample(ch, i, g * treble.low(ch, ac, lp));
            }
            if (++cursor >= padding.getNumSamples())
                cursor = 0;
        }
    }
};

struct StereoLine
{
    Audio buffer;
    int cursor = 0, valid = 0;
    float samplesPerMs = 0;
    void prepare(double rate, int maxMs)
    {
        samplesPerMs = float(rate / 1000);
        buffer.setSize(2, int(std::ceil(samplesPerMs * maxMs)) + 2);
        cursor = valid = 0;
    }
    float read(int ch, float ms) const
    {
        const float samples = std::max(1.f, ms * samplesPerMs);
        const int whole = int(samples);
        if (whole > valid)
            return 0;
        int i = cursor - whole;
        if (i < 0) i += buffer.getNumSamples();
        const auto* data = buffer.getReadPointer(ch);
        const float older = whole == valid ? 0.f : data[i == 0 ? buffer.getNumSamples() - 1 : i - 1];
        return std::lerp(data[i], older, samples - whole);
    }
    void advance()
    {
        if (valid < buffer.getNumSamples()) ++valid;
        if (++cursor == buffer.getNumSamples()) cursor = 0;
    }
};

struct Modulator final : SlotProcess
{
    Modulator(BuiltInType kind, const Settings& controls) : type(kind), s(controls) {}
    BuiltInType type;
    const Settings& s;
    StereoLine line;
    Pole input, reconstruction;
    float filter = 0, inverseRate = 0;
    float allpass[2][4] {}, feedback[2] {};
    double phase = 0;
    Ramp speed, depth, mix, spread, resonance, manual;

    double tailSeconds() const noexcept override
    {
        return type == BuiltInType::warmPhase || type == BuiltInType::jetFlange ? 1.0 : 0.05;
    }
    void update(double rate = 0)
    {
        auto set = [rate](Ramp& ramp, float value)
        {
            if (rate > 0) ramp.prepare(rate, value);
            else ramp.setTargetValue(value);
        };
        if (type == BuiltInType::dimension)
        {
            constexpr float hz[] { 0.18f, 0.25f, 0.32f, 0.41f };
            constexpr float ms[] { 0.35f, 0.55f, 0.8f, 1.05f };
            const int index = std::clamp(s.dimension.mode.load(), 1, 4) - 1;
            set(speed, hz[index]);
            set(depth, ms[index]);
            set(mix, s.dimension.mix);
            return;
        }
        const Settings::Modulation& m = type == BuiltInType::jetFlange ? s.jetFlange
                                    : type == BuiltInType::blueChorus ? s.blueChorus : s.warmPhase;
        set(speed, m.rate);
        set(depth, m.depth);
        set(resonance, m.resonance);
        if (type == BuiltInType::blueChorus)
        {
            set(mix, s.blueChorus.mix);
            set(spread, s.blueChorus.stereo ? 1.f : 0.f);
        }
        if (type == BuiltInType::jetFlange)
            set(manual, s.jetFlange.manual);
    }
    void prepare(double rate, int) override
    {
        inverseRate = float(1 / rate);
        // Two cascaded one-poles, one on each side of the delay.
        const float w = 1 - std::cos(twoPi * std::min(0.45f, 3800 * inverseRate));
        filter = std::sqrt(w * (w + 2)) - w;
        phase = 0;
        if (type != BuiltInType::warmPhase)
            line.prepare(rate, 24);
        resetTail();
        update(rate);
    }
    void resetTail() noexcept override
    {
        line.valid = 0;
        input = reconstruction = {};
        for (auto& channel : allpass) std::fill_n(channel, 4, 0.f);
        feedback[0] = feedback[1] = 0;
    }
    void process(Audio& audio) noexcept override
    {
        update();
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const float lfo = type == BuiltInType::blueChorus ? 1 - 4 * std::abs(float(phase) - 0.5f)
                                                              : std::sin(twoPi * float(phase));
            phase += speed.getNextValue() * inverseRate;
            phase -= std::floor(phase);
            const float d = depth.getNextValue(), wet = mix.getNextValue(), stereo = spread.getNextValue();
            const float fb = resonance.getNextValue(), centre = manual.getNextValue();
            const float mono = 0.5f * (audio.getSample(0, i) + audio.getSample(1, i));
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = audio.getSample(ch, i);
                const float sweep = ch == 0 ? lfo : -lfo;
                if (type == BuiltInType::warmPhase)
                {
                    const float hz = 650 * std::exp2(2.5f * d * sweep);
                    const float g = std::tan(juce::MathConstants<float>::pi * std::min(0.45f, hz * inverseRate));
                    const float a = (g - 1) / (g + 1);
                    const float b = std::sqrt(1 - a * a);
                    float y = x + fb * std::tanh(feedback[ch]);
                    // Normalised lattice keeps each moving all-pass energy bounded.
                    for (auto& state : allpass[ch])
                    {
                        const float out = a * y + b * state;
                        state = b * y - a * state;
                        y = out;
                    }
                    feedback[ch] = y;
                    audio.setSample(ch, i, std::lerp(x, y, 0.4f));
                    continue;
                }
                float dry = x, write = x, delayed = 0;
                if (type == BuiltInType::blueChorus)
                {
                    dry = write = std::lerp(mono, x, stereo);
                    delayed = line.read(ch, 7 + 3 * d * lfo);
                }
                else if (type == BuiltInType::dimension)
                {
                    // Opposing excursions cancel most pitch motion while preserving width.
                    delayed = 0.68f * line.read(ch, 16 + d * sweep)
                            + 0.32f * line.read(ch, 16 - d * sweep);
                }
                else
                {
                    const float travel = sweep < 0 ? centre - 0.5f : 12 - centre;
                    delayed = line.read(ch, centre + d * sweep * travel);
                    write += fb * std::tanh(delayed);
                }
                line.buffer.setSample(ch, line.cursor, input.low(ch, write, filter));
                float y = reconstruction.low(ch, delayed, filter);
                if (type == BuiltInType::blueChorus && ch == 1)
                    y *= 1 - 2 * stereo;
                audio.setSample(ch, i, std::lerp(dry, y, type == BuiltInType::jetFlange ? 0.5f : wet));
            }
            if (type != BuiltInType::warmPhase)
                line.advance();
        }
    }
};

template<class Dsp, size_t Offset, size_t Count>
struct SpatialNode final : SlotProcess
{
    SpatialState& state;
    Dsp dsp;
    template<class... Args>
    explicit SpatialNode(SpatialState& s,Args... args) : state(s),dsp(args...) {}
    void prepare(double rate,int block) override {
        if constexpr(Offset==97) dsp.display=&state.fracture;
        dsp.prepare(rate,block);
        if constexpr(requires { dsp.duck; }) dsp.duck.prepare(rate);
        if constexpr(Offset==59) state.held=false;
        if constexpr(Offset==66) {
            state.noiseDb=-120; state.suppressionDb=0; state.noiseStatus=0;
        }
    }
    void resetTail() noexcept override { dsp.reset(); if constexpr(requires { dsp.duck; }) dsp.duck.reset(); if constexpr(Offset==59) state.held=false; }
    int latencySamples() const noexcept override { return dsp.getLatencySamples(); }
    double tailSeconds() const noexcept override
    {
        // GraphEngine accounts for automated freeze and smear at query time.
        if constexpr (Offset==haloStart) return 4.; // Dark stage two RC decay, including automated entry.
        else if constexpr (Offset==powerAmpStart) return 0.5;
        else if constexpr (Offset==97) return 240.;
        else if constexpr (Offset==72) return 160.;
        else if constexpr (Offset==66) return 0;
        else if constexpr (Offset==59) return 0;
        else if constexpr (Offset==55) return .1;
        else if constexpr (Offset==28) return 0;
        else if constexpr (Offset==31) return .5;
        else if constexpr (Offset==43) return state.params[54]>=.5f?1.e9:60.;
        else if constexpr (Offset==0) return state.params[3]>=.5f ? 1.e9 : 60.25;
        else return Offset==10 ? 145. : 330.;
    }
    template<size_t... I> auto read(std::index_sequence<I...>) const noexcept
    {
        const bool wide=state.wide();
        return typename Dsp::Params{ spatialControls[Offset+I].value(state.params[Offset+I].load(),wide)... };
    }
    void process(Audio& audio) noexcept override
    {
        if(audio.getNumChannels()<2) return;
        auto n=size_t(audio.getNumSamples());
        auto params=read(std::make_index_sequence<Count>{});
        if constexpr(requires { dsp.duck; }) state.configure<spatialControls[Offset].type>(dsp.duck);
        if constexpr (Offset==haloStart) dsp.transport(state.hostBpm.load(),state.hostPpq,state.hasPpq);
        if constexpr (Offset==72 || Offset==97) dsp.hostBpm=state.hostBpm.load();
        if constexpr (Offset==59) if(state.momentary.load()) params.freeze=1;
        dsp.process({audio.getWritePointer(0),n},{audio.getWritePointer(1),n},params);
        if constexpr (Offset==66) {
            state.noiseStatus=int(dsp.status());
            state.noiseDb=dsp.noiseFloorDb();
            state.suppressionDb=dsp.suppressionDb();
        }
        if constexpr (Offset==59) state.held=dsp.holding();
        if constexpr (Offset==28) state.reduction=dsp.reductionDb();
    }
};

struct BucketDelay final : SlotProcess
{
    explicit BucketDelay(const Settings& controls) : s(controls.bucketDelay),state(controls.spatial) {}
    const SpatialState& state;
    Undertow duck;
    const Settings::Delay& s;
    StereoLine line;
    Pole first, second;
    Ramp mix, feedback, fade;
    float current = 0, next = 0, filter = 0;
    double tailSeconds() const noexcept override { return 41; } // 0.9 feedback, 600 ms, below -60 dB
    void resetTail() noexcept override
    {
        duck.reset();
        line.valid = 0;
        first = second = {};
    }
    void prepare(double rate, int) override
    {
        duck.prepare(rate);
        line.prepare(rate, 600);
        resetTail();
        filter = 1 - std::exp(-twoPi * 3300 / float(rate));
        current = next = s.milliseconds();
        fade.prepare(rate, 1);
        mix.prepare(rate, s.mix);
        feedback.prepare(rate, s.feedback);
    }
    void process(Audio& audio) noexcept override
    {
        state.configure<BuiltInType::bucketDelay>(duck);
        mix.setTargetValue(s.mix);
        feedback.setTargetValue(s.feedback);
        const float requested = s.milliseconds();
        // Keep both taps stationary during a fade. Start the latest queued
        // change on the first free sample, even in the middle of a host block.
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            if (requested != next && !fade.isSmoothing())
            {
                current = next;
                next = requested;
                fade.setCurrentAndTargetValue(0);
                fade.setTargetValue(1);
            }
            const float gainWet=duck.tick(audio.getSample(0,i),audio.getSample(1,i));
            const float wet = mix.getNextValue(), fb = feedback.getNextValue(), t = fade.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = audio.getSample(ch, i);
                const float echo = std::lerp(line.read(ch, current), line.read(ch, next), t);
                const float driven = std::tanh(x + fb * echo);
                line.buffer.setSample(ch, line.cursor, second.low(ch, first.low(ch, driven, filter), filter));
                audio.setSample(ch, i, std::lerp(x, gainWet*echo, wet));
            }
            line.advance();
        }
    }
};

struct Contour final : SlotProcess
{
    explicit Contour(const Settings::Eq& controls) : s(controls) {}
    const Settings::Eq& s;
    Ramp output;
    float scale = 0;

    // A topology-preserving state-variable filter supplies all five responses.
    struct Band
    {
        Ramp frequency, amplitude, damping, cut;
        struct State { float first = 0, second = 0; } state[2];
        void update(const Settings::Eq::Band& b, double rate = 0)
        {
            auto set = [rate](Ramp& ramp, float v)
            {
                if (rate > 0) ramp.prepare(rate, v);
                else ramp.setTargetValue(v);
            };
            set(frequency, b.hz);
            set(amplitude, gain(b.gain * 0.5f));
            set(damping, 1 / b.q);
            set(cut, b.cut ? 1.f : 0.f);
        }
        void apply(Audio& audio, int index, float scale)
        {
            const bool mid = index == 1 || index == 2;
            for (int i = 0; i < audio.getNumSamples(); ++i)
            {
                const float mode = cut.getNextValue();
                const float a = std::lerp(amplitude.getNextValue(), 1.f, mode);
                const float k = damping.getNextValue() / a;
                float g = std::tan(std::min(1.49f, frequency.getNextValue() * scale));
                if (! mid)
                    g *= index == 0 ? 1 / std::sqrt(a) : std::sqrt(a);
                const float norm = 1 / (1 + g * (g + k));
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto& z = state[ch];
                    const float x = audio.getSample(ch, i);
                    const float band = norm * (z.first + g * (x - z.second));
                    const float low = z.second + g * band;
                    z.first = 2 * band - z.first;
                    z.second = 2 * low - z.second;
                    const float high = x - k * band - low;
                    float y = x + (a * a - 1) * k * band;
                    if (! mid)
                    {
                        const float shelf = x + (a - 1) * k * band + (a * a - 1) * (index == 0 ? low : high);
                        y = std::lerp(shelf, index == 0 ? high : low, mode);
                    }
                    audio.setSample(ch, i, y);
                }
            }
        }
    } bands[4];
    void prepare(double rate, int) override
    {
        scale = juce::MathConstants<float>::pi / float(rate);
        output.prepare(rate, gain(s.output));
        for (int j = 0; j < 4; ++j)
        {
            bands[j] = {};
            bands[j].update(s.bands[j], rate);
        }
    }
    void process(Audio& audio) noexcept override
    {
        for (int j = 0; j < 4; ++j)
        {
            bands[j].update(s.bands[j]);
            bands[j].apply(audio, j, scale);
        }
        output.setTargetValue(gain(s.output));
        output.applyGain(audio, audio.getNumSamples());
    }
};
}

#if JUCE_UNIT_TESTS
// A separate test instance keeps the 8x experiment out of presets and shipping paths.
std::unique_ptr<SlotProcess> makeExperimentalDrive8x(BuiltInType type, NativeSettings& settings)
{
    return std::make_unique<Dirt>(type, settings, 3);
}
#endif

std::unique_ptr<SlotProcess> makeNativeEffect(BuiltInType type, NativeSettings& s)
{
    switch (type)
    {
        case BuiltInType::squeeze: return std::make_unique<Squeeze>(s);
        case BuiltInType::lift: return std::make_unique<Lift>(s.lift);
        case BuiltInType::contour: return std::make_unique<Contour>(s.contour);
        case BuiltInType::blueChorus:
        case BuiltInType::dimension:
        case BuiltInType::jetFlange:
        case BuiltInType::warmPhase: return std::make_unique<Modulator>(type, s);
        case BuiltInType::ambientFdnVerb: return std::make_unique<SpatialNode<spatial::AmbientFdnVerb,0,10>>(s.spatial);
        case BuiltInType::microPitchDelay: return std::make_unique<SpatialNode<spatial::MicroPitchDelay,10,10>>(s.spatial);
        case BuiltInType::crystalsReverseDelay: return std::make_unique<SpatialNode<spatial::CrystalsReverseDelay,20,8>>(s.spatial);
        case BuiltInType::ceiling: return std::make_unique<SpatialNode<spatial::Ceiling,28,3>>(s.spatial);
        case BuiltInType::flux: return std::make_unique<SpatialNode<spatial::Flux,31,12>>(s.spatial);
        case BuiltInType::powerAmp: return std::make_unique<SpatialNode<PowerAmp,powerAmpStart,11>>(s.spatial);
        case BuiltInType::timber: return std::make_unique<Timber>(s.spatial);
        case BuiltInType::ember: return std::make_unique<Ember>(s.spatial);
        case BuiltInType::sculpt: return std::make_unique<Sculpt>(s.spatial);
        case BuiltInType::twin: return std::make_unique<Twin>(s.spatial);
        case BuiltInType::bigSqueeze: return std::make_unique<BigSqueeze>(s.spatial);
        case BuiltInType::fracture: return std::make_unique<SpatialNode<Fracture,97,20>>(s.spatial);
        case BuiltInType::halo: return std::make_unique<SpatialNode<Halo,haloStart,15>>(s.spatial);
        case BuiltInType::patina: return std::make_unique<SpatialNode<Patina,72,25>>(s.spatial);
        case BuiltInType::silence:
            if(s.spatial.hush) return std::make_unique<Hush>(s.spatial);
            return std::make_unique<SpatialNode<spectral::Silence,66,6>>(s.spatial);
        case BuiltInType::ethereal: return std::make_unique<SpatialNode<spectral::Ethereal,59,7>>(s.spatial);
        case BuiltInType::transpose:
            return std::make_unique<SpatialNode<spectral::Transpose,55,4>>(s.spatial,
                s.spatial.detail?spectral::Transpose::Quality::Detail:spectral::Transpose::Quality::Live);
        case BuiltInType::nebula: return std::make_unique<SpatialNode<spatial::Nebula,43,12>>(s.spatial);
        case BuiltInType::bucketDelay: return std::make_unique<BucketDelay>(s);
        case BuiltInType::verdant:
        case BuiltInType::riot:
        case BuiltInType::velvet:
        case BuiltInType::yellowDrive:
        case BuiltInType::chainsaw: return std::make_unique<Dirt>(type, s);
        default: jassertfalse; return {};
    }
}
}
