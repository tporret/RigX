#pragma once
#include "../core/NativeEffects.h"

namespace rigx {
struct Ember final : SlotProcess {
    explicit Ember(SpatialState& s):state(s) {}
    SpatialState& state;
    using Audio=juce::AudioBuffer<float>;
    using Ramp=juce::SmoothedValue<float>;
    using OS=juce::dsp::Oversampling<float>;
    enum Circuit { clean,tape,tube,transformer,hard,british,germanium,fuzz,silicon,exciter,soft,fold };
    static constexpr Circuit choices[3][5]={{clean,tape,tube,transformer,hard},
        {tube,british,germanium,fuzz,silicon},{tape,exciter,soft,clean,fold}};
    static float shape(Circuit mode,float x) noexcept {
        switch(mode) {
            case clean: return x;
            case tape: return std::tanh(x);
            case tube: return std::tanh(x+.22f)-.21651806f;
            case transformer: return x/std::sqrt(1+x*x);
            case hard: return std::clamp(x,-1.f,1.f);
            case british: return std::tanh(1.65f*std::atan(x)*(.85f+.15f*std::tanh(x)));
            case germanium: return x/(1+std::abs(x)*(x>0?1.55f:.85f));
            case fuzz: return std::tanh(3.5f*x);
            case silicon: return std::clamp(x,-.68f,.68f);
            case exciter: return x+.55f*(std::sqrt(x*x+.01f)-.1f);
            case soft: { float y=std::clamp(x,-1.f,1.f); return y-y*y*y/3; }
            case fold: return 1-std::abs(std::remainder(x-1,4.f));
        }
        return x;
    }
    struct Band {
        Ramp drive,tone,level,mix,comp,active,audible,transition;
        Circuit old=clean,mode=clean;
        float dc[2]{},bass[2]{},envelope=0,reference=0,processed=0,match=1;
        float colour(Circuit circuit,float sample,float boost) const {
            return circuit==clean ? sample*boost : shape(circuit,sample*boost);
        }
    } bands[3];
    struct Path {
        explicit Path(int stages):os(6,stages,OS::filterHalfBandFIREquiripple,true,true) {
            // JUCE computes integer-delay compensation at init. The graph asks
            // for latency before prepare(), so prime both paths at construction.
            os.initProcessing(1);
        }
        OS os;
        Audio result,pad;
        int pos=0;
        int latency() const {return juce::roundToInt(os.getLatencyInSamples());}
        void render(Ember& e,int count) {
            auto block=os.processSamplesUp(juce::dsp::AudioBlock<const float>(e.split).getSubBlock(0,count));
            const int factor=int(os.getOversamplingFactor());
            for(int ch=0;ch<6;++ch) {
                auto& b=e.bands[ch/2];
                auto* p=block.getChannelPointer(ch);
                for(int n=0;n<count;++n) {
                    float drive=e.motion.getSample(ch/2,n),fade=e.motion.getSample(3+ch/2,n);
                    for(int k=0;k<factor;++k,++p) {
                        float wet=b.colour(b.mode,*p,drive);
                        if(fade<1) wet=std::lerp(b.colour(b.old,*p,drive),wet,fade);
                        // Only the nonlinear difference traverses the FIR return path.
                        *p=wet-*p;
                    }
                }
            }
            auto out=juce::dsp::AudioBlock<float>(result).getSubBlock(0,count);
            os.processSamplesDown(out);
            if(pad.getNumSamples()>0) for(int n=0;n<count;++n) {
                for(int ch=0;ch<6;++ch)
                    std::swap(result.getWritePointer(ch)[n],pad.getWritePointer(ch)[pos]);
                pos=(pos+1)%pad.getNumSamples();
            }
        }
    } twice{1},four{2};
    int latencySamples() const noexcept override {return four.latency();}
    juce::dsp::LinkwitzRileyFilter<float> low,high,align;
    Ramp lo,hi,mix,quality,matching;
    Audio split,motion,delay;
    float rate=0,attack=0,release=0,power=0,speed=0,dcRate=0;
    int cursor=0,warmup=0;
    bool highQuality=false;
    float value(int i) const {
        auto j=emberStart+i;
        return spatialControls[j].value(state.params[j],false);
    }
    void update(bool init) {
        auto set=[&](Ramp& r,float v) {
            if(init) { r.reset(rate,.015); r.setCurrentAndTargetValue(v); }
            else r.setTargetValue(v);
        };
        set(lo,std::min(rate*.4f,value(0)));
        set(hi,std::min(rate*.45f,value(1)));
        bool next=value(2)>.5f;
        if(init) { highQuality=next; set(quality,float(next)); }
        else if(next!=highQuality) { highQuality=next; warmup=2*latencySamples(); }
        set(matching,value(3)); set(mix,value(4)*.01f);
        const bool solo=value(11) || value(19) || value(27);
        for(int i=0;i<3;++i) {
            auto& b=bands[i];
            int j=5+8*i;
            auto mode=choices[i][juce::roundToInt(value(j))];
            if(init) { b.mode=b.old=mode; set(b.transition,1); }
            else if(mode!=b.mode) {
                b.old=b.mode; b.mode=mode;
                b.transition.setCurrentAndTargetValue(0); b.transition.setTargetValue(1);
            }
            set(b.drive,juce::Decibels::decibelsToGain(value(j+1)));
            // Start at a conservative trim before the first stereo power estimate.
            if(init) b.match=1/b.drive.getCurrentValue();
            set(b.tone,value(j+2)*.01f);
            set(b.level,juce::Decibels::decibelsToGain(value(j+3)));
            set(b.mix,value(j+4)*.01f); set(b.comp,value(j+5)*.01f);
            set(b.audible,!solo?1.f:value(j+6)); set(b.active,1-value(j+7));
        }
    }
    void prepare(double sr,int block) override {
        rate=float(sr);
        auto coeff=[&](float ms){return -std::expm1(-1000.f/(ms*rate));};
        attack=coeff(4); release=coeff(95); power=coeff(180); speed=coeff(220); dcRate=coeff(24);
        for(auto* p:{&twice,&four}) {
            p->os.initProcessing(block);
            p->result.setSize(6,block);
            p->pad.setSize(6,latencySamples()-p->latency());
        }
        split.setSize(6,block); motion.setSize(6,block); delay.setSize(6,latencySamples());
        for(auto* f:{&low,&high,&align}) f->prepare({sr,juce::uint32(block),2});
        align.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
        resetTail();
    }
    void resetTail() noexcept override {
        for(auto& b:bands) b=Band{};
        update(true);
        low.setCutoffFrequency(lo.getCurrentValue());
        high.setCutoffFrequency(hi.getCurrentValue()); align.setCutoffFrequency(hi.getCurrentValue());
        low.reset(); high.reset(); align.reset(); delay.clear(); cursor=warmup=0;
        for(auto* p:{&twice,&four}) {p->os.reset(); p->pad.clear(); p->pos=0;}
    }
    void process(Audio& audio) noexcept override {
        if(audio.getNumChannels()<2 || !split.getNumSamples()) return;
        juce::ScopedNoDenormals guard;
        update(false);
        for(int n=0;n<audio.getNumSamples();n+=split.getNumSamples())
            render(audio,n,std::min(split.getNumSamples(),audio.getNumSamples()-n));
    }
    void render(Audio& audio,int offset,int count) noexcept {
        for(int n=0;n<count;++n) {
            if(lo.isSmoothing()) low.setCutoffFrequency(lo.getNextValue());
            if(hi.isSmoothing()) {
                float hz=hi.getNextValue(); high.setCutoffFrequency(hz); align.setCutoffFrequency(hz);
            }
            for(int c=0;c<2;++c) {
                float l,m,h,upper;
                low.processSample(c,audio.getSample(c,offset+n),l,upper);
                high.processSample(c,upper,m,h);
                split.setSample(c,n,align.processSample(c,l));
                split.setSample(2+c,n,m); split.setSample(4+c,n,h);
            }
            for(int i=0;i<3;++i) {
                motion.setSample(i,n,bands[i].drive.getNextValue());
                motion.setSample(i+3,n,bands[i].transition.getNextValue());
            }
        }
        const bool both=warmup>0 || quality.isSmoothing();
        if(!highQuality || both) twice.render(*this,count);
        if(highQuality || both) four.render(*this,count);
        const float poles[]={lo.getCurrentValue()*.6f,std::sqrt(lo.getCurrentValue()*hi.getCurrentValue()),hi.getCurrentValue()*2};
        float toneRate[3];
        for(int i=0;i<3;++i) toneRate[i]=-std::expm1(-juce::MathConstants<float>::twoPi*poles[i]/rate);
        for(int n=0;n<count;++n) {
            if(warmup>0 && --warmup==0) quality.setTargetValue(float(highQuality));
            const float q=quality.getNextValue(),global=mix.getNextValue(),automatic=matching.getNextValue();
            float sum[2]{};
            for(int i=0;i<3;++i) {
                auto& b=bands[i];
                float dry[2],wet[2],in=0,out=0,peak=0;
                const float tone=b.tone.getNextValue();
                for(int c=0;c<2;++c) {
                    int ch=2*i+c;
                    dry[c]=delay.getSample(ch,cursor);
                    delay.setSample(ch,cursor,split.getSample(ch,n));
                    float delta=both?std::lerp(twice.result.getSample(ch,n),four.result.getSample(ch,n),q)
                                    :(highQuality?four:twice).result.getSample(ch,n);
                    b.dc[c]+=dcRate*(delta-b.dc[c]);
                    const float x=dry[c]+delta-b.dc[c];
                    b.bass[c]+=toneRate[i]*(x-b.bass[c]);
                    wet[c]=x+.8f*tone*(x-2*b.bass[c]);
                    peak=std::max(peak,std::abs(dry[c]));
                    in+=dry[c]*dry[c]; out+=wet[c]*wet[c];
                }
                b.envelope+=(peak>b.envelope?attack:release)*(peak-b.envelope);
                const float compression=1/std::sqrt(1+12*b.comp.getNextValue()*std::max(0.f,b.envelope-.08f));
                b.reference+=power*(in-b.reference); b.processed+=power*(out-b.processed);
                if(b.reference>1.e-9f) {
                    float target=std::sqrt(std::clamp(b.reference/std::max(1.e-12f,b.processed),.0001f,4.f));
                    b.match+=speed*(target-b.match);
                }
                const float trim=std::lerp(1.f,b.match,automatic)*compression;
                const float blend=b.mix.getNextValue(),level=b.level.getNextValue();
                const float active=global*b.active.getNextValue(),audible=b.audible.getNextValue();
                for(int c=0;c<2;++c) {
                    float y=level*std::lerp(dry[c],wet[c]*trim,blend);
                    sum[c]+=audible*std::lerp(dry[c],y,active);
                }
            }
            for(int c=0;c<2;++c) audio.setSample(c,offset+n,sum[c]);
            cursor=(cursor+1)%delay.getNumSamples();
        }
    }
};
}
