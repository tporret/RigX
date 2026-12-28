#include "JamEngine.h"

namespace rigx
{
namespace
{
// Four 16-bit lanes, least significant bit first in each lane.
constexpr uint64_t groove(unsigned kick,unsigned snare,unsigned hats,unsigned perc)
{
    return kick | (uint64_t(snare)<<16) | (uint64_t(hats)<<32) | (uint64_t(perc)<<48);
}
constexpr uint64_t patterns[] {
    groove(0x0141,0x1010,0x5555,0x0000), groove(0x0505,0x1010,0x5555,0x4000),
    groove(0x2489,0x1010,0xdddd,0x0840), groove(0xefff,0x1010,0x5555,0x0101),
    groove(0x0481,0x1010,0x4545,0x2000), groove(0x0101,0x1010,0x1111,0x4444)
};
constexpr int quarters[] {4,3,3,6};
constexpr int beats[] {4,3,2,4};

// Keep all 16 pads editable. In triple time the third beat has eight
// subdivisions for turnarounds. Compound meters place triplets on the pulse.
uint64_t preset(int style,int meter)
{
    const auto original=patterns[style];
    if (meter==0) return original;
    uint64_t result=0;
    for (int lane=0;lane<4;++lane)
    {
        const int shift=lane*16;
        const auto bits=(original>>shift)&65535;
        if (meter==1)
        {
            result|=(bits&255)<<shift;
            for (int k=0;k<4;++k)
                if (bits&(uint64_t(1)<<(8+k))) result|=uint64_t(1)<<(shift+8+2*k);
        }
        else if (meter==2)
        {
            // Compress the backbeat into a two-pulse bar.
            if (lane==0 || lane==3) result|=(bits&255)<<shift;
        }
        else if (lane!=2) result|=bits<<shift;
    }
    if (meter==1) result|=uint64_t(1)<<24;
    if (meter==2) result|=groove(0,0x0100,0x4949,0);
    if (meter==3) result|=groove(0,0,0x7777,0);
    return result;
}

int stepAt(double fraction,int meter,int style)
{
    if (meter==1)
    {
        const double beat=fraction*3;
        return std::min(15,int(beat<2 ? beat*4 : 8+(beat-2)*8));
    }
    const double units=fraction*16;
    if (meter==2)
    {
        const int group=units>=8 ? 8 : 0;
        const double t=(units-group)*0.375;
        return group+std::min(7,int(t<2 ? t*3 : 6+(t-2)*2));
    }
    if (meter==3)
    {
        const int group=std::min(3,int(units/4))*4;
        const double t=(units-group)*0.75;
        return group+std::min(3,int(t<2 ? t : 2+(t-2)*2));
    }
    const double swing=style==1 ? 2.0/3.0 : style==4 ? 0.32 : 0.0;
    const int s=std::min(15,int(units));
    return s%4==2 && units-s<swing ? s-1 : s;
}
}

JamEngine::JamEngine()
{
    for (int i=0;i<Count;++i) settings[i]=specs[i].initial;
    for (auto& b:chart) b=0;
    selectStyle(0);
}

void JamEngine::selectStyle(int index)
{
    if (!juce::isPositiveAndBelow(index,6)) return;
    settings[Style]=index;
    pattern=preset(index,settings[Meter]);
}

void JamEngine::selectMeter(int index)
{
    if (!juce::isPositiveAndBelow(index,4)) return;
    const int style=settings[Style];
    const bool original=pattern==preset(style,settings[Meter]);
    settings[Meter]=index;
    if (original) pattern=preset(style,index);
}

juce::var JamEngine::snapshot() const
{
    auto* data=new juce::DynamicObject();
    for (int i=0;i<Count;++i) data->setProperty(specs[i].id,settings[i].load());
    juce::Array<juce::var> lanes;
    const auto mask=pattern.load();
    for (int i=0;i<4;++i) lanes.add(int((mask>>(16*i))&65535));
    data->setProperty("pattern",lanes);
    juce::Array<juce::var> bars;
    for (auto& b:chart) if (int x=b.load()) bars.add(x);
    if (!bars.isEmpty()) data->setProperty("chart",bars);
    return juce::var(data);
}

bool JamEngine::valid(const juce::var& v)
{
    if (!v.isObject()) return false;
    for (int i=0;i<Count;++i)
    {
        const auto& s=specs[i];
        if (i>=ChordView && !v.getDynamicObject()->hasProperty(s.id)) continue;
        const auto& n=v[s.id];
        if (!n.isInt() || int(n)<s.min || int(n)>s.max) return false;
    }
    if (v.getDynamicObject()->hasProperty("chart"))
    {
        auto* bars=v["chart"].getArray();
        if (!bars || bars->isEmpty() || bars->size()>jamchords::capacity) return false;
        for (auto& b:*bars) if (!b.isInt() || !jamchords::Bar::valid(int(b))) return false;
    }
    auto* lanes=v["pattern"].getArray();
    if (!lanes || lanes->size()!=4) return false;
    for (auto& n:*lanes) if (!n.isInt() || int(n)<0 || int(n)>65535) return false;
    return true;
}

void JamEngine::restore(const juce::var& v)
{
    if (!valid(v)) return;
    uint64_t mask=0;
    for (int i=0;i<4;++i) mask |= uint64_t(int(v["pattern"][i]))<<(16*i);
    for (int i=0;i<Count;++i) settings[i]=int(v.getProperty(specs[i].id,specs[i].initial));
    auto* bars=v["chart"].getArray();
    int index=0;
    for (auto& b:chart) { b=bars && index<bars->size()?int((*bars)[index]):0; ++index; }
    pattern=mask;
}

void JamEngine::prepare(double hz)
{
    rate=hz;
    running=false;
    counting=false;
    step=-1;
    barPhase=0;
    for (size_t i=0;i<2;++i) room[i].resize(size_t(std::max(1.,hz*(i ? 0.043 : 0.031))));
    gain.reset(hz,0.008);
    gain.setCurrentAndTargetValue(0);
}

void JamEngine::schedule(PreAmpLooper& loop,int n) noexcept
{
    loop.setBarClock(false,-1);
    if (!playing.load() || rate<=0)
    {
        if (running)
        {
            running=false;
            counting=false;
            step=-1;
            barPhase=0;
        }
        return;
    }
    const bool starting=!running;
    if (starting)
    {
        running=true;
        intro=settings[CountIn]!=0;
        following=false;
        phase=0;
        bar=0;
        previous=clickBeat=-1;
        sounds={};
        filled={};
        cursor={};
        lastNoise=0;
        gain.setCurrentAndTargetValue(0);
    }
    genre=settings[Style];
    meter=settings[Meter];
    energy=settings[Energy];
    complexity=settings[Complexity];
    grid=pattern.load();
    gain.setTargetValue(float(settings[Volume])/100.f);
    const bool master=loop.syncMode==PreAmpLooper::SyncMode::DrumsFirst;
    tempo=(!master && loop.isPlaying() && loop.getEstimatedBpm()>0)
        ? loop.getEstimatedBpm() : double(settings[Bpm].load());
    const double duration=rate*60.0*quarters[meter]/tempo;
    phase*=duration/period;
    period=duration;
    if (master && loop.isActive() && loop.quantize)
    {
        const int next=starting && !intro ? 0 : std::max(0,int(std::ceil(period-phase-1.e-7)));
        loop.setBarClock(true,next<n ? next : -1);
    }
}

void JamEngine::hit(Voice v,float velocity) noexcept
{
    constexpr float frequencies[] {52,182,6900,6200,2840,3210,640,1150};
    constexpr float times[] {0.088f,0.056f,0.019f,0.115f,0.205f,0.32f,0.055f,0.015f};
    const float tone=genre==4 ? 0.85f : genre==3 ? 1.12f : 1.f;
    const float seconds=times[v]*(genre==3 && v==Kick ? 0.54f : 1.f);
    const float unit=juce::MathConstants<float>::twoPi/float(rate);
    sounds[v]={velocity,std::exp(-1.f/(seconds*float(rate))),0,
               frequencies[v]*unit*tone,v==Kick ? 115.f*unit : 0.f};
    if (v==Closed) sounds[Open].amplitude=0;
}

void JamEngine::trigger(int s) noexcept
{
    const auto has=[&](int lane) {return (grid & (uint64_t(1)<<(lane*16+s)))!=0;};
    const bool pulse=meter==2 ? s%8==0 : meter==1 ? (s==0 || s==4 || s==8) : s%4==0;
    const float accent=pulse ? 1.f : s%2==0 ? 0.81f : 0.62f;
    const bool fill=complexity>=55 && (bar+1)%(complexity>=80 ? 4 : 8)==0 && s>=12;
    if (has(0)) hit(Kick,0.52f*accent);
    if (has(1)) hit(Snare,0.36f);
    else if (fill) hit(Snare,0.17f+0.04f*float(s-12));
    else if (complexity>=32 && (s==7 || (s==15 && complexity>=45))) hit(Snare,0.095f);
    if (has(2))
    {
        const auto cymbal=energy>=85 && s==0 && bar%4==0 ? Crash : energy>=70 ? Ride
                         : energy>=40 && (meter==2 ? s%8==6 : s%4==2) ? Open : Closed;
        hit(cymbal,accent*(0.07f+0.001f*float(energy)));
    }
    if (has(3) || (fill && s%2==1)) hit(Perc,0.15f*accent);
}

float JamEngine::synth() noexcept
{
    random=random*1664525u+1013904223u;
    const float noise=float(random>>8)/8388608.f-1.f;
    const float bright=(noise-lastNoise)*0.65f;
    lastNoise=noise;
    float sum=0;
    for (int i=0;i<Voices;++i)
    {
        auto& v=sounds[size_t(i)];
        if (v.amplitude<0.00001f) continue;
        const float t=v.phase;
        float sample=0;
        switch(i)
        {
            case Kick: sample=std::sin(t); break;
            case Snare: sample=0.65f*noise+0.35f*std::sin(t); break;
            case Closed: case Open: sample=bright; break;
            case Ride: case Crash:
                sample=bright*(i==Ride ? 0.45f : 0.9f)+0.24f*(std::sin(t)+std::sin(t*1.413f));
                break;
            case Perc: sample=0.6f*std::sin(t)+0.4f*std::sin(1.63f*t); break;
            case Click: sample=std::sin(t); break;
        }
        sum+=v.amplitude*sample;
        v.amplitude*=v.decay;
        v.phase+=v.increment+v.sweep;
        v.sweep*=0.997f;
    }
    return sum;
}

void JamEngine::mixAfterGraph(juce::AudioBuffer<float>& audio,const PreAmpLooper& loop) noexcept
{
    if (!running) return;
    const int n=audio.getNumSamples();
    const bool follow=loop.syncMode==PreAmpLooper::SyncMode::LooperFirst && loop.isPlaying()
                     && loop.getLoopLengthSamples()>0 && loop.getEstimatedBpm()>0;
    const int length=loop.getLoopLengthSamples();
    int pos=0;
    if (follow)
    {
        // Looper publishes the NEXT frame after the graph renders this chunk.
        pos=(juce::roundToInt(double(loop.getPlayheadNormalized())*length)-n%length+length)%length;
        tempo=loop.getEstimatedBpm();
        period=rate*60.0*quarters[meter]/tempo;
    }
    effectiveBpm=tempo;
    const float send=float(settings[Room])*0.0025f;
    auto* left=audio.getWritePointer(0);
    auto* right=audio.getWritePointer(1);
    for (int j=0;j<n;++j)
    {
        if (phase>=period-1.e-7)
        {
            phase=std::max(0.,phase-period);
            if (intro) { intro=false; bar=0; }
            else ++bar;
            previous=-1;
        }
        if (follow && !intro && (!following || pos==0))
        {
            bar=unsigned(double(pos)/period);
            phase=double(pos)-double(bar)*period;
            previous=phase>=1.0 ? stepAt((phase-1.0)/period,meter,genre) : -1;
        }
        following=follow && !intro;
        if (intro)
        {
            const int b=int(phase*beats[meter]/period);
            if (b!=clickBeat) { hit(Click,b ? 0.3f : 0.5f); clickBeat=b; }
        }
        else
        {
            const int s=stepAt(phase/period,meter,genre);
            if (s!=previous) { trigger(s); previous=s; }
        }
        const float direct=synth(), level=gain.getNextValue();
        for (size_t c=0;c<2;++c)
        {
            auto& line=room[c];
            auto& k=cursor[c];
            const float echo=filled[c]<int(line.size()) ? 0.f : line[k];
            if (filled[c]<int(line.size())) ++filled[c];
            line[k]=direct+echo*0.38f;
            if (++k==line.size()) k=0;
            (c ? right : left)[j]+=level*(direct+send*echo);
        }
        ++phase;
        if (follow && ++pos==length) pos=0;
    }
    counting=intro;
    step=previous;
    barPhase=following && pos==0 ? 0.0 : std::fmod(phase/period,1.);
}
}
