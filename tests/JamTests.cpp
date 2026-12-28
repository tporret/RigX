#include "ui/MainComponent.h"
#include <iostream>
void startJamAllocationCheck(int&);
void endJamAllocationCheck();
namespace
{
using namespace rigx;
using J=JamEngine;
using L=PreAmpLooper;
#define CHECK(x) do { if (!(x)) { std::cerr<<__LINE__<<" failed " #x<<std::endl; return 1; } } while(false)

struct Half final : SlotProcess
{
    void prepare(double,int) override {}
    void process(juce::AudioBuffer<float>& b) noexcept override { b.applyGain(0.5f); }
};

int drums()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,127);
    auto& graph=processor.getGraphEngine();
    CHECK(graph.setTemplate(RoutingPlan::serial).wasOk());
    CHECK(graph.replaceSlot(0,std::make_unique<Half>()));
    J reference;
    reference.prepare(48000);
    juce::AudioBuffer<float> input(2,127),beat(2,127);
    juce::MidiBuffer midi;
    auto fill=[&]{for(int c=0;c<2;++c) std::fill_n(input.getWritePointer(c),127,0.25f);};
    fill();
    processor.processBlock(input,midi);
    CHECK(input.getSample(0,100)==0.125f);
    int allocations=0;
    graph.jam.playing=reference.playing=true;
    for(int style=0;style<6;++style)
    {
        graph.jam.selectStyle(style);
        reference.selectStyle(style);
        graph.jam.settings[J::Energy]=reference.settings[J::Energy]=style*20;
        graph.jam.settings[J::Complexity]=reference.settings[J::Complexity]=90;
        float peak=0;
        for (int k=0;k<900;++k)
        {
            fill();
            beat.clear();
            startJamAllocationCheck(allocations);
            processor.processBlock(input,midi);
            endJamAllocationCheck();
            reference.schedule(graph.looper,127);
            reference.mixAfterGraph(beat,graph.looper);
            for(int ch=0;ch<2;++ch)
                for(int i=0;i<127;++i)
                {
                    const auto v=beat.getSample(ch,i);
                    CHECK(std::abs(input.getSample(ch,i)-(0.125f+v))<1.e-6f);
                    peak=std::max(peak,std::abs(v));
                }
        }
        CHECK(peak>0.03f && peak<1.f);
    }
    CHECK(allocations==0);
    graph.jam.playing=false;
    fill();
    processor.processBlock(input,midi);
    CHECK(graph.jam.step==-1 && input.getMagnitude(0,127)==0.125f);
    return 0;
}

int clocks()
{
    GraphEngine g;
    g.prepareToPlay(8000,127);
    CHECK(g.selectBuiltIn(0,BuiltInType::looper).wasOk());
    auto& l=g.looper;
    auto& j=g.jam;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buffer(2,127);
    auto run=[&](int n)
    {
        while(n>0)
        {
            const int count=std::min(n,127);
            juce::AudioBuffer<float> part(buffer.getArrayOfWritePointers(),2,count);
            part.clear();
            g.processBlock(part,midi);
            n-=count;
        }
    };
    l.send(0,L::Action::Record);
    run(16000);
    j.settings[J::Bpm]=93;
    j.playing=true;
    l.send(0,L::Action::PlayPause);
    run(15773);
    CHECK(j.effectiveBpm==120 && j.step==15);
    run(300);
    CHECK(j.step==0 && std::abs(j.barPhase-73./16000)<1.e-8);
    CHECK(std::abs(j.barPhase-l.getPlayheadNormalized())<1.e-6);
    // Starting midway through the first pad must not retrigger its kick.
    j.playing=false;
    run(50);
    j.playing=true;
    run(127);
    CHECK(buffer.getMagnitude(0,127)==0.f);
    j.playing=false;
    l.send(0,L::Action::ClearAll);
    run(1);
    l.syncMode=L::SyncMode::DrumsFirst;
    l.quantize=true;
    j.settings[J::Bpm]=120;
    const int samples[]{16000,12000,12000,24000};
    for(int m=0;m<4;++m)
    {
        j.selectMeter(m);
        j.settings[J::CountIn]=1;
        j.playing=true;
        l.send(0,L::Action::Record);
        run(samples[m]-3);
        CHECK(j.counting && l.channels[0].armed && l.channels[0].state==L::State::Empty);
        run(113);
        CHECK(!j.counting && !l.channels[0].armed && l.channels[0].state==L::State::Recording);
        l.send(0,L::Action::Record);
        run(samples[m]-110+37);
        CHECK(l.getLoopLengthSamples()==samples[m] && l.isPlaying());
        CHECK(std::abs(l.getPlayheadNormalized()-37.f/float(samples[m]))<1.e-6);
        l.send(0,L::Action::Overdub);
        run(samples[m]-38);
        CHECK(l.channels[0].armed && l.channels[0].state==L::State::Playing);
        run(2);
        CHECK(l.channels[0].state==L::State::Overdubbing);
        j.playing=false;
        l.send(0,L::Action::ClearAll);
        run(1);
    }
    j.selectMeter(0);
    j.settings[J::Bpm]=123;
    j.playing=true;
    l.send(0,L::Action::Record);
    run(17);
    CHECK(l.channels[0].armed);
    j.playing=false;
    run(17);
    CHECK(!l.channels[0].armed && l.channels[0].state==L::State::Empty);
    // Non-integer samples/bar must retain the fractional remainder across bars.
    const double period=8000.*240./123.;
    j.playing=true;
    l.send(0,L::Action::Record);
    run(int(std::ceil(period))+7);
    l.send(0,L::Action::PlayPause);
    run(int(std::ceil(period))+7);
    CHECK(l.getLoopLengthSamples()==int(std::ceil(period*2))-int(std::ceil(period)));
    return 0;
}

int fretboard()
{
    using F=FretMap;
    const int lowToHigh[4][6]={{4,9,2,7,11,4},{2,9,2,7,11,4},{3,8,1,6,10,3},{2,9,2,7,9,2}};
    for(int t=0;t<4;++t)
        for(int s=0;s<6;++s)
            for(int f=0;f<=24;++f)
            {
                const int p=F::pitch(t,s,f);
                CHECK(p==(lowToHigh[t][5-s]+f)%12);
                for(int k=0;k<12;++k) CHECK((F::interval(p,k)+k)%12==p);
            }
    CHECK(F::pitch(1,5,2)==4 && F::pitch(3,1,3)==0);
    CHECK(F::interval(F::pitch(3,4,0),2)==7);
    CHECK(F::contains(0,3) && !F::contains(0,4) && F::contains(2,4));
    CHECK(F::contains(6,6) && F::chord(7) && !F::chord(6));
    for(int i=0;i<7;++i)
    {
        int notes=0;
        for(int d=0;d<12;++d) notes+=int(F::contains(i,d));
        CHECK(notes==(i<2 ? 5 : i==6 ? 6 : 7));
    }
    CHECK(F::visible(1,9,0,5) && !F::visible(1,9,0,10));
    CHECK(F::visible(5,9,0,15) && !F::visible(5,9,0,3));
    return 0;
}

template<class T> T* find(juce::Component& root,juce::String name={})
{
    for(auto* c:root.getChildren())
    {
        if(auto* b=dynamic_cast<T*>(c); b && (name.isEmpty() || b->getName()==name)) return b;
        if(auto* b=find<T>(*c,name)) return b;
    }
    return nullptr;
}

int editor()
{
    RigXAudioProcessor p;
    p.prepareToPlay(8000,64);
    auto& g=p.getGraphEngine();
    RigXAudioProcessorEditor ui(p);
    auto* view=find<JamPanel>(ui);
    CHECK(view && !view->isVisible());
    auto click=[](juce::Component& parent,const char* name)
    {
        auto* b=find<juce::TextButton>(parent,name);
        if (!b || !b->onClick) return false;
        b->onClick();
        return true;
    };
    CHECK(click(ui,"Jam") && view->isVisible());
    CHECK(click(*view,"Quick insert") && g.looper.isActive());
    CHECK(click(*view,"Pattern +"));
    const auto orig=g.jam.pattern.load();
    CHECK(click(*view,"Step 4") && g.jam.pattern!=orig);
    CHECK(click(ui,"Undo") && g.jam.pattern==orig);
    CHECK(click(ui,"Redo") && g.jam.pattern!=orig);
    const auto mask=g.jam.pattern.load();
    auto* key=find<juce::ComboBox>(*view,"key");
    CHECK(key);
    key->setSelectedItemIndex(2,juce::sendNotificationSync);
    CHECK(g.jam.settings[J::Key]==2);
    CHECK(click(*view,"CHORDS"));
    CHECK(click(*view,"Next chord 1"));
    CHECK(g.jam.chart[1]==jamchords::IV && g.jam.chart[4]==jamchords::IV);
    CHECK(click(ui,"Undo") && !g.jam.chart[0]);
    CHECK(click(ui,"Redo") && g.jam.chart[1]==jamchords::IV);
    CHECK(click(*view,"SCALES"));
    juce::TemporaryFile folder;
    CHECK(folder.getFile().createDirectory().wasOk());
    auto file=folder.getFile().getChildFile("D Minor Practice.rigx");
    struct RemovePreset
    {
        juce::File file;
        ~RemovePreset() { file.deleteFile(); }
    } cleanup{file};
    CHECK(RigSerializer::save(file,g).wasOk());
    const auto data=juce::JSON::parse(file);
    for (auto& bar:g.jam.chart) bar=0;
    g.jam.selectStyle(5);
    g.jam.settings[J::Key]=0;
    CHECK(ui.loadPreset(file).wasOk());
    CHECK(g.jam.settings[J::Key]==2 && g.jam.pattern==mask && g.jam.settings[J::Style]==0);
    CHECK(g.jam.chart[1]==jamchords::IV && g.jam.chart[4]==jamchords::IV);
    auto invalid=data.clone();
    invalid["jam"].getDynamicObject()->setProperty("chart",juce::var(42));
    CHECK(!J::valid(invalid["jam"]));
    auto bad=data.clone();
    bad["jam"].getDynamicObject()->setProperty("scale",88);
    CHECK(RigSerializer::restore(bad,g).failed());
    CHECK(click(*view,"Play") && g.jam.playing);
    g.looper.send(0,L::Action::Record);
    juce::AudioBuffer<float> b(2,64);
    juce::MidiBuffer midi;
    auto run=[&](int n){ while(n--){b.clear();g.processBlock(b,midi);} };
    run(250);
    g.looper.send(0,L::Action::PlayPause);
    run(91);
    view->tick();
    auto path=juce::SystemStats::getEnvironmentVariable("RIGX_JAM_PREVIEW",{});
    for (int w:{1280,1000})
    {
        ui.setSize(w,w==1000 ? 600 : 720);
        if (path.isEmpty()) continue;
        auto img=ui.createComponentSnapshot(ui.getLocalBounds());
        auto preview=juce::File(path);
        if(w==1000) preview=preview.getSiblingFile("jam-small.png");
        juce::FileOutputStream out(preview);
        out.setPosition(0);out.truncate();
        CHECK(juce::PNGImageFormat().writeImageToStream(img,out));
    }
    CHECK(click(ui,"Rig") && !view->isVisible() && g.jam.playing);
    return 0;
}
}
int jamTest(std::string_view name)
{
    if(name=="drums") return drums();
    if(name=="clock") return clocks();
    if(name=="fretboard") return fretboard();
    if(name=="editor") return editor();
    return 1;
}
