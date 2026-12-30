#pragma once
#include "FilterSection.h"
#include "../core/NativeEffects.h"

namespace rigx {
struct Sculpt final : SlotProcess {
    explicit Sculpt(SpatialState& s): state(s) {}
    SpatialState& state;
    using Section=FilterSection;
    struct Band {
        Section filter, detector;
        float hz=0,k=0,gain=0,threshold=0,range=0,attack=0,release=0;
        float peak=0,cut=0,weight=0;
    };
    Band bands[8]{};
    Section hp,lp;
    float rate=48000, hpHz=0,lpHz=0,hpMix=0,lpMix=0,trim=1;
    float inPower=0,outPower=0,hold=0,slew=0,powerRate=0,trimRate=0;
    float value(int i) const {
        auto j=sculptStart+i;
        return spatialControls[j].value(state.params[j].load(),false);
    }
    float tangent(float hz) const {
        return std::tan(juce::MathConstants<float>::pi*std::min(.47f,hz/rate));
    }
    float coefficient(float ms) const { return -std::expm1(-1000.f/(rate*ms)); }
    void prepare(double sr,int) override {
        rate=float(sr);
        hold=1-coefficient(20);
        slew=coefficient(5);
        powerRate=coefficient(300);
        trimRate=coefficient(400);
        resetTail();
    }
    void resetTail() noexcept override {
        hp={}; lp={}; inPower=outPower=0; trim=1;
        hpHz=value(64); lpHz=value(65);
        hpMix=hpHz>20; lpMix=lpHz<19999;
        for(int i=0;i<8;++i) {
            auto& b=bands[i];
            b={}; b.hz=value(i*8); b.k=1/value(i*8+2); b.gain=value(i*8+1);
            state.sculptCut[i]=0;
        }
        state.sculptTrim=0;
    }
    void process(juce::AudioBuffer<float>& audio) noexcept override {
        if(audio.getNumChannels()<2) return;
        juce::ScopedNoDenormals guard;
        float hz[8],k[8],gain[8];
        for(int i=0;i<8;++i) {
            auto& b=bands[i]; int j=i*8;
            hz[i]=value(j); k[i]=1/value(j+2); gain[i]=value(j+1);
            b.threshold=value(j+4); b.range=value(j+3)>.5f?value(j+5):0;
            b.attack=coefficient(value(j+6)); b.release=coefficient(value(j+7));
        }
        const float high=value(64),low=value(65);
        const bool compensate=value(66)>.5f;
        const int listen=state.audition.load(), solo=listen?listen:juce::roundToInt(value(67));
        auto channels=audio.getArrayOfWritePointers();
        for(int n=0;n<audio.getNumSamples();++n) {
            if(n%16==0) {
                const float step=std::min(1.f,slew*std::min(16,audio.getNumSamples()-n));
                hpHz+=step*(high-hpHz); lpHz+=step*(low-lpHz);
                hp.tune(tangent(hpHz),1.414214f); lp.tune(tangent(lpHz),1.414214f);
                for(int i=0;i<8;++i) {
                    auto& b=bands[i];
                    b.hz+=step*(hz[i]-b.hz); b.k+=step*(k[i]-b.k);
                    b.filter.tune(tangent(b.hz),b.k);
                    b.detector.tune(b.filter.g,b.k);
                }
            }
            hpMix+=slew*(float(high>20)-hpMix); lpMix+=slew*(float(low<19999)-lpMix);
            float dry[2],x[2],listenMix[2]{},wetWeight=1;
            float in=0,out=0;
            for(int c=0;c<2;++c) {
                float y=channels[c][n];
                in+=y*y;
                y=std::lerp(y,hp.run(c,y,1),hpMix);
                dry[c]=x[c]=std::lerp(y,lp.run(c,y,2),lpMix);
            }
            for(int i=0;i<8;++i) {
                auto& b=bands[i];
                const float l=b.detector.run(0,dry[0]), r=b.detector.run(1,dry[1]);
                b.weight+=slew*(float(solo==i+1)-b.weight);
                wetWeight-=b.weight;
                listenMix[0]+=b.weight*l; listenMix[1]+=b.weight*r;
                b.peak=std::max(b.peak*hold,std::max(std::abs(l),std::abs(r)));
                float target=0;
                if(b.range>0)
                    target=std::clamp(.75f*(juce::Decibels::gainToDecibels(b.peak)-b.threshold),0.f,b.range);
                b.cut+=(target>b.cut?b.attack:b.release)*(target-b.cut);
                b.gain+=slew*(gain[i]-b.gain);
                const float delta=juce::Decibels::decibelsToGain(b.gain-b.cut)-1;
                for(int c=0;c<2;++c) x[c]+=delta*b.filter.run(c,x[c]);
            }
            out=x[0]*x[0]+x[1]*x[1];
            inPower+=powerRate*(in-inPower); outPower+=powerRate*(out-outPower);
            // Linked, slow and bounded so a narrow cut cannot trigger a large makeup boost.
            float goal=compensate && inPower>1.e-8f
                ? std::sqrt(std::clamp(inPower/std::max(outPower,1.e-10f),.25f,4.f)):1.f;
            trim+=(compensate?trimRate:slew)*(goal-trim);
            for(int c=0;c<2;++c) channels[c][n]=wetWeight*trim*x[c]+listenMix[c];
        }
        for(int i=0;i<8;++i) state.sculptCut[i]=bands[i].cut;
        state.sculptTrim=juce::Decibels::gainToDecibels(trim);
    }
};
}
