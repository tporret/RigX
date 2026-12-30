#pragma once
#include "../core/NativeEffects.h"

namespace rigx {
struct Twin final : SlotProcess {
    explicit Twin(SpatialState& s) : state(s) {}
    SpatialState& state;
    struct Voice {
        float delay=0, previous=0, fade=1, drift=0, speed=0, goal=0;
        float level=1, accent=0, low=0;
        int untilDrift=0, untilAttack=0;
    };
    std::array<Voice,3> voices{};
    std::vector<float> history;
    juce::SmoothedValue<float> width, mix, tone, quad;
    float ms=0, fall=0, decay=0, pole=0, fast=0, slow=0;
    int head=0, lockout=0;
    unsigned seed=17;
    float randomSigned() noexcept {
        seed=1664525u*seed+1013904223u;
        return float(seed>>8)/8388608.f-1.f;
    }
    float param(int i) const noexcept { return state.params[twinStart+i].load(); }
    int mode() const noexcept { return juce::roundToInt(4*param(0)); }
    double tailSeconds() const noexcept override { return .1; }
    void prepare(double rate,int) override {
        ms=float(rate*.001);
        history.resize(size_t(rate*.1)+4);
        fall=std::exp(-1.f/(ms*5));
        decay=std::exp(-1.f/(ms*18));
        pole=1-std::exp(-9.f/ms);
        for(auto* p:{&width,&mix,&tone,&quad}) p->reset(rate,.015);
        resetTail();
    }
    void resetTail() noexcept override {
        std::fill(history.begin(),history.end(),0.f);
        voices={};
        head=lockout=0;
        fast=slow=0;
        seed=17;
        width.setCurrentAndTargetValue(param(5));
        tone.setCurrentAndTargetValue(2*param(6)-1);
        mix.setCurrentAndTargetValue(param(7));
        quad.setCurrentAndTargetValue(mode()==3?1.f:0.f);
    }
    float tap(float samples) const noexcept {
        int i=head-int(samples);
        if(i<0) i+=int(history.size());
        return std::lerp(history[i],history[i?i-1:int(history.size())-1],samples-int(samples));
    }
    void process(juce::AudioBuffer<float>& audio) noexcept override {
        if(audio.getNumChannels()<2 || history.empty()) return;
        // Minimum lag, adjustable lag, performance scatter and pick emphasis.
        struct Style { float minimum, span, scatter, pick; };
        constexpr Style styles[]={{6,19,1,1},{3,10,.55f,1.35f},{11,30,1.4f,1},
                                  {5,18,1,1},{5,14,.55f,.55f}};
        const int m=mode();
        const auto style=styles[m];
        const float lag=style.minimum+style.span*(1-param(1));
        const float variation=style.scatter*param(2), attack=style.pick*param(4);
        const float pitch=std::exp2(param(3)/60.f)-1;
        width.setTargetValue(param(5));
        tone.setTargetValue(2*param(6)-1);
        mix.setTargetValue(param(7));
        quad.setTargetValue(m==3?1.f:0.f);
        auto* l=audio.getWritePointer(0);
        auto* r=audio.getWritePointer(1);
        for(int i=0;i<audio.getNumSamples();++i) {
            const float x=history[head]=.5f*(l[i]+r[i]);
            fast=std::max(std::abs(x),fast*fall);
            slow+=(fast-slow)*(.04f/ms);
            if(lockout>0) --lockout;
            const bool pick=!lockout && fast>.001f+1.6f*slow;
            if(pick) lockout=int(42*ms);
            const float colour=tone.getNextValue(), q=quad.getNextValue();
            float takes[3]{};
            for(int k=0;k<3;++k) {
                auto& v=voices[k];
                // Crossfade between fixed timing offsets to avoid pitch dives on new notes.
                const float base=lag+9*k;
                if(!v.delay) v.previous=v.delay=base*ms;
                if(pick || (v.fade>=1 && std::abs(v.delay-base*ms)>ms*(.25f+variation*base*.25f))) {
                    v.previous=v.delay;
                    v.delay=ms*base*(1+.25f*variation*randomSigned());
                    v.fade=0;
                    v.level=1+.11f*variation*randomSigned();
                    if(pick) v.untilAttack=std::max(1,int(v.delay+v.drift));
                }
                if(v.untilAttack>0 && --v.untilAttack==0)
                    v.accent=attack*(.32f*randomSigned()+(m==1?.12f:0.f));
                v.accent*=decay;
                // Independent bounded tape-speed changes on sustained notes.
                if(--v.untilDrift<=0) {
                    v.goal=randomSigned();
                    v.untilDrift=int(ms*(125+65*randomSigned()));
                }
                v.speed+=(pitch*v.goal-v.speed)*(.06f/ms);
                v.drift=std::clamp(v.drift+v.speed-v.drift*(.01f/ms),-1.5f*ms,1.5f*ms);
                v.fade=std::min(1.f,v.fade+.5f/ms);
                const float y=std::lerp(tap(v.previous+v.drift),tap(v.delay+v.drift),v.fade);
                v.low+=pole*(y-v.low);
                takes[k]=(y+colour*(y-v.low))*(v.level+v.accent);
            }
            if(++head==int(history.size())) head=0;
            const float balance=mix.getNextValue(), spread=width.getNextValue();
            const float a=std::lerp(x,takes[1],q*std::min(balance,.5f));
            const float b=std::lerp(takes[0],takes[2],q*.5f);
            const float mid=(1-balance)*a+balance*b;
            const float side=spread*std::min(balance,1-balance)*(a-b);
            const float drySide=(l[i]-r[i])*.5f*std::max(0.f,1-2*balance);
            l[i]=mid+side+drySide;
            r[i]=mid-side-drySide;
        }
    }
};
}
