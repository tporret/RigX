#pragma once
#include "../core/NativeEffects.h"
#include "FilterSection.h"

namespace rigx {
struct Timber final : SlotProcess {
    explicit Timber(SpatialState& s):state(s) {}
    SpatialState& state;
    // Voicings for coupled cavity and soundboard resonances, not measured IRs.
    struct Voice {float cavity,board,box,piezo,warmth,presence;};
    static constexpr Voice profiles[]={
        {96,194,420,2450,.60f,-.08f},   // Dreadnought
        {119,232,535,2800,.38f,.11f},  // Concert
        {106,211,470,2600,.48f,.04f},  // Grand Auditorium
        {86,174,375,2350,.72f,-.13f},  // Jumbo
        {143,274,640,3150,.30f,.18f},  // Parlour
        {102,202,405,2050,.53f,-.32f}, // Classical nylon
        {111,223,490,2900,.40f,.26f}   // Twelve-string
    };
    FilterSection cavity,board,box,piezo,friction;
    std::array<juce::SmoothedValue<float>,8> controls;
    Voice voice{};
    float rate=0,slow=0,fast=0,decay=0,relax=0,airPole=0;
    float bassPeak=0,noisePeak=0,level=0,squeak=0,boom=0;
    float airLow[2]{};
    std::vector<float> room;
    int head=0,taps[4]{};
    double tailSeconds() const noexcept override {return .12;}
    float param(int i) const {return state.params[timberStart+i].load();}
    Voice selected() const {return profiles[juce::roundToInt(param(0)*6)];}
    void tune(FilterSection& filter,float hz,float q) {
        filter.tune(std::tan(juce::MathConstants<float>::pi*std::min(.45f,hz/rate)),1/q);
    }
    void prepare(double sr,int) override {
        rate=float(sr);
        auto coeff=[&](float ms){return -std::expm1(-1000.f/(rate*ms));};
        slow=coeff(35); fast=coeff(2); decay=1-coeff(15); relax=coeff(75);
        airPole=-std::expm1(-juce::MathConstants<float>::twoPi*6400/rate);
        for(auto& c:controls) c.reset(sr,.018);
        room.resize(size_t(sr*.03)+2);
        constexpr float time[]={.0043f,.0087f,.0131f,.0227f};
        for(int i=0;i<4;++i) taps[i]=juce::roundToInt(time[i]*rate);
        resetTail();
    }
    void resetTail() noexcept override {
        cavity=board=box=piezo=friction={};
        tune(friction,5350,1.05f);
        bassPeak=noisePeak=level=squeak=boom=0;
        airLow[0]=airLow[1]=0;
        std::fill(room.begin(),room.end(),0.f);
        head=0; voice=selected();
        for(int i=0;i<8;++i) controls[i].setCurrentAndTargetValue(param(i+1));
    }
    void process(juce::AudioBuffer<float>& audio) noexcept override {
        if(audio.getNumChannels()<2 || room.empty()) return;
        juce::ScopedNoDenormals guard;
        const auto target=selected();
        for(int i=0;i<8;++i) controls[i].setTargetValue(param(i+1));
        auto p=audio.getArrayOfWritePointers();
        for(int n=0;n<audio.getNumSamples();++n) {
            if(n%16==0) {
                float t=slow*std::min(16,audio.getNumSamples()-n);
                auto move=[&](float& x,float goal){x+=t*(goal-x);};
                move(voice.cavity,target.cavity); move(voice.board,target.board);
                move(voice.box,target.box); move(voice.piezo,target.piezo);
                move(voice.warmth,target.warmth); move(voice.presence,target.presence);
                tune(cavity,voice.cavity,2.1f); tune(board,voice.board,1.65f);
                tune(box,voice.box,1.4f); tune(piezo,voice.piezo,1.15f);
            }
            const float body=controls[0].getNextValue(),quack=controls[1].getNextValue();
            const float suppress=controls[2].getNextValue(),air=controls[3].getNextValue();
            const float tame=controls[4].getNextValue(),mic=2*controls[5].getNextValue()-1;
            const float distance=controls[6].getNextValue(),width=controls[7].getNextValue();
            float low[2],rub[2];
            for(int c=0;c<2;++c) {
                low[c]=cavity.run(c,p[c][n]);
                rub[c]=friction.run(c,p[c][n]);
            }
            // Linked relative detectors. A bright scrape must clear an absolute
            // floor and dominate the broadband envelope to trigger full reduction.
            auto peak=[&](float& env,float l,float r){env=std::max(env*decay,std::max(std::abs(l),std::abs(r)));};
            peak(level,p[0][n],p[1][n]); peak(bassPeak,low[0],low[1]); peak(noisePeak,rub[0],rub[1]);
            float scrape=std::clamp((noisePeak-.29f*level-.0015f)/(.48f*level+.003f),0.f,1.f);
            float thump=std::clamp((bassPeak-.018f)/(.12f+.25f*level),0.f,1.f);
            squeak+=(scrape>squeak?fast:relax)*(scrape-squeak);
            boom+=(thump>boom?fast*.45f:relax)*(thump-boom);
            float y[2];
            for(int c=0;c<2;++c) {
                const float x=p[c][n];
                const float neck=piezo.run(c,x);
                const float top=board.run(c,x);
                const float middle=box.run(c,x);
                airLow[c]+=airPole*(x-airLow[c]);
                // Interpolate body-facing and neck-facing responses. The room
                // perspective removes proximity boost and softens direct highs.
                float weight=voice.warmth*body-.21f*mic-.25f*distance;
                float bass=std::lerp(weight,-.78f,tame*boom);
                float treble=voice.presence*body+.20f*mic+.78f*air-.36f*distance;
                y[c]=x+bass*low[c]+(.42f*body-.12f*mic)*top-.21f*body*middle
                    +(.12f*mic-.77f*quack)*neck+treble*(x-airLow[c]);
                y[c]-=.86f*suppress*squeak*rub[c];
            }
            auto tap=[&](int i){return room[(head+int(room.size())-taps[i])%int(room.size())];};
            float early=.11f*tap(0)-.075f*tap(2)+.055f*tap(3);
            // Opposite polarity reflections cancel when summed to mono.
            float side=width*(.23f*tap(1)-.16f*tap(0)+.09f*tap(3));
            room[head]=.5f*(y[0]+y[1]);
            if(++head==int(room.size())) head=0;
            p[0][n]=y[0]+distance*early+side;
            p[1][n]=y[1]+distance*early-side;
        }
    }
};
}
