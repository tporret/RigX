#pragma once
#include "../core/NativeEffects.h"

namespace rigx {
// Causal complementary bands. Subtracting successive low passes makes the
// unity-gain sum exactly the input, without an FFT, lookahead or a dry delay.
struct Hush final : SlotProcess {
    explicit Hush(SpatialState& s):state(s) {}
    SpatialState& state;
    struct Band {
        float envelope=0, floor=.0005f, profile=0, gain=1;
        double capture=0;
    };
    Band bands[4];
    float poles[3]{}, memory[2][3]{};
    float rate=48000, fall=0, rise=0, down=0, up=0, track=0, slowRate=0;
    float peak=0, slow=0, sustain=0, gateGain=1, activity=0;
    int pickHold=0,gateHold=0;
    bool learning=false,profiled=false;
    int64_t captured=0;
    juce::SmoothedValue<float> mix,delta;
    float step(float ms) const { return -std::expm1(-1000.f/(rate*ms)); }
    float value(size_t i) const { return spatialControls[i].value(state.params[i].load(),false); }
    void prepare(double sr,int) override {
        rate=float(sr);
        const float hz[]={160,1100,4800};
        for(int i=0;i<3;++i) poles[i]=-std::expm1(-juce::MathConstants<float>::twoPi*hz[i]/rate);
        fall=1-step(18); rise=step(1.2f); down=step(180); up=step(800);
        track=step(65); slowRate=step(32);
        mix.reset(sr,.01); delta.reset(sr,.005);
        for(auto& b:bands) b={};
        profiled=false;
        resetTail();
    }
    void resetTail() noexcept override {
        for(auto& ch:memory) for(auto& v:ch) v=0;
        for(auto& b:bands) { b.gain=1; b.envelope=0; b.capture=0; }
        learning=false; captured=0;
        peak=slow=sustain=activity=0;
        gateGain=1; pickHold=gateHold=0;
        mix.setCurrentAndTargetValue(value(70)*.01f);
        delta.setCurrentAndTargetValue(value(hushStart+3));
        state.noiseDb=-120; state.suppressionDb=0; state.noiseStatus=0;
    }
    void process(juce::AudioBuffer<float>& audio) noexcept override {
        if(audio.getNumChannels()<2 || !audio.getNumSamples()) return;
        juce::ScopedNoDenormals guard;
        const bool learn=value(66)>.5f;
        if(learn!=learning) {
            if(learn) {
                captured=0;
                for(auto& b:bands) b.capture=0;
            } else if(captured>=rate*.05f) {
                for(auto& b:bands) b.profile=std::max(1.e-6f,float(std::sqrt(b.capture/captured))*1.6f);
                profiled=true;
            }
            learning=learn;
        }
        const bool fixed=profiled && value(71)>.5f;
        const float reduction=juce::Decibels::decibelsToGain(-value(67));
        const float sensitivity=juce::Decibels::decibelsToGain(value(68));
        const float close=step(12+value(69)*1.25f);
        const float gateDb=value(hushStart);
        const float threshold=gateDb<=-90?0:juce::Decibels::decibelsToGain(gateDb);
        const float protect=value(hushStart+1)*.01f, ring=value(hushStart+2)*.01f;
        const float sustainFall=1-step(35+ring*480);
        mix.setTargetValue(value(70)*.01f); delta.setTargetValue(value(hushStart+3));
        float floorSum=0;
        double inputEnergy=0,outputEnergy=0;
        auto samples=audio.getArrayOfWritePointers();
        for(int n=0;n<audio.getNumSamples();++n) {
            float parts[4][2];
            for(int c=0;c<2;++c) {
                const float x=samples[c][n];
                float previous=0;
                for(int j=0;j<3;++j) {
                    auto& low=memory[c][j];
                    low+=poles[j]*(x-low);
                    parts[j][c]=low-previous;
                    previous=low;
                }
                parts[3][c]=x-previous;
            }
            const float magnitude=std::max(std::abs(samples[0][n]),std::abs(samples[1][n]));
            const bool pick=magnitude>std::max(.004f,slow*2.6f) && magnitude>peak*1.15f;
            peak=std::max(magnitude,peak*fall);
            slow+=slowRate*(peak-slow);
            if(pick) pickHold=int(rate*.018f);
            if(peak>.025f) sustain=1;
            else sustain*=sustainFall;
            if(peak>=threshold) gateHold=int(rate*(.015f+.09f*ring));
            else if(gateHold>0) --gateHold;
            const float tail=ring*sustain;
            const float gateTarget=gateHold>0 || learn?1.f:tail;
            gateGain+=close*(gateTarget-gateGain);
            if(gateTarget>gateGain) gateGain=gateTarget;
            // Freeze the upward noise estimate during strong notes and their decay.
            activity+=track*(peak-activity);
            const bool quiet=activity<.022f && sustain<.25f && !pickHold;
            float removed[2]{};
            floorSum=0;
            for(int j=0;j<4;++j) {
                auto& b=bands[j];
                const float a=std::max(std::abs(parts[j][0]),std::abs(parts[j][1]));
                b.envelope=std::max(a,b.envelope*fall);
                if(learn) b.capture+=double(a)*a;
                if(quiet && !learn) {
                    float goal=std::clamp(b.envelope,1.e-6f,.025f);
                    b.floor+=(goal<b.floor?down:up)*(goal-b.floor);
                }
                const float noise=fixed?b.profile:b.floor;
                floorSum+=noise*noise;
                const float ratio=b.envelope/(noise*sensitivity+1.e-8f);
                float open=std::clamp((ratio-1.f)*.35f,0.f,1.f);
                open=open*open*(3-2*open);
                open=std::max(open,tail);
                const float target=learn?1.f:std::lerp(reduction,1.f,open);
                b.gain+=(target>b.gain?rise:close)*(target-b.gain);
                if(pickHold && !learn) b.gain=std::max(b.gain,protect);
                for(int c=0;c<2;++c) removed[c]+=(1-b.gain)*parts[j][c];
            }
            if(learn) ++captured;
            if(pickHold>0) --pickHold;
            const float wet=mix.getNextValue(),listen=delta.getNextValue();
            for(int c=0;c<2;++c) {
                const float x=samples[c][n];
                const float y=std::lerp(x,(x-removed[c])*gateGain,wet);
                samples[c][n]=std::lerp(y,x-y,listen);
                inputEnergy+=x*x; outputEnergy+=y*y;
            }
        }
        state.noiseDb=juce::Decibels::gainToDecibels(std::sqrt(floorSum),-120.f);
        state.noiseStatus=learning?1:fixed?2:0;
        state.suppressionDb=inputEnergy>1.e-14?float(std::clamp(10*std::log10(inputEnergy/std::max(1.e-20,outputEnergy)),0.,96.)):0.f;
    }
};
}
