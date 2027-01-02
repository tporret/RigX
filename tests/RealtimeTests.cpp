#include "PluginProcessor.h"
#include <iostream>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <vector>

void startJamAllocationCheck(int&);
void endJamAllocationCheck();
void trackRealtimeFrees(int*);

namespace {
using namespace rigx;
bool makeCab(const juce::File& file,float angle) {
    juce::WavAudioFormat wav;
    auto stream=file.createOutputStream();
    if(!stream) return false;
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wav.createWriterFor(stream.get(),48000,1,24,{},0));
    if(!writer) return false;
    stream.release();
    juce::AudioBuffer<float> ir(1,2048);
    for(int i=0;i<2048;++i)
        ir.setSample(0,i,i==0?.45f:.005f*std::cos(angle*i)*std::exp(-.003f*i));
    return writer->writeFromAudioSampleBuffer(ir,0,2048);
}
bool loadAmp(GraphEngine& graph) {
    if(graph.selectBuiltIn(0,BuiltInType::nam,juce::File(RIGX_A2_FILE)).failed()) return false;
    for(int i=0;i<15000;++i) {
        if(auto result=graph.modelLoadResult(0)) return result->wasOk();
        juce::Thread::sleep(2);
    }
    return false;
}
int measure(int rate,int block,bool isolated=false) {
    juce::TemporaryFile a(".wav"),b(".wav");
    if(!makeCab(a.getFile(),.14f)||!makeCab(b.getFile(),.24f)) return 1;
    RigXAudioProcessor processor;
    processor.setRateAndBufferSizeDetails(rate,block);
    processor.prepareToPlay(rate,block);
    auto& g=processor.getGraphEngine();
    if(g.setTemplate(RoutingPlan::serial).failed() || !loadAmp(g)) return 2;
    if(!isolated && (g.selectBuiltIn(1,BuiltInType::powerAmp).failed()
       || g.selectBuiltIn(2,BuiltInType::dualIR,a.getFile(),b.getFile()).failed()
       || g.selectBuiltIn(3,BuiltInType::blueChorus).failed()
       || g.selectBuiltIn(4,BuiltInType::bucketDelay).failed()
       || g.selectBuiltIn(5,BuiltInType::ambientFdnVerb).failed())) return 3;
    g.setMasterEnabled(!isolated);
    juce::AudioBuffer<float> audio(2,block);
    juce::MidiBuffer midi;
    midi.ensureSize(256);
    std::vector<double> times;
    times.reserve(1000);
    int allocs=0,frees=0,late=0;
    std::vector<int> overBudget;
    overBudget.reserve(1000);
    float peak=0;
    const double budget=1.e6*block/rate;
    for(int n=0;n<1300;++n) {
        if(n==600 && !loadAmp(g)) return 4;
        if(!isolated && (n==800 || n==840)) g.setSlotBypassed(1,n==800);
        if(!isolated && n==950 && g.selectBuiltIn(2,BuiltInType::dualIR,b.getFile(),a.getFile()).failed()) return 5;
        if(n%11==0) midi.addEvent(juce::MidiMessage::controllerEvent(1,11,n%128),block/2);
        for(int i=0;i<block;++i) {
            float x=n<1100?.12f*std::sin(.037f*(n*block+i)):0.f;
            audio.setSample(0,i,x);
            audio.setSample(1,i,.75f*x);
        }
        using Clock=std::chrono::steady_clock;
        startJamAllocationCheck(allocs);
        trackRealtimeFrees(&frees);
        const auto start=Clock::now();
        processor.processBlock(audio,midi);
        const auto stop=Clock::now();
        trackRealtimeFrees(nullptr);
        endJamAllocationCheck();
        if(allocs||frees) {
            std::cerr<<"block "<<n<<" new "<<allocs<<" delete "<<frees<<std::endl;
            return 6;
        }
        for(int ch=0;ch<2;++ch) for(int i=0;i<block;++i) {
            float v=audio.getSample(ch,i);
            if(!std::isfinite(v)) return 7;
            peak=std::max(peak,std::abs(v));
        }
        if(n>=300) {
            double us=std::chrono::duration<double,std::micro>(stop-start).count();
            times.push_back(us);
            if(us>=budget) { ++late; overBudget.push_back(n); }
        }
    }
    std::sort(times.begin(),times.end());
    std::cout<<rate<<" Hz "<<block<<" frames median_us "<<times[499]<<" p95_us "<<times[949]<<" p99_us "<<times[989]
             <<" max_us "<<times.back()<<" budget_us "<<budget<<" late "<<late
             <<" new "<<allocs<<" delete "<<frees<<" peak "<<peak<<std::endl;
    if(late) {
        std::cout<<"  Over budget at";
        for(int n:overBudget) std::cout<<" "<<n;
        std::cout<<std::endl;
    }
    return peak>1.e-6f ? 0 : 8;
}
}
// The single frame in a one-frame bypass transition must be fully dry.
static bool bypassHistory() {
    rigx::GraphEngine g;
    g.prepareToPlay(48000,128);
    if(g.setTemplate(rigx::RoutingPlan::serial).failed()
       || g.selectBuiltIn(0,rigx::BuiltInType::powerAmp).failed()) return false;
    juce::MidiBuffer midi;
    int t=0;
    auto sample=[](int i,int ch){return float((i%127)+1)*(ch?-.001f:.002f);};
    auto render=[&](int size,bool dry) {
        juce::AudioBuffer<float> audio(2,size);
        for(int ch=0;ch<2;++ch) for(int i=0;i<size;++i)
            audio.setSample(ch,i,sample(t+i,ch));
        g.processBlock(audio,midi);
        if(dry) for(int ch=0;ch<2;++ch) for(int i=0;i<size;++i)
            if(std::abs(audio.getSample(ch,i)-sample(t+i-16,ch))>1.e-6f) return false;
        t+=size;
        return true;
    };
    for(int size:{1,7,15,16,17,63,128}) {
        g.setSlotBypassed(0,false);
        render(64,false);
        render(11,false);
        render(size,false);
        g.setSlotBypassed(0,true);
        if(!render(1,true)||!render(31,true)) return false;
    }
    return true;
}

int foundryRealtimeTests() {
    for(int rate:{44100,48000,96000})
        for(int block:{32,64,128})
            if(auto result=measure(rate,block,true)) return result;
    return 0;
}

int realtimeTests() {
    if(!bypassHistory()) { std::cerr<<"Bypass history mismatch"<<std::endl; return 9; }
    for(int rate:{44100,48000,96000})
        for(int block:{32,64,128})
            if(auto result=measure(rate,block)) return result;
    return 0;
}
