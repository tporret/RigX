#include "PluginProcessor.h"
#include "core/RigSerializer.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

void startJamAllocationCheck(int&);
void endJamAllocationCheck();
void trackRealtimeFrees(int*);
namespace {
using namespace rigx;
using Audio=juce::AudioBuffer<float>;
void check(bool ok,const char* why) { if(!ok) throw std::runtime_error(why); }
void fill(Audio& b,float value) {
    for(int ch=0;ch<2;++ch) std::fill_n(b.getWritePointer(ch),b.getNumSamples(),value);
}
void poison(Audio& b) {
    b.setSample(0,7,std::numeric_limits<float>::quiet_NaN());
    b.setSample(1,13,std::numeric_limits<float>::infinity());
    b.setSample(0,29,-std::numeric_limits<float>::infinity());
}
struct Fault : SlotProcess {
    bool armed=false;
    void prepare(double,int) override {}
    void process(Audio& b) noexcept override {if(armed) {poison(b);armed=false;}}
};
struct Linear : Capture {
    bool armed=false;
    void render(float* x,float* y,int n) noexcept override {
        std::copy_n(x,n,y);
        if(armed) {y[13]=std::numeric_limits<float>::quiet_NaN();armed=false;}
    }
};
void calibration() {
    ModelSettings s;
    GateSettings gate;
    Audio b(2,64),tap(2,64);
    ModelNode node(s,gate,tap,0);
    auto capture=std::make_unique<Linear>();
    auto* raw=capture.get();
    raw->blockSize=64; raw->sampleRate=48000; raw->inputLevelDbu=18;
    node.publish(std::move(capture));
    node.prepare(48000,64);
    for(float interfaceLevel:{12.f,14.f,18.f,24.f}) {
        s.interfaceDbu=interfaceLevel;
        for(int i=0;i<20;++i) {fill(b,.25f);node.process(b);}
        float expected=.25f*std::pow(10.f,(interfaceLevel-18.f)/20.f);
        check(std::abs(b.getSample(0,63)-expected)<1.e-6f,"Capture calibration mismatch");
    }
    raw->armed=true;
    fill(b,.25f); node.process(b);
    for(int i=0;i<64;++i) check(std::isfinite(b.getSample(0,i)),"Capture contaminated tone filter");
    fill(b,.25f); node.process(b);
    check(std::abs(b.getSample(0,63)-.25f*std::pow(10.f,.3f))<1.e-6f,"Capture recovery");
}
void isolation() {
    GraphEngine graph;
    graph.prepareToPlay(48000,64);
    check(graph.setTemplate(RoutingPlan::serial).wasOk(),"Isolation layout");
    Audio b(2,64);
    juce::MidiBuffer midi;
    for(int n=0;n<3;++n) {
        fill(b,2.f);
        for(int i=0;i<64;++i) b.setSample(1,i,-3.f);
        if(n==1) poison(b);
        graph.processBlock(b,midi);
        for(int ch=0;ch<2;++ch) for(int i=0;i<64;++i) {
            bool fault=n==1 && (ch==0 ? i==7||i==29 : i==13);
            check(b.getSample(ch,i)==(fault?0.f:ch==0?2.f:-3.f),"Finite neighbour changed");
        }
    }
}
void sums() {
    GraphEngine g;
    Audio b(2,64);
    juce::MidiBuffer midi;
    g.prepareToPlay(48000,64);
    for(int width=1;width<=10;++width) {
        check(g.setTemplate(width).wasOk(),"Layout failed");
        for(int n=0;n<24;++n) {fill(b,2.f);g.processBlock(b,midi);}
        for(int ch=0;ch<2;++ch) for(int i=0;i<64;++i)
            check(std::abs(b.getSample(ch,i)-2.f)<2.e-6f,"Default path gain changed");
    }
    check(g.setTemplate(8).wasOk(),"8-way");
    for(auto& path:g.paths) path.blend=1.f;
    for(int n=0;n<24;++n) {fill(b,2.f);g.processBlock(b,midi);}
    check(b.getSample(0,63)==16.f,"Coherent sum clipped");
    for(int i=0;i<4;++i) g.paths[i].invert=true;
    for(int n=0;n<24;++n) {fill(b,2.f);g.processBlock(b,midi);}
    check(b.getMagnitude(0,64)<1.e-6f,"Polarity null failed");
}
void recovery(int source) {
    RigXAudioProcessor p;
    p.setRateAndBufferSizeDetails(48000,64);
    p.prepareToPlay(48000,64);
    auto& g=p.getGraphEngine();
    check(g.setTemplate(RoutingPlan::serial).wasOk(),"serial");
    auto slot=std::make_unique<Fault>();
    auto* raw=slot.get();
    check(g.replaceSlot(0,std::move(slot)),"fault slot");
    check(g.selectBuiltIn(1,BuiltInType::contour).wasOk(),"EQ");
    g.setMasterEnabled(true);
    Audio b(2,64);
    juce::MidiBuffer midi;
    int bad=0,alloc=0,freed=0;
    for(int n=0;n<96;++n) {
        fill(b,.125f);
        if(n==24) {
            if(source==2) raw->armed=true;
            else poison(b);
        }
        startJamAllocationCheck(alloc);
        trackRealtimeFrees(&freed);
        if(source==1) g.processBlock(b,midi);
        else p.processBlock(b,midi);
        trackRealtimeFrees(nullptr);
        endJamAllocationCheck();
        for(int ch=0;ch<2;++ch) for(int i=0;i<64;++i)
            if(!std::isfinite(b.getSample(ch,i))) ++bad;
    }
    std::cout<<"Fault source "<<source<<" nonfinite samples "<<bad<<std::endl;
    check(!alloc&&!freed,"Callback heap activity");
    check(!bad && std::abs(b.getSample(0,63)-.125f)<1.e-6f,"Invalid samples reached output or failed recovery");
}

// Identical repeated harmonic test bursts. File I/O occurs outside processBlock.
void factory(const char* folder) {
    auto dir=juce::File(RIGX_ASSETS).getChildFile("starter_pack/Factory");
    auto files=dir.findChildFiles(juce::File::findFiles,false,"*.rigx");
    files.sort();
    check(files.size()==25,"Factory preset count");
    constexpr int rate=48000,frames=256,total=rate*4;
    std::vector<float> signal(total);
    double peak=0;
    for(int i=0;i<total;++i) {
        double t=(i%(rate/2))/double(rate);
        double w=juce::MathConstants<double>::twoPi*110*t;
        double x=std::min(1.,t*1000)*std::exp(-5*t)*(std::sin(w)+.4*std::sin(2*w)+.2*std::sin(5*w));
        signal[i]=float(x);
        peak=std::max(peak,std::abs(x));
    }
    for(auto& f:files) {
        auto preset=juce::JSON::parse(f);
        std::cout<<f.getFileName()<<std::endl;
        for(int level:{-24,-12,-6}) {
            GraphEngine g;
            g.prepareToPlay(rate,frames);
            check(RigSerializer::restore(preset,g,true).wasOk(),"Preset restore failed");
            for(auto& slot:g.getSlots()) check(!slot.unavailable.isObject(),"Unavailable factory asset");
            auto stem=std::to_string(f.getFileName().getIntValue())+"_"+std::to_string(level);
            std::ofstream out(std::filesystem::path(folder)/(stem+".f32"),std::ios::binary);
            out.exceptions(std::ios::badbit|std::ios::failbit);
            Audio b(2,frames);
            juce::MidiBuffer midi;
            float scale=float(std::pow(10.,level/20.)/peak);
            for(int pos=-rate/4/frames*frames;pos<total;pos+=frames) {
                for(int ch=0;ch<2;++ch) for(int i=0;i<frames;++i)
                    b.setSample(ch,i,pos<0?0.f:scale*signal[pos+i]);
                g.processBlock(b,midi);
                if(pos<0) continue;
                float pair[2*frames];
                for(int i=0;i<frames;++i) for(int ch=0;ch<2;++ch) {
                    float x=b.getSample(ch,i);
                    check(std::isfinite(x),"Invalid factory output");
                    pair[2*i+ch]=x;
                }
                out.write(reinterpret_cast<const char*>(pair),sizeof(pair));
            }
            out.close();
        }
    }
}
}
int gainTests(const char* folder) {
    int failures=0;
    auto run=[&](auto test) {
        try {test();} catch(const std::exception& e) {std::cerr<<e.what()<<std::endl; ++failures;}
    };
    if(folder) run([&]{factory(folder);});
    else {
        run(sums);
        run(isolation);
        run(calibration);
        for(int i=0;i<3;++i) run([&]{recovery(i);});
    }
    return failures;
}
