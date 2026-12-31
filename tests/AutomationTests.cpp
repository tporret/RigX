#include "PluginProcessor.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

void startJamAllocationCheck(int&);
void endJamAllocationCheck();
void trackRealtimeFrees(int*);

namespace {
using namespace rigx;
using T=BuiltInType;
using Audio=juce::AudioBuffer<float>;
struct Device {T type; const char* name;};
constexpr Device devices[]={{T::contour,"Contour"},{T::blueChorus,"BlueChorus"},
    {T::dimension,"Dimension"},{T::jetFlange,"JetFlange"},{T::warmPhase,"WarmPhase"},
    {T::bucketDelay,"BucketDelay"}};

template<class Fn> void checked(Fn fn) {
    int alloc=0,freed=0;
    startJamAllocationCheck(alloc);
    trackRealtimeFrees(&freed);
    fn();
    trackRealtimeFrees(nullptr);
    endJamAllocationCheck();
    if(alloc||freed) throw std::runtime_error("Heap activity in process");
}

void change(NativeSettings& s,int event) {
    bool up=event%2!=0;
    auto& band=s.contour.bands[1];
    band.hz=up?20000.f:20.f;
    band.gain=up?18.f:-18.f;
    band.q=up?8.f:.3f;
    s.contour.bands[0].cut=up;
    s.contour.bands[3].cut=!up;
    s.contour.output=up?-6.f:0.f;
    s.dimension.mode=up?4:1;
    s.dimension.mix=up?1.f:.1f;
    s.blueChorus.stereo=up;
    s.blueChorus.mix=up?.9f:.15f;
    for(NativeSettings::Modulation* m:std::array<NativeSettings::Modulation*,3>{
        &s.blueChorus,&s.jetFlange,&s.warmPhase}) {
        m->depth=up?1.f:.05f;
        m->rate=up?5.f:.05f;
    }
    s.jetFlange.manual=up?12.f:.5f;
    s.jetFlange.resonance=up?.9f:-.9f;
    s.warmPhase.resonance=up?.85f:0.f;
    s.bucketDelay.mix=.75f;
    s.bucketDelay.feedback=up?.9f:.3f;
    s.bucketDelay.time=float((event*7)%17)/16.f;
    s.bucketDelay.extended=event%3==0;
}
Audio render(T type,int rate,int block,bool automate) {
    NativeSettings s;
    change(s,0);
    auto node=makeNativeEffect(type,s);
    node->prepare(rate,1024);
    Audio out(2,rate);
    for(int i=0;i<rate;++i) {
        double t=juce::MathConstants<double>::twoPi*i/rate;
        float x=i<rate*3/4 ? float(.08*std::sin(233*t)+.025*std::sin(1531*t)) : 0.f;
        out.setSample(0,i,x);
        out.setSample(1,i,-.57f*x);
    }
    constexpr int sizes[]={1,7,127,511,13,1024,31};
    int next=automate?rate/5:rate,event=0,index=0;
    for(int pos=0;pos<rate;) {
        if(pos==next) {
            change(s,++event);
            next=pos>=rate*2/3?rate:pos+rate/137+3;
        }
        int n=std::min(next-pos,block?block:sizes[index++%7]);
        Audio chunk(out.getArrayOfWritePointers(),2,pos,n);
        checked([&]{node->process(chunk);});
        pos+=n;
    }
    return out;
}

// Exercise the graph mute envelope using two momentary CC edges within one quantum.
Audio mute(int rate,int size) {
    GraphEngine graph;
    graph.prepareToPlay(rate,64);
    if(!graph.midiLearn.bind({"mute",176,1,20,false,true})) throw std::runtime_error("Mute bind");
    Audio out(2,2304);
    for(int ch=0;ch<2;++ch) std::fill_n(out.getWritePointer(ch),2304,.125f);
    juce::MidiBuffer midi;
    for(int pos=0;pos<2304;pos+=size) {
        for(int edge:{37,57,109,1147}) if(edge>=pos && edge<pos+size)
            midi.addEvent(juce::MidiMessage::controllerEvent(1,20,edge==37||edge==109?127:0),edge-pos);
        Audio chunk(out.getArrayOfWritePointers(),2,pos,size);
        auto it=midi.begin();
        graph.midiLearn.beginBlock();
        checked([&]{ graph.midiLearn.process(it,midi.end(),0,chunk); });
        midi.clear();
    }
    if(out.getSample(0,1080)!=0 || out.getSample(0,2303)!=.125f)
        throw std::runtime_error("Mute did not settle");
    return out;
}
bool compare(std::ostream& out,const char* name,int rate,int block,bool moving,
             const Audio& ref,const Audio& test) {
    float peak=0,step=0,error=0;
    double energy=0;
    int first=-1;
    for(int i=0;i<ref.getNumSamples();++i) for(int ch=0;ch<2;++ch) {
        float x=test.getSample(ch,i),y=ref.getSample(ch,i);
        if(!std::isfinite(x)||!std::isfinite(y)) throw std::runtime_error("Nonfinite output");
        peak=std::max(peak,std::abs(x));
        if(i) step=std::max(step,std::abs(x-test.getSample(ch,i-1)));
        const float d=std::abs(x-y);
        if(d>1.e-6f && first<0) first=i;
        error=std::max(error,d);
        energy+=double(d)*d;
    }
    out<<name<<','<<rate<<','<<block<<','<<moving<<','<<peak<<','<<step<<','<<error
       <<','<<std::sqrt(energy/(2*ref.getNumSamples()))<<','<<first<<'\n';
    return first<0 && peak>0 && peak<2.f;
}
}
int automationTests(const char* path) try {
    juce::ScopedNoDenormals guard;
    std::ofstream out(path);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<std::setprecision(9)<<"processor,rate,block,automated,peak,max_step,max_error,rms_error,first_difference\n";
    int failed=0;
    for(int rate:{44100,48000,88200,96000,192000}) {
        for(auto device:devices) for(bool moving:{false,true}) {
            auto ref=render(device.type,rate,16,moving);
            for(int block:{64,1024,0})
                failed+=!compare(out,device.name,rate,block,moving,ref,render(device.type,rate,block,moving));
        }
        auto reference=mute(rate,1);
        if(reference.getSample(0,36)!=.125f || !(reference.getSample(0,37)<.125f))
            throw std::runtime_error("Incorrect reference onset");
        for(int block:{16,64}) failed+=!compare(out,"MidiMute",rate,block,true,reference,mute(rate,block));
    }
    out.close();
    std::cout<<"Automation mismatches: "<<failed<<std::endl;
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<std::endl;
    return 2;
}
