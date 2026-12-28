#include "ui/MainComponent.h"
#include "core/RigSerializer.h"
#include <iostream>
void startJamAllocationCheck(int&);
void endJamAllocationCheck();

namespace
{
using namespace rigx;
#define CHECK(expr) do { if(!(expr)){std::cerr<<__LINE__<<" failed " #expr<<std::endl; return 1;} }while(false)
using Msg=juce::MidiMessage;

struct Rig
{
    RigXAudioProcessor p;
    GraphEngine& g=p.getGraphEngine();
    MidiLearnEngine& m=g.midiLearn;
    juce::AudioBuffer<float> audio{2,64};
    juce::MidiBuffer midi;
    Rig() {
        p.setRateAndBufferSizeDetails(48000,64);
        p.prepareToPlay(48000,64);
    }
    ~Rig() { p.releaseResources(); }
    void run() {
        for(int c=0;c<2;++c) std::fill_n(audio.getWritePointer(c),64,.1f);
        p.processBlock(audio,midi);
    }
    void send(Msg msg) { midi.addEvent(msg,0); run(); }
    void cc(int n,int v=127,int ch=1) { send(Msg::controllerEvent(ch,n,v)); }
};
int learn()
{
    Rig r;
    CHECK(r.p.acceptsMidi());
    auto& m=r.m;
    m.listen(true);
    r.cc(22,127,3);
    CHECK(m.commit("jam",false) && !r.g.jam.playing);
    r.cc(22);
    CHECK(!r.g.jam.playing);
    r.cc(22,127,3);
    r.cc(22,90,3);
    CHECK(r.g.jam.playing);
    r.cc(22,0,3);
    r.cc(22,127,3);
    CHECK(!r.g.jam.playing);
    m.listen(true);
    r.cc(9,0,4);
    CHECK(m.commit("mute",true));
    auto map=*m.find("mute");
    CHECK(map.channel==0);
    map.momentary=true;
    m.bind(map);
    r.cc(9,127,16);
    CHECK(m.muted);
    r.cc(9,0,16);
    CHECK(!m.muted);
    m.listen(true);
    r.send(Msg::programChange(1,14));
    CHECK(m.commit("snap",false));
    r.send(Msg::programChange(2,14));
    m.timerCallback();
    CHECK(!m.sideB);
    r.send(Msg::programChange(1,14));
    m.timerCallback();
    CHECK(m.sideB);
    r.p.setCurrentProgram(14);
    r.run();
    m.timerCallback();
    CHECK(!m.sideB && m.find("snap"));
    m.bind({"master",144,1,33});
    r.send(Msg::noteOn(1,33,0.25f));
    m.timerCallback();
    CHECK(r.g.masterEnabled());
    return 0;
}
int pedal()
{
    Rig r;
    CHECK(r.g.selectBuiltIn(0,BuiltInType::gate).wasOk());
    auto id=MidiLearnEngine::parameter(r.g,0,"Threshold");
    auto& db=r.g.gates[0].thresholdDb;
    db=-100;
    r.m.listen(true);
    r.cc(11,100);
    CHECK(r.m.commit(id,false));
    r.cc(11);
    CHECK(db>-100 && db<-90);
    for(int i=0;i<400;++i) r.run();
    CHECK(std::abs(db)<.001f);
    CHECK(r.m.bind({"bypass/0",176,1,12}));
    float previous=r.audio.getSample(0,63);
    CHECK(previous<.01f);
    r.cc(12);
    CHECK(r.g.getSlot(0)->bypassed);
    for(int i=0;i<64;++i){
        auto now=r.audio.getSample(0,i);
        CHECK(std::abs(previous-now)<.004f);
        previous=now;
    }
    CHECK(std::abs(previous-.1f)<.0001f);
    r.cc(12,0);
    r.cc(12);
    CHECK(!r.g.getSlot(0)->bypassed);
    auto map=*r.m.find(id);
    map.invert=true;
    r.m.bind(map);
    r.cc(11);
    for(int i=0;i<18;++i) r.run();
    CHECK(db==-100);
    return 0;
}
int looper()
{
    Rig r;
    CHECK(r.g.selectBuiltIn(0,BuiltInType::looper).wasOk());
    auto& l=r.g.looper;
    using S=PreAmpLooper::State;
    for(int i=0;i<4;++i) {
        int n=5*i;
        auto prefix="track/"+juce::String(i)+"/";
        int j=n;
        for(auto name:{"rec","play","dub","mute","clear"})
            CHECK(r.m.bind({prefix+name,176,1,j++}));
        auto& c=l.channels[size_t(i)];
        r.cc(n);
        CHECK(c.state==S::Recording);
        for(int k=0;k<10;++k) r.run();
        r.cc(n+1);
        CHECK(c.state==S::Playing);
        r.cc(n+2);
        CHECK(c.state==S::Overdubbing);
        r.cc(n+3);
        CHECK(c.mute);
        r.cc(n+4);
        CHECK(c.state==S::Empty);
    }
    r.m.bind({"bar",176,1,88});
    r.cc(88);
    CHECK(l.quantize);
    return 0;
}
int state()
{
    Rig r;
    auto& m=r.m;
    CHECK(m.bind({"jam",176,0,10,true,true}));
    juce::TemporaryFile f(".rigx");
    CHECK(RigSerializer::save(f.getFile(),r.g).wasOk());
    m.remove("jam");
    CHECK(RigSerializer::restore(juce::JSON::parse(f.getFile()),r.g).wasOk());
    CHECK(m.find("jam") && m.find("jam")->invert && m.find("jam")->momentary);
    juce::MemoryBlock data;
    r.p.getStateInformation(data);
    m.remove("jam");
    r.p.setStateInformation(data.getData(),int(data.getSize()));
    CHECK(m.find("jam") && !m.find("jam")->channel);
    r.cc(10,0,9);
    CHECK(r.g.jam.playing);
    auto bad=RigSerializer::snapshot(r.g);
    bad["midi"][0].getDynamicObject()->setProperty("number",128);
    CHECK(RigSerializer::restore(bad,r.g).failed() && m.find("jam")->number==10);
    return 0;
}
juce::TextButton* button(juce::Component& root,const juce::String& name)
{
    for(auto* c:root.getChildren()) {
        if(auto* b=dynamic_cast<juce::TextButton*>(c); b && b->getName()==name) return b;
        if(auto* b=button(*c,name)) return b;
    }
    return nullptr;
}
int editor()
{
    Rig r;
    RigXAudioProcessorEditor e(r.p);
    e.setVisible(true);
    auto* learnButton=button(e,"MIDI Learn");
    auto* mute=button(e,"Input mute");
    auto* undo=button(e,"Undo");
    auto* redo=button(e,"Redo");
    CHECK(learnButton && mute && undo && redo);
    learnButton->onClick();
    auto pos=mute->getBounds().getCentre();
    auto* overlay=e.getComponentAt(pos);
    CHECK(overlay && overlay!=mute && overlay!=&e);
    auto now=juce::Time::getCurrentTime();
    overlay->mouseDown({juce::Desktop::getInstance().getMainMouseSource(),pos.toFloat(),
        juce::ModifierKeys::leftButtonModifier,1,0,0,0,0,overlay,overlay,now,pos.toFloat(),now,1,false});
    r.cc(55,127,8);
    // JUCE dispatch can take more than one frame while the build machine is busy.
    for(int poll=0;poll<100 && !r.m.find("mute");++poll) {
        juce::Thread::sleep(10);
        juce::Timer::callPendingTimersSynchronously();
    }
    CHECK(!learnButton->getToggleState() && r.m.find("mute") && r.m.find("mute")->channel==8);
    CHECK(!r.m.muted);
    undo->onClick();
    CHECK(!r.m.find("mute"));
    redo->onClick();
    CHECK(r.m.find("mute"));
    r.cc(55,127,8);
    CHECK(r.m.muted);
    return 0;
}
int dense()
{
    Rig r;
    CHECK(r.g.selectBuiltIn(0,BuiltInType::flux).wasOk());
    int number=0;
    for(auto& b:RigSerializer::bindings(r.g,0,BuiltInType::flux,nullptr))
        if(b.type=="knob") r.m.bind({MidiLearnEngine::parameter(r.g,0,b.id),176,0,number++});
    CHECK(number>0);
    r.run();
    int allocations=0;
    for(int k=0;k<40;++k) {
        for(int i=0;i<2048;++i)
            r.midi.addEvent(Msg::controllerEvent(i%16+1,i%number,(k+i)%128),i/32);
        startJamAllocationCheck(allocations);
        r.run();
        endJamAllocationCheck();
        CHECK(allocations==0 && r.midi.isEmpty());
    }
    CHECK(r.m.activity);
    return 0;
}
}
int midiTest(std::string_view name)
{
    if(name=="Learn") return learn();
    if(name=="Pedal") return pedal();
    if(name=="Looper") return looper();
    if(name=="State") return state();
    if(name=="Editor") return editor();
    if(name=="Dense") return dense();
    return 1;
}
