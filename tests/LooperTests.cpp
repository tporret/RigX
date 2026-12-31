#include "ui/MainComponent.h"
#include "ui/LooperPanel.h"
#include <cstdlib>
#include <iostream>
#include <new>

static thread_local int* freeCounter = nullptr;
void trackRealtimeFrees(int* counter) { freeCounter=counter; }
// The existing CRT allocation hook is Debug-only. Count C++ allocations on
// the rendering thread in Release too, without counting JUCE worker threads.
#if !defined(_MSC_VER) || !defined(_DEBUG)
static thread_local int* allocationCounter = nullptr;
void* operator new(std::size_t n)
{
    if (allocationCounter) ++*allocationCounter;
    if (auto* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {
    if (freeCounter && p) ++*freeCounter;
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete[](void* p,std::size_t) noexcept { ::operator delete(p); }
void* operator new(std::size_t n,std::align_val_t alignment) {
    if (allocationCounter) ++*allocationCounter;
    auto a=static_cast<std::size_t>(alignment);
#ifdef _MSC_VER
    auto p=_aligned_malloc(n?n:1,a);
#else
    auto p=std::aligned_alloc(a,((n?n:1)+a-1)/a*a);
#endif
    if (p) return p;
    throw std::bad_alloc();
}
void operator delete(void* p,std::align_val_t) noexcept {
    if (freeCounter && p) ++*freeCounter;
#ifdef _MSC_VER
    _aligned_free(p);
#else
    std::free(p);
#endif
}
void* operator new[](std::size_t n,std::align_val_t a) { return ::operator new(n,a); }
void operator delete[](void* p,std::align_val_t a) noexcept { ::operator delete(p,a); }
void operator delete(void* p,std::size_t,std::align_val_t a) noexcept { ::operator delete(p,a); }
void operator delete[](void* p,std::size_t,std::align_val_t a) noexcept { ::operator delete(p,a); }
#else
#include <crtdbg.h>
static thread_local int* allocationCounter = nullptr;
static int __cdecl countLoopAlloc(int op,void*,size_t,int,long,const unsigned char*,int)
{
    if (freeCounter && op==_HOOK_FREE) ++*freeCounter;
    if (allocationCounter && (op==_HOOK_ALLOC || op==_HOOK_REALLOC)) ++*allocationCounter;
    return 1;
}
#endif

#if defined(_MSC_VER) && defined(_DEBUG)
static _CRT_ALLOC_HOOK jamPreviousHook=nullptr;
#endif
void startJamAllocationCheck(int& count)
{
#if defined(_MSC_VER) && defined(_DEBUG)
    jamPreviousHook=_CrtSetAllocHook(countLoopAlloc);
#endif
    allocationCounter=&count;
}
void endJamAllocationCheck()
{
    allocationCounter=nullptr;
#if defined(_MSC_VER) && defined(_DEBUG)
    _CrtSetAllocHook(jamPreviousHook);
#endif
}

namespace
{
using namespace rigx;
using A = PreAmpLooper::Action;
using S = PreAmpLooper::State;
#define REQUIRE(expr) do { if (!(expr)) { std::cerr << __LINE__ << " failed " #expr << std::endl; return 1; } } while(false)

void fill(juce::AudioBuffer<float>& b,float v)
{
    std::fill_n(b.getWritePointer(0),b.getNumSamples(),v);
    std::fill_n(b.getWritePointer(1),b.getNumSamples(),-0.5f*v);
}

int placement()
{
    GraphEngine g;
    auto& l = g.looper;
    constexpr auto type = BuiltInType::looper;
    REQUIRE(!l.isActive());
    g.prepareToPlay(8000,64);
    for (size_t i : {3,6,9}) REQUIRE(g.selectBuiltIn(i,type).failed());
    REQUIRE(g.selectBuiltIn(0,type).wasOk());
    REQUIRE(l.isActive() && l.dry==1.f && !l.quantize);
    REQUIRE(g.selectBuiltIn(1,type).failed());
    for (size_t i : {3,6,9})
    {
        REQUIRE(g.swapSlots(0,i).failed());
        REQUIRE(g.swapSlots(i,0).failed());
    }
    juce::AudioBuffer<float> b(2,64);
    juce::MidiBuffer midi;
    l.send(0,A::Record);
    fill(b,0.4f);
    g.processBlock(b,midi);
    REQUIRE(l.channels[0].state==S::Recording);
    l.send(0,A::PlayPause);
    b.clear();
    g.processBlock(b,midi);
    REQUIRE(l.isPlaying() && l.getLoopLengthSamples()==64);
    REQUIRE(std::abs(b.getSample(0,40)-0.4f)<0.001f);
    g.setSlotBypassed(0,true);
    REQUIRE(!l.isActive() && !l.isPlaying());
    g.setSlotBypassed(0,false);
    REQUIRE(g.swapSlots(0,2).wasOk());
    REQUIRE(g.setTemplate(8).failed());
    REQUIRE(g.getSlot(2)->type==type);
    REQUIRE(g.clearSlot(2) && !l.isActive());
    REQUIRE(g.selectBuiltIn(0,type).wasOk());
    b.clear();
    g.processBlock(b,midi);
    REQUIRE(!l.isPlaying() && l.getLoopLengthSamples()==0 && b.getMagnitude(0,64)==0);
    struct Attenuator final : SlotProcess
    {
        void prepare(double,int) override {}
        void process(juce::AudioBuffer<float>& audio) noexcept override { audio.applyGain(0.25f); }
    };
    REQUIRE(g.swapSlots(0,1).wasOk());
    REQUIRE(g.replaceSlot(0,std::make_unique<Attenuator>()));
    l.send(0,A::Record);
    fill(b,0.4f);
    g.processBlock(b,midi);
    REQUIRE(std::abs(b.getSample(0,40)-0.1f)<0.001f);
    l.send(0,A::PlayPause);
    b.clear();
    g.processBlock(b,midi);
    REQUIRE(std::abs(b.getSample(0,40)-0.4f)<0.001f);
    return 0;
}

int audio()
{
    PreAmpLooper l;
    l.prepare(8000);
    l.setActive(true);
    juce::AudioBuffer<float> b(2,256);
    auto render = [&](float v) { fill(b,v); l.process(b); };
    for (size_t i=0; i<4; ++i)
    {
        REQUIRE(l.send(i,A::Record));
        render(0.1f * float(i+1));
        REQUIRE(l.channels[i].state==S::Recording);
        l.send(i,A::Record);
        render(0);
        REQUIRE(l.channels[i].state==S::Playing);
    }
    auto check = [&](float v)
    {
        render(0);
        return std::abs(b.getSample(0,100)-v)<1.e-5f && std::abs(b.getSample(1,100)+0.5f*v)<1.e-5f;
    };
    REQUIRE(check(1));
    for (size_t i=0; i<4; ++i)
    {
        l.send(i,A::Overdub);
        render(0.25f);
        REQUIRE(l.channels[i].canUndo && check(1.25f));
        l.send(i,A::Undo);
        REQUIRE(check(1));
        l.send(i,A::Redo);
        REQUIRE(check(1.25f));
        l.send(i,A::Undo);
        REQUIRE(check(1));
    }
    l.channels[0].solo=true;
    REQUIRE(check(0.1f));
    l.channels[0].mute=true;
    REQUIRE(check(0));
    l.channels[0].mute=false;
    l.channels[0].level=0.5f;
    REQUIRE(check(0.05f));
    l.send(0,A::PlayPause);
    REQUIRE(check(0) && !l.isPlaying());
    l.send(0,A::PlayPause);
    REQUIRE(check(0.05f));
    l.channels[0].solo=false;
    l.send(0,A::Clear);
    REQUIRE(check(0.9f) && l.getLoopLengthSamples()==0);
    l.send(0,A::ClearAll);
    REQUIRE(check(0));
    for (auto& c:l.channels) REQUIRE(c.state==S::Empty);
    // Partial pass from frame 192 through zero to frame 64.
    l.channels[0].level=1;
    l.send(0,A::Record);
    render(0.25f);
    l.send(0,A::PlayPause);
    juce::AudioBuffer<float> part(2,192);
    part.clear();
    l.process(part);
    part.setSize(2,128);
    fill(part,0.5f);
    l.send(0,A::Overdub);
    l.process(part);
    l.send(0,A::Overdub);
    render(0);
    REQUIRE(b.getSample(0,80)==0.25f && b.getSample(0,176)==0.75f && b.getSample(0,224)==0.75f);
    l.send(0,A::Undo);
    render(0);
    REQUIRE(b.getSample(0,176)==0.25f && b.getSample(0,224)==0.25f);
    l.send(0,A::Redo);
    render(0);
    REQUIRE(b.getSample(0,176)==0.75f && b.getSample(0,224)==0.75f);
    l.send(0,A::ClearAll);
    render(0);
    // A discontinuity of two at the seam must become a short ramp.
    l.channels[0].level=1;
    l.send(0,A::Record);
    for (int j=0;j<256;++j) b.setSample(0,j,float(j)/127.5f-1);
    l.process(b);
    l.send(0,A::PlayPause);
    float previous=0;
    for(int pass=0;pass<4;++pass)
    {
        if(pass==3) l.send(0,A::PlayPause);
        render(0);
        for(int j=0;j<256;++j)
        {
            REQUIRE(std::abs(b.getSample(0,j)-previous)<0.11f);
            previous=b.getSample(0,j);
        }
    }
    return 0;
}

int clockTest()
{
    PreAmpLooper l;
    l.prepare(48000);
    l.setActive(true);
    REQUIRE(l.syncMode==PreAmpLooper::SyncMode::LooperFirst);
    juce::AudioBuffer<float> b(2,480);
    b.clear();
    for (int blocks : {200,150,800,50})
    {
        l.send(0,A::ClearAll);
        l.send(0,A::Record);
        for (int j=0;j<blocks;++j) l.process(b);
        REQUIRE(l.getEstimatedBpm()==0);
        l.send(0,A::PlayPause);
        l.process(b);
        REQUIRE(l.getLoopLengthSamples()==blocks*480);
        REQUIRE(std::abs(l.getPlayheadNormalized()-1.f/float(blocks))<0.0001f);
        REQUIRE(l.getEstimatedBpm()==(blocks==150 ? 160 : blocks==800 ? 60 : 120));
    }
    l.bars=4;
    l.send(0,A::Record);
    for(int j=0;j<800;++j) l.process(b);
    l.send(0,A::PlayPause);
    l.process(b);
    REQUIRE(l.getEstimatedBpm()==120);
    l.bars=2;
    l.process(b);
    REQUIRE(l.getEstimatedBpm()==60);
    return 0;
}

int allocationsTest()
{
    PreAmpLooper l;
    l.prepare(44100);
    juce::AudioBuffer<float> b(2,127);
    fill(b,0.05f);
    int count=0;
#if defined(_MSC_VER) && defined(_DEBUG)
    auto previous=_CrtSetAllocHook(countLoopAlloc);
#endif
    allocationCounter=&count;
    for (auto a:{A::Record,A::PlayPause,A::Overdub,A::Undo,A::Redo,A::ClearAll})
    {
        for(size_t i=0;i<4;++i) l.send(i,a);
        for(int n=0;n<100;++n) l.process(b);
    }
    allocationCounter=nullptr;
#if defined(_MSC_VER) && defined(_DEBUG)
    _CrtSetAllocHook(previous);
#endif
    REQUIRE(count==0);
    return 0;
}

template<class T> T* child(juce::Component& c, juce::String name={})
{
    for(auto* p:c.getChildren())
    {
        if(auto* t=dynamic_cast<T*>(p); t && (name.isEmpty() || t->getName()==name)) return t;
        if(auto* t=child<T>(*p,name)) return t;
    }
    return nullptr;
}

int preset()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(8000,64);
    auto& g=processor.getGraphEngine();
    auto& l=g.looper;
    RigXAudioProcessorEditor editor(processor);
    auto* lib=child<PresetBrowser>(editor);
    auto* chain=child<SignalChainView>(editor);
    REQUIRE(lib && chain);
    int row=0;
    for(auto& item:lib->items) { if(item.name=="Pre-Amp Looper") break; ++row; }
    REQUIRE(row<int(lib->items.size()));
    chain->drop(-row-1,0);
    auto* panel=child<LooperPanel>(editor);
    REQUIRE(panel);
    auto* mute=child<juce::TextButton>(*panel,"Track 2 Mute");
    auto* undo=child<juce::TextButton>(editor,"Undo");
    auto* redo=child<juce::TextButton>(editor,"Redo");
    REQUIRE(mute && undo && redo);
    mute->onClick();
    REQUIRE(l.channels[1].mute);
    undo->onClick();
    REQUIRE(!l.channels[1].mute);
    redo->onClick();
    REQUIRE(l.channels[1].mute);
    l.channels[2].level=0.25f;
    l.syncMode=PreAmpLooper::SyncMode::DrumsFirst;
    l.bars=8;
    l.quantize=true;
    l.dry=0.75f;
    l.mix=1.5f;
    juce::TemporaryFile file(".rigx");
    REQUIRE(RigSerializer::save(file.getFile(),g).wasOk());
    REQUIRE(file.getFile().getSize()<65536);
    auto data=juce::JSON::parse(file.getFile());
    REQUIRE(g.swapSlots(0,1).wasOk());
    l.bars=1;
    l.channels[2].level=1;
    l.channels[1].mute=false;
    l.syncMode=PreAmpLooper::SyncMode::LooperFirst;
    l.quantize=false;
    l.dry=l.mix=1;
    REQUIRE(RigSerializer::restore(data,g).wasOk());
    REQUIRE(g.getSlot(0)->type==BuiltInType::looper && g.getSlot(1)->type==BuiltInType::empty);
    REQUIRE(l.bars==8 && l.channels[1].mute && l.channels[2].level==0.25f);
    REQUIRE(l.quantize && l.dry==0.75f && l.mix==1.5f && l.syncMode==PreAmpLooper::SyncMode::DrumsFirst);
    auto* slots=data["slots"].getArray();
    slots->set(1,(*slots)[0].clone());
    REQUIRE(RigSerializer::restore(data,g).failed());
    slots->set(1,(*slots)[2].clone());
    slots->swap(0,3);
    REQUIRE(RigSerializer::restore(data,g).failed());
    chain->select(0);
    auto* drawer=child<BlockFaceplateView>(editor);
    REQUIRE(drawer && child<LooperPanel>(*drawer));
    editor.setSize(1000,600);
    REQUIRE(child<LooperPanel>(*drawer)->getWidth() <= drawer->getWidth()-16);
    REQUIRE(child<LooperPanel>(*drawer)->getHeight() <= drawer->getHeight()-53);
    editor.setSize(1280,720);
    l.syncMode=PreAmpLooper::SyncMode::LooperFirst;
    l.bars=1;
    l.quantize=false;
    juce::AudioBuffer<float> block(2,64);
    juce::MidiBuffer midi;
    auto run = [&](int count)
    {
        while(count-- > 0) { fill(block,0.1f); g.processBlock(block,midi); }
    };
    auto* rec=child<juce::TextButton>(*drawer,"Track 1 Record");
    REQUIRE(rec);
    rec->onClick();
    run(250);
    rec->onClick();
    l.send(1,A::Record);
    run(100);
    l.send(1,A::PlayPause);
    l.send(2,A::Record);
    run(45);
    drawer->sync();
    REQUIRE(l.getEstimatedBpm()==120 && l.channels[2].state==S::Recording);
    auto path=juce::SystemStats::getEnvironmentVariable("RIGX_LOOPER_PREVIEW",{});
    if(path.isNotEmpty())
    {
        auto img=drawer->createComponentSnapshot(drawer->getLocalBounds());
        juce::FileOutputStream out{juce::File(path)};
        out.setPosition(0);
        out.truncate();
        REQUIRE(juce::PNGImageFormat().writeImageToStream(img,out));
    }
    return 0;
}
}
int looperTest(std::string_view test)
{
    if(test=="placement") return placement();
    if(test=="audio") return audio();
    if(test=="clock") return clockTest();
    if(test=="allocations") return allocationsTest();
    if(test=="preset") return preset();
    return 1;
}
