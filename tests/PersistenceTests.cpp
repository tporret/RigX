#include "ui/MainComponent.h"
#include <iostream>
#include <thread>

namespace
{
using namespace rigx;
using Type=BuiltInType;
const juce::File assets(RIGX_FIXTURES);
const auto testCache=assets.getChildFile("test-library");
#define CHECK(x) do { if (!(x)) { std::cerr<<__LINE__<<" failed " #x<<std::endl; return 1; } } while(false)
#define OK(x) do { auto r=(x); if (r.failed()) { std::cerr<<__LINE__<<" "<<r.getErrorMessage()<<std::endl; return 1; } } while(false)

int seed()
{
    PluginHostManager h;
    h.openLibrary(testCache,assets);
    h.folders=juce::FileSearchPath();
    h.folders.add(assets.getChildFile("custom-fx"));
    h.libraryFolder=assets;
    OK(h.saveFolders());
    OK(h.scan(assets,false,true));
    CHECK(h.reused==0 && h.getKnownPlugins().getNumTypes()==3);
    return 0;
}

int gain(HostedEffect* fx)
{
    if (fx)
        for (auto& c:fx->descriptor().controls)
            if (c.label.equalsIgnoreCase("Gain")) return c.index;
    return -1;
}

int reopen()
{
    PluginHostManager h;
    h.openLibrary(testCache,assets);
    CHECK(h.notice.isEmpty() && h.getKnownPlugins().getNumTypes()==3);
    CHECK(h.folders.getNumPaths()==1 && h.folders[0]==assets.getChildFile("custom-fx"));
    CHECK(h.libraryFolder==assets);
    for (auto& d:h.getKnownPlugins().getTypes())
    {
        juce::String error;
        auto fx=h.create(d,48000,64,error);
        if (!fx) std::cerr<<d.pluginFormatName<<": "<<error<<std::endl;
        CHECK(fx && gain(fx.get())>=0);
        if (d.pluginFormatName=="CLAP") CHECK(fx->descriptor().id=="test.probe");
    }
    return 0;
}

int incremental()
{
    const auto dir=assets.getChildFile("test-incremental");
    const auto custom=dir.getChildFile("fx");
    OK(custom.createDirectory());
    auto copy=custom.getChildFile("Changed.clap");
    CHECK(assets.getChildFile("starter_pack/ClapProbe.clap").copyFileTo(copy));
    PluginHostManager h;
    h.openLibrary(dir,assets);
    h.folders.addIfNotAlreadyThere(custom);
    OK(h.scan(assets,false,true));
    CHECK(h.getKnownPlugins().getNumTypes()==4);
    OK(h.scan(assets,false));
    CHECK(h.reused==4);
    CHECK(copy.setLastModificationTime(juce::Time::getCurrentTime()+juce::RelativeTime::seconds(10)));
    OK(h.scan(assets,false));
    CHECK(h.reused==3 && h.getKnownPlugins().getNumTypes()==4);
    CHECK(copy.deleteFile());
    h.openLibrary(dir,assets);
    CHECK(h.notice.isNotEmpty());
    OK(h.scan(assets,false));
    CHECK(h.getKnownPlugins().getNumTypes()==3);
    CHECK(dir.getChildFile("Plugins-v1.xml").replaceWithText("<broken"));
    h.openLibrary(dir,assets);
    CHECK(h.notice.isNotEmpty() && h.getKnownPlugins().getNumTypes()==0);
    OK(h.scan(assets,false));
    CHECK(h.getKnownPlugins().getNumTypes()==3);
    return 0;
}

juce::var decode(const juce::MemoryBlock& bytes)
{
    return juce::JSON::parse(juce::String::fromUTF8(static_cast<const char*>(bytes.getData()),int(bytes.getSize())));
}

int session()
{
    RigXAudioProcessor original;
    original.prepareToPlay(48000,64);
    auto& g=original.getGraphEngine();
    g.pluginHost().openLibrary(testCache,assets);
    OK(g.setTemplate(RoutingPlan::serial));
    OK(g.selectBuiltIn(0,Type::looper));
    g.looper.channels[1].mute=true;
    g.looper.bars=4;
    OK(g.selectBuiltIn(1,Type::gate));
    g.gates[1].thresholdDb=-32;
    CHECK(g.setSlotBypassed(1,true));
    g.jam.settings[JamEngine::Bpm]=133;
    g.jam.selectStyle(3);
    int i=2;
    for (auto& d:g.pluginHost().getKnownPlugins().getTypes()) OK(g.insertPlugin(size_t(i++),d));
    CHECK(i==5);
    for (size_t k=2;k<5;++k)
    {
        auto* fx=g.hostedEffect(k);
        CHECK(fx && fx->write(gain(fx),0.625f));
        CHECK(fx->read(gain(fx))==0.625f);
    }
    juce::MemoryBlock state;
    original.getStateInformation(state);
    auto json=decode(state);
    CHECK(int(json["schemaVersion"])==3);
    for(int k=2;k<5;++k) CHECK(json["slots"][k]["stateBase64"].toString().isNotEmpty());
    RigXAudioProcessor restored;
    auto& target=restored.getGraphEngine();
    target.pluginHost().openLibrary(testCache,assets);
    std::thread worker([&]{ restored.setStateInformation(state.getData(),int(state.getSize())); });
    worker.join();
    juce::MemoryBlock waiting;
    restored.getStateInformation(waiting);
    CHECK(waiting==state);
    restored.prepareToPlay(48000,64);
    CHECK(restored.recallNotice.isEmpty());
    CHECK(target.routing().layout==RoutingPlan::serial && target.getSlot(1)->bypassed);
    CHECK(std::abs(target.gates[1].thresholdDb+32.f)<0.001f);
    CHECK(target.looper.isActive() && target.looper.bars==4 && target.looper.channels[1].mute);
    CHECK(target.jam.settings[JamEngine::Bpm]==133 && target.jam.pattern==g.jam.pattern);
    for (size_t k=2;k<5;++k)
    {
        auto* fx=target.hostedEffect(k);
        std::cout<<target.getSlot(k)->pluginId<<" gain "<<(fx ? fx->read(gain(fx)).value_or(-1.f) : -1.f)<<std::endl;
        CHECK(fx && fx->read(gain(fx))==0.625f);
    }
    CHECK(restored.getLatencySamples()==original.getLatencySamples());
    auto* editor=restored.createEditorIfNeeded();
    CHECK(editor);
    restored.setStateInformation(state.getData(),int(state.getSize()));
    restored.editorBeingDeleted(editor);
    delete editor;
    CHECK(target.hostedEffect(2));
    return 0;
}

int missing()
{
    RigXAudioProcessor p;
    p.prepareToPlay(48000,64);
    auto& g=p.getGraphEngine();
    g.pluginHost().openLibrary(testCache,assets);
    auto plugins=g.pluginHost().getKnownPlugins().getTypes();
    CHECK(plugins.size()==3);
    OK(g.insertPlugin(0,plugins[0]));
    juce::MemoryBlock data;
    p.getStateInformation(data);
    auto original=decode(data);
    g.pluginHost().getKnownPlugins().clear();
    CHECK(g.clearSlot(0));
    p.setStateInformation(data.getData(),int(data.getSize()));
    CHECK(g.getSlot(0)->unavailable.isObject() && !g.hostedEffect(0));
    p.getStateInformation(data);
    auto saved=decode(data);
    CHECK(saved["slots"][0]["stateBase64"]==original["slots"][0]["stateBase64"]);
    CHECK(saved["slots"][0]["plugin"]==original["slots"][0]["plugin"]);
    g.pluginHost().openLibrary(testCache,assets);
    OK(RigSerializer::restore(RigSerializer::snapshot(g),g));
    CHECK(g.hostedEffect(0) && !g.getSlot(0)->unavailable.isObject());
    return 0;
}

int workerSave()
{
    RigXAudioProcessor p;
    p.prepareToPlay(48000,64);
    auto& g=p.getGraphEngine();
    OK(g.selectBuiltIn(0,Type::gate));
    g.jam.settings[JamEngine::Bpm]=147;
    juce::MemoryBlock saved;
    auto* manager=juce::MessageManager::getInstance();
    std::thread worker([&]
    {
        p.getStateInformation(saved);
        manager->stopDispatchLoop();
    });
    manager->runDispatchLoop();
    worker.join();
    CHECK(saved.getSize()>0);
    const auto data=decode(saved);
    CHECK(data["slots"][0]["type"].toString()=="gate" && int(data["jam"]["bpm"])==147);
    return 0;
}

int model()
{
    RigXAudioProcessor p;
    auto& g=p.getGraphEngine();
    auto legacy=juce::JSON::toString(RigSerializer::serialize(g));
    p.setStateInformation(legacy.toRawUTF8(),int(legacy.getNumBytesAsUTF8()));
    p.prepareToPlay(48000,64);
    CHECK(p.recallNotice.isEmpty());
    auto json=RigSerializer::snapshot(g);
    auto* slot=json["slots"][0].getDynamicObject();
    slot->setProperty("type","nam");
    slot->setProperty("a",juce::String(RIGX_A2_FILE));
    auto payload=juce::JSON::toString(json);
    p.setStateInformation(payload.toRawUTF8(),int(payload.getNumBytesAsUTF8()));
    CHECK(g.getSlot(0)->type==Type::nam && !g.loading(0) && g.modelLoadResult(0)->wasOk());
    PresetBrowser browser(g);
    browser.changed=[]{};
    browser.refresh();
    CHECK(browser.items[2].name=="NAM Capture Loader");
    return 0;
}
}

int persistenceTest(std::string_view name)
{
    // Manual smoke test only. CTest always uses isolated fixture directories.
    if (name=="prime-installed" || name=="verify-installed")
    {
        PluginHostManager manager;
        auto dir=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("RigX");
        manager.openLibrary(dir,juce::File(RIGX_ASSETS));
        if (name=="prime-installed")
        {
            CHECK(!dir.getChildFile("Plugins-v1.xml").exists());
            OK(manager.scan(juce::File(RIGX_ASSETS)));
        }
        for (auto& d:manager.getKnownPlugins().getTypes()) std::cout<<d.pluginFormatName<<" "<<d.name<<std::endl;
        CHECK(manager.getKnownPlugins().getNumTypes()>0);
        return 0;
    }
    if (name=="seed") return seed();
    if (name=="reopen") return reopen();
    if (name=="incremental") return incremental();
    if (name=="session") return session();
    if (name=="missing") return missing();
    if (name=="model") return model();
    if (name=="worker") return workerSave();
    return 1;
}
