#include "ui/RigBrowser.h"
#include "ui/StudioSettings.h"
#include "ui/RigTemplates.h"
#include "ui/ForgeNotice.h"
#include "ui/PedalPresets.h"
#include "ui/PedalSpectrum.h"
#include "PluginProcessor.h"
#include "StereoSTFT.h"
#include "../source/dsp/Patina.h"
#include "../source/dsp/Fracture.h"
#include "ui/MainComponent.h"
#include "ui/FaceplateArt.h"
#include <cmath>
#include <iostream>
#include <string_view>
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

#include <thread>
void trackRealtimeFrees(int*);
void startJamAllocationCheck(int&);
void endJamAllocationCheck();

namespace
{
using rigx::BuiltInType;

template<typename T>
T* findWidget(juce::Component& parent, const juce::String& name = {})
{
    for (auto* child : parent.getChildren())
    {
        if (auto* widget = dynamic_cast<T*>(child); widget && (name.isEmpty() || widget->getName() == name))
            return widget;
        if (auto* widget = findWidget<T>(*child, name))
            return widget;
    }
    return nullptr;
}

bool checkEditorImage(juce::Component& editor)
{
    const auto image = editor.createComponentSnapshot(editor.getLocalBounds());
    if (! image.isValid())
        return false;
    const auto path = juce::SystemStats::getEnvironmentVariable("RIGX_EDITOR_PNG", {});
    if (path.isEmpty())
        return true;
    juce::FileOutputStream out { juce::File(path) };
    return out.openedOk() && out.setPosition(0) && out.truncate().wasOk()
           && juce::PNGImageFormat().writeImageToStream(image, out);
}

int faceplateTest()
{
    RigXAudioProcessor p;
    p.prepareToPlay(48000,256);
    auto& graph=p.getGraphEngine();
    RigXAudioProcessorEditor editor(p);
    auto* panel=findWidget<BlockFaceplateView>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    if(!panel || !chain) return 1;
    auto output=juce::SystemStats::getEnvironmentVariable("RIGX_PLATES",{});
    auto save=[&](juce::Image image,juce::String name) {
        if(output.isEmpty()) return true;
        juce::FileOutputStream stream(juce::File(output).getChildFile(name+".png"));
        return stream.openedOk() && stream.setPosition(0) && stream.truncate().wasOk()
            && juce::PNGImageFormat().writeImageToStream(image,stream);
    };
    juce::Image sheet(juce::Image::RGB,5*180,6*168,true);
    {
        juce::Graphics art(sheet);
        art.fillAll(palette::base);
        art.setColour(palette::gold);
        art.setFont(ui::font(26,true,.14f));
        art.drawText("RIGX",720,894,180,40,juce::Justification::centred);
        art.setColour(palette::text);
        art.setFont(ui::caps(11));
        art.drawText("CORE SERIES",720,934,180,20,juce::Justification::centred);
        int pos=0;
        juce::StringArray names;
        for(auto& style:ui::finishes) {
            if(names.contains(style.name) || ui::finishFor(style.type)!=&style) return 2;
            names.add(style.name);
            ui::nameplate(art,style,{10+pos%5*180,10+pos/5*168,160,148});
            ++pos;
            if(!rigx::nativeEffect(style.type) && style.type!=BuiltInType::gate) continue;
            panel->detach();
            if(graph.selectBuiltIn(0,style.type).failed()) return 3;
            chain->select(0);
            for(int width:{1000,1440}) {
                editor.setSize(width,width==1000?600:860);
                panel->sync();
                if(!checkEditorImage(*panel)) return 4;
                if(!save(panel->createComponentSnapshot(panel->getLocalBounds()),juce::String(style.name)+(width==1440?"":"-compact"))) return 5;
            }
        }
    }
    for(auto& fx:rigx::nativeEffects) if(!ui::finishFor(fx.type)) return 6;
    return save(sheet,"Collection") && save(editor.createComponentSnapshot(editor.getLocalBounds()),"Editor") ? 0:7;
}

int meterTest()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& graph=processor.getGraphEngine();
    if (graph.setTemplate(rigx::RoutingPlan::serial).failed()) return 1;
    RigXAudioProcessorEditor editor(processor);
    auto* meters=findWidget<StereoMeters>(editor);
    if (!meters) return 2;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2,64);
    auto render=[&](float l,float r)
    {
        audio.clear();
        audio.setSample(0,4,l);
        audio.setSample(1,9,r);
        processor.processBlock(audio,midi);
    };
    graph.inputMode=1;
    render(-.5f,.25f);
    render(.125f,-1.125f);
    if (processor.peaks[0].take()!=.5f || processor.peaks[1].take()!=1.125f ||
        processor.peaks[2].take()!=.5f || processor.peaks[3].take()!=.5f) return 3;
    for (auto& peak:processor.peaks) if (peak.take()!=0.f) return 4;
    graph.inputMode=0;
    render(.75f,-.125f);
    if (audio.getSample(0,4)!=.75f || audio.getSample(1,9)!=-.125f) return 5;
    meters->update(processor,false);
    for (int width:{1000,1100,1179,1180,1280,1440,1800,2400})
    {
        editor.setSize(width,720);
        if (meters->getWidth()<170 || !checkEditorImage(editor)) return 6;
        for (auto* child : editor.getChildren())
        {
            if (!child->isVisible() || child->getY() >= 54) continue;
            if (!dynamic_cast<juce::Button*>(child) && !dynamic_cast<juce::ComboBox*>(child)) continue;
            if (child->getBounds().intersects(meters->getBounds())) return 7;
            if (dynamic_cast<juce::ComboBox*>(child) && child->getWidth() < 180) return 8;
        }
    }
    auto* chain=findWidget<SignalChainView>(editor);
    auto* divider=findWidget<juce::Component>(editor,"Resize slot editor");
    auto* browser=findWidget<RigBrowser>(editor);
    auto* settings=findWidget<StudioSettings>(editor);
    auto* drawer=findWidget<BlockFaceplateView>(editor);
    if (!chain || !divider || !browser || !settings || !drawer) return 9;
    if (!chain->getWantsKeyboardFocus() || !divider->getWantsKeyboardFocus()) return 10;
    auto press=[](juce::Component& c,int code){return c.keyPressed(juce::KeyPress(code));};
    if (!press(*chain,juce::KeyPress::endKey) || chain->selected+1!=graph.routing().count) return 11;
    if (!press(*chain,juce::KeyPress::homeKey) || !press(*chain,juce::KeyPress::rightKey)
        || chain->selected!=1 || !chain->getTitle().contains("slot 2")) return 12;
    if (press(*chain,'B') || !press(*chain,juce::KeyPress::leftKey)) return 13;
    if (graph.selectBuiltIn(0,BuiltInType::squeeze).failed()) return 14;
    chain->select(0);
    if (!press(*chain,'B') || !graph.getSlot(0)->bypassed || !chain->getTitle().contains("bypassed")) return 15;
    if (!press(*chain,'B') || graph.getSlot(0)->bypassed) return 16;
    editor.setSize(1280,850);
    int initial=drawer->getHeight();
    if (!press(*divider,juce::KeyPress::upKey) || drawer->getHeight()!=initial+24
        || !press(*divider,juce::KeyPress::homeKey) || drawer->getHeight()!=initial) return 17;
    const auto original=juce::JSON::toString(rigx::RigSerializer::snapshot(graph));
    auto output=juce::SystemStats::getEnvironmentVariable("RIGX_SCALE_PREVIEW",{});
    for (auto size:{juce::Point<int>(1000,600),{1280,720},{1536,864},{1920,1080},{2400,1400}})
    {
        editor.setSize(size.x,size.y);
        for (auto* overlay:std::initializer_list<juce::Component*>{settings,browser})
        {
            if (overlay==settings) settings->open(false); else browser->open({});
            auto cover=editor.getLocalArea(overlay,overlay->getLocalBounds());
            if (!cover.contains(editor.getLocalBounds()) || cover.getWidth()>size.x+2 || cover.getHeight()>size.y+2) return 18;
            for (auto* child:overlay->getChildren())
                if (child->isVisible() && !editor.getLocalBounds().contains(editor.getLocalArea(child,child->getLocalBounds()))) return 19;
            if (size.x==1920 && !checkEditorImage(editor)) return 20;
            if (!press(*overlay,juce::KeyPress::escapeKey) || overlay->isVisible()) return 21;
        }
    }
    editor.setSize(1000,600);
    for (float scale:{1.f,1.25f,1.5f,1.75f,2.f})
    {
        auto t=juce::Time::getMillisecondCounterHiRes();
        auto image=editor.createComponentSnapshot(editor.getLocalBounds(),true,scale);
        if (image.getWidth()!=juce::roundToInt(scale*1000) || image.getHeight()!=juce::roundToInt(scale*600)) return 22;
        std::cout<<"Snapshot "<<int(scale*100)<<"% "<<(juce::Time::getMillisecondCounterHiRes()-t)<<" ms\n";
        if (output.isNotEmpty())
        {
            juce::FileOutputStream out(juce::File(output).getChildFile("scale-"+juce::String(int(scale*100))+".png"));
            out.setPosition(0); out.truncate();
            if (!juce::PNGImageFormat().writeImageToStream(image,out)) return 23;
        }
    }
    if (original!=juce::JSON::toString(rigx::RigSerializer::snapshot(graph))) return 24;
    return 0;
}

// Offline timing probe. Report the measurements without asserting machine-specific deadlines.
int profileEditor()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& graph=processor.getGraphEngine();
    if (graph.setTemplate(rigx::RoutingPlan::dual).failed()) return 1;
    size_t i=0;
    for (auto type:{BuiltInType::gate,BuiltInType::squeeze,BuiltInType::verdant,
                    BuiltInType::blueChorus,BuiltInType::bucketDelay,BuiltInType::ambientFdnVerb})
        if (graph.selectBuiltIn(i++,type).failed()) return 2;
    RigXAudioProcessorEditor editor(processor);
    juce::AudioBuffer<float> audio(2,64);
    juce::MidiBuffer midi;
    std::vector<double> durations;
    durations.reserve(3000);
    int allocs=0;
    for (int n=0;n<3200;++n)
    {
        for (int k=0;k<64;++k)
            for (int ch=0;ch<2;++ch) audio.setSample(ch,k,.12f*std::sin(.035f*float(n*64+k)));
        if (n==200) startJamAllocationCheck(allocs);
        const auto t=juce::Time::getHighResolutionTicks();
        processor.processBlock(audio,midi);
        auto elapsed=juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks()-t);
        if (n>=200) durations.push_back(elapsed*1.e6);
        if (!std::isfinite(audio.getMagnitude(0,64))) { if (n>=200) endJamAllocationCheck(); return 3; }
    }
    endJamAllocationCheck();
    std::sort(durations.begin(),durations.end());
    std::cout<<"64 samples at 48 kHz, 3000 blocks, microseconds: median "<<durations[1500]
             <<" p99 "<<durations[2969]<<" max "<<durations.back()<<" allocations "<<allocs<<std::endl;
    return 0;
}

int browserTest(rigx::GraphEngine& graph)
{
    juce::TemporaryFile temp;
    const auto root=temp.getFile(), library=root.getChildFile("Library");
    struct Cleanup { juce::File dir; ~Cleanup(){dir.deleteRecursively();} };
    if (library.createDirectory().failed()) return 41;
    Cleanup cleanup{root};
    const auto nam=root.getChildFile("Studio Preamp.nam");
    if (!nam.replaceWithText(R"({"metadata":{"gear_type":"amp","modeled_by":"Studio"}})")
        || !PresetBrowser::copyAsset(nam,library)) return 42;
    const auto copy=library.getChildFile(nam.getFileName());
    if (!nam.replaceWithText("{}") || PresetBrowser::copyAsset(nam,library)
        || PresetBrowser::inspectCapture(copy)!="amp  /  Studio"
        || PresetBrowser::inspectCapture(nam)!="Preamp (filename)") return 43;
    auto sub=library.getChildFile("Vintage");
    if (sub.createDirectory().failed() || !PresetBrowser::copyAsset(nam,sub)) return 49;
    auto prefs=root.getChildFile("favorites.json");
    for (int pass=0;pass<2;++pass)
    {
        PresetBrowser browser(graph,prefs);
        browser.setSize(256,514);
        browser.folder=library;
        browser.changed=[]{};
        browser.status=[](juce::String){};
        juce::File loaded;
        browser.activate=[&](int i){loaded=browser.items[size_t(i)].file;};
        browser.refresh();
        auto* scope=findWidget<juce::ComboBox>(browser,"Library view");
        auto* list=findWidget<juce::ListBox>(browser,"Library");
        auto* favorite=findWidget<juce::TextButton>(browser,"Favorite");
        auto* load=findWidget<juce::TextButton>(browser,"Load");
        if (!scope || !list || !favorite || !load) return 44;
        scope->setSelectedId(pass?7:4,juce::sendNotificationSync);
        if (!pass)
        {
            auto* folders=findWidget<juce::ComboBox>(browser,"Library folder filter");
            if (!folders || !folders->isVisible() || folders->getNumItems()<3) return 50;
            for (int j=0;j<folders->getNumItems();++j)
                if (folders->getItemText(j)=="Library root") folders->setSelectedItemIndex(j,juce::sendNotificationSync);
        }
        if (list->getListBoxModel()->getNumRows()!=2) return 45;
        list->selectRow(1);
        if (!favorite->isVisible() || favorite->getToggleState()!=bool(pass)) return 46;
        load->onClick();
        if (loaded!=copy) return 47;
        favorite->onClick();
        if (pass && (list->getListBoxModel()->getNumRows()!=0 || load->isVisible())) return 48;
    }
    auto personal=library.getChildFile("Night Session.rigx");
    if (rigx::RigSerializer::save(personal,graph).failed()) return 60;
    const auto original=personal.loadFileAsString();
    PresetBrowser sidebar(graph,prefs);
    sidebar.changed=[]{};
    sidebar.folder=library;
    sidebar.refresh();
    for (int pass=0;pass<2;++pass)
    {
        RigBrowser browser(sidebar);
        browser.setSize(1000,600);
        juce::File loaded;
        browser.recall=[&](juce::File f){loaded=f;};
        browser.dismiss=[&]{browser.setVisible(false);};
        browser.open(personal);
        auto* tags=findWidget<juce::TextEditor>(browser,"Preset tags");
        auto* notes=findWidget<juce::TextEditor>(browser,"Preset notes");
        auto* search=findWidget<juce::TextEditor>(browser,"Search presets");
        auto* saved=findWidget<juce::TextButton>(browser,"Favorites");
        auto* star=findWidget<juce::TextButton>(browser,"Favorite");
        auto* list=findWidget<juce::ListBox>(browser,"Preset list");
        auto* load=findWidget<juce::TextButton>(browser,"Load rig");
        if (!tags || !notes || !search || !saved || !star || !list || !load) return 61;
        if (!pass)
        {
            tags->setText("Clean, Ambient",false);
            notes->setText("Neck pickup",false);
            star->onClick();
            if (!sidebar.isFavorite(personal) || personal.loadFileAsString()!=original) return 62;
            continue;
        }
        if (tags->getText()!="Clean, Ambient" || notes->getText()!="Neck pickup" || !star->getToggleState()) return 63;
        saved->onClick();
        if (list->getListBoxModel()->getNumRows()!=1) return 64;
        search->setText("unmatched tokens",false); search->onTextChange();
        if (load->isVisible() || list->getListBoxModel()->getNumRows()!=0) return 65;
        search->setText("ambient NECK",false); search->onTextChange();
        if (list->getListBoxModel()->getNumRows()!=1 || loaded!=juce::File()) return 66;
        load->onClick();
        if (loaded!=personal || browser.isVisible()) return 67;
    }
    return 0;
}

int newRigTest()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& graph=processor.getGraphEngine();
    if (graph.selectBuiltIn(0,BuiltInType::gate).failed()) return 1;
    RigXAudioProcessorEditor editor(processor);
    editor.setSize(1000,600);
    if (int error=browserTest(graph)) return error;
    auto* browser=findWidget<RigBrowser>(editor);
    if (!browser) return 68;
    for (auto* child:editor.getChildren())
        if (auto* box=dynamic_cast<juce::ComboBox*>(child); box && bool(box->getProperties()["studioPreset"]))
            box->showPopup();
    if (!browser->isVisible()) return 69;
    auto renderPath=juce::SystemStats::getEnvironmentVariable("RIGX_BROWSER_PNG",{});
    if (renderPath.isNotEmpty())
    {
        juce::FileOutputStream out{juce::File(renderPath)};
        out.setPosition(0); out.truncate();
        juce::PNGImageFormat().writeImageToStream(editor.createComponentSnapshot(editor.getLocalBounds()),out);
    }
    if (!browser->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) || browser->isVisible()) return 70;
    auto* settings=findWidget<juce::TextButton>(editor,"Settings");
    auto* studio=findWidget<StudioSettings>(editor);
    if (!settings || !studio || studio->isVisible()) return 30;
    auto original=juce::JSON::toString(rigx::RigSerializer::snapshot(graph));
    settings->onClick();
    if (!studio->isVisible() || studio->devices.isVisible() || studio->getBounds()!=editor.getLocalBounds()) return 31;
    auto* keyboard=findWidget<juce::TextButton>(*studio,"Keyboard");
    if (!keyboard || !keyboard->isVisible()) return 71;
    keyboard->onClick();
    if (!keyboard->getToggleState() || !studio->getTitle().contains("Keyboard")) return 72;
    if (!checkEditorImage(editor)) return 73;
    auto* about=findWidget<juce::TextButton>(*studio,"About");
    if (!about || !about->isVisible() || about->getBounds().intersects(keyboard->getBounds())) return 74;
    about->onClick();
    if (!about->getToggleState() || keyboard->getToggleState() || !studio->getTitle().contains("About")
        || !about->getHelpText().contains(RIGX_VERSION_STRING) || !checkEditorImage(editor)) return 75;
    studio->standalone=true;
    studio->deviceName="No device selected";
    studio->open(true);
    if (!studio->devices.isVisible() || keyboard->isVisible() || about->isVisible()) return 32;
    auto* next=findWidget<juce::TextButton>(*studio,"Continue");
    if (!next) return 33;
    for (int i=0;i<3;++i)
    {
        auto path=juce::SystemStats::getEnvironmentVariable("RIGX_SETUP_PREVIEW",{});
        if (path.isNotEmpty())
        {
            juce::FileOutputStream out(juce::File(path).getChildFile("setup"+juce::String(i)+".png"));
            out.setPosition(0); out.truncate();
            juce::PNGImageFormat().writeImageToStream(editor.createComponentSnapshot(editor.getLocalBounds()),out);
        }
        if (studio->input.isVisible()!=(i==1) || studio->folder.isVisible()!=(i==2)) return 34;
        next->onClick();
    }
    studio->standalone=false;
    if (studio->isVisible() || original!=juce::JSON::toString(rigx::RigSerializer::snapshot(graph))) return 35;
    settings->onClick();
    if (!studio->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) || studio->isVisible()) return 36;
    auto* button=findWidget<juce::TextButton>(editor,"Create New Rig");
    if (!button || button->getWidth()<40) return 2;
    auto* drawer = findWidget<BlockFaceplateView>(editor);
    auto* library = findWidget<PresetBrowser>(editor);
    auto* toggle = findWidget<juce::TextButton>(editor, "Library");
    if (!drawer || !library || !toggle || drawer->findBlock.isVisible()) return 13;
    editor.createRig(1);
    if (!drawer->findBlock.isVisible()) return 14;
    toggle->setToggleState(false, juce::dontSendNotification);
    toggle->onClick();
    if (library->isVisible()) return 15;
    drawer->findBlock.onClick();
    if (!library->isVisible() || !toggle->getToggleState()) return 16;
    auto* undo=findWidget<juce::TextButton>(editor,"Undo");
    auto* redo=findWidget<juce::TextButton>(editor,"Redo");
    if (!undo || !redo || graph.routing().layout!=rigx::RoutingPlan::serial) return 3;
    undo->onClick();
    if (graph.getSlot(0)->type!=BuiltInType::gate || graph.inputMode!=0) return 4;
    redo->onClick();
    if (graph.inputMode!=1 || graph.routing().count!=12) return 5;
    settings->onClick();
    studio->open(true);
    next->onClick();
    studio->input.setSelectedItemIndex(2,juce::sendNotificationSync);
    studio->dismissed();
    if (graph.inputMode!=2) return 37;
    undo->onClick();
    if (graph.inputMode!=1) return 38;
    for (auto& slot:graph.getSlots()) if (slot.occupied) return 6;
    juce::TemporaryFile file(".rigx");
    if (rigx::RigSerializer::save(file.getFile(),graph).failed()) return 7;
    for (int mode : {2,0,1})
    {
        if (mode==1) { if (editor.loadPreset(file.getFile()).failed()) return 8; }
        else editor.createRig(mode);
        juce::AudioBuffer<float> audio(2,64);
        juce::MidiBuffer midi;
        for (int i=0;i<64;++i) {audio.setSample(0,i,.25f); audio.setSample(1,i,-.5f);}
        processor.processBlock(audio,midi);
        if (audio.getSample(0,63)!=(mode==2?-.5f:.25f)
            || audio.getSample(1,63)!=(mode==1?.25f:-.5f)) return 9+mode;
    }
    return checkEditorImage(editor)?0:12;
}

int editorTest()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000, 64);
    auto& graph = processor.getGraphEngine();
    if (graph.pluginHost().scan(juce::File(RIGX_FIXTURES), false).failed())
        return 1;
    for (const auto& d : graph.pluginHost().getKnownPlugins().getTypes())
        if (d.pluginFormatName == "CLAP" && graph.insertPlugin(0, d).failed())
            return 1;
    if (! graph.hostedEffect(0) || ! graph.hostedEffect(0)->write(0, 0.625f))
        return 1;
    for (std::size_t i = 1; i < 12; ++i)
    {
        if (graph.selectBuiltIn(i, BuiltInType::gate).failed())
            return 1;
        graph.gates[i].thresholdDb = -float(i * 5);
        graph.setSlotBypassed(i, i % 2 == 1);
    }
    juce::TemporaryFile file(".rigx");
    if (rigx::RigSerializer::save(file.getFile(), graph).failed())
        return 1;
    for (std::size_t i = 0; i < 12; ++i)
    {
        graph.clearSlot(i);
        graph.gates[i].thresholdDb = -1;
    }
    const auto windows = juce::Desktop::getInstance().getNumComponents();
    RigXAudioProcessorEditor editor(processor);
    auto* library = findWidget<PresetBrowser>(editor);
    auto* split = findWidget<juce::TextButton>(editor, "SPLIT");
    auto* mix = findWidget<juce::TextButton>(editor, "MIX");
    if (! library || ! split || ! mix || library->items.size() < 4
        || library->items[1].tag != "IR" || library->items[2].tag != "NAM" || library->items[3].tag != "AIDA-X")
        return 1;
    split->onClick();
    auto* mode = findWidget<juce::ComboBox>(editor, "Split mode");
    auto* freq = findWidget<juce::Slider>(editor, "Frequency");
    if (! mode || ! freq)
        return 1;
    mode->setSelectedId(2, juce::sendNotificationSync);
    if (graph.split.mode != rigx::SplitMode::leftRight) return 1;
    mode->setSelectedId(3, juce::sendNotificationSync);
    freq->setValue(0.5, juce::sendNotificationSync);
    mix->onClick();
    auto* pan = findWidget<juce::Slider>(editor, "B Pan");
    if (! pan || ! findWidget<juce::TextButton>(editor, "A Phase invert"))
        return 1;
    pan->setValue(0.25, juce::sendNotificationSync);
    if (graph.paths[1].pan != -0.5f || graph.split.frequencyHz != 10005 || graph.split.mode != rigx::SplitMode::crossover)
        return 1;
    auto* view = findWidget<SignalChainView>(editor);
    if (! view)
        return 1;
    view->select(0);
    if (auto r = editor.loadPreset(file.getFile()); r.failed())
    {
        std::cerr << r.getErrorMessage() << '\n';
        return 1;
    }
    auto* chain = findWidget<SignalChainView>(editor);
    auto* drawer = findWidget<BlockFaceplateView>(editor);
    auto* slider = findWidget<juce::Slider>(editor, "Gain");
    auto* fx = graph.hostedEffect(0);
    if (graph.paths[1].pan != 0 || graph.split.mode != rigx::SplitMode::simple
        || ! chain || ! drawer || ! slider || ! fx || fx->descriptor().id != "test.probe"
        || fx->read(0) != 0.625f || slider->getValue() != 0.625)
        return 1;
    for (std::size_t i = 1; i < 12; ++i)
        if (chain->title(i) != "Noise Gate" || graph.getSlot(i)->bypassed != (i % 2 == 1)
            || std::abs(graph.gates[i].thresholdDb.load() + float(i * 5)) > 0.0001f)
            return 1;
    slider->setValue(0.5, juce::sendNotificationSync);
    auto* undo = findWidget<juce::TextButton>(editor, "Undo");
    auto* redo = findWidget<juce::TextButton>(editor, "Redo");
    auto* ab = findWidget<juce::TextButton>(editor, "A/B");
    if (! undo || ! redo || ! ab || fx->read(0) != 0.5f)
        return 1;
    undo->onClick();
    if (fx->read(0) != 0.625f)
        return 1;
    redo->onClick();
    if (fx->read(0) != 0.5f)
        return 1;
    ab->onClick();
    if (! fx->write(0, 0.75f))
        return 1;
    drawer->sync();
    slider = findWidget<juce::Slider>(editor, "Gain");
    if (! slider || slider->getValue() != 0.75)
        return 1;
    ab->onClick();
    if (fx->read(0) != 0.5f)
        return 1;
    ab->onClick();
    if (fx->read(0) != 0.75f)
        return 1;
    chain->drop(0, 3);
    chain->drop(3, 6);
    if (graph.hostedEffect(6) != fx || graph.getSlot(6)->path != rigx::SignalPath::pathB
        || graph.getSlot(6)->bypassed || ! graph.getSlot(0)->bypassed || graph.gates[0].thresholdDb != -15
        || graph.getLatencySamples() != 7 || fx->read(0) != 0.75f)
        return 1;
    chain->select(1);
    if (! checkEditorImage(editor) || juce::Desktop::getInstance().getNumComponents() != windows)
        return 1;
    auto invalid = juce::JSON::parse(file.getFile());
    invalid["slots"][0]["parameters"][0].getDynamicObject()->setProperty("value", 2);
    if (rigx::RigSerializer::restore(invalid, graph).wasOk() || graph.hostedEffect(6) != fx)
        return 1;
    processor.releaseResources();
    return 0;
}

int manifestTest()
{
    const auto files = juce::File(RIGX_ASSETS).getChildFile("manifests")
        .findChildFiles(juce::File::findFiles, false, "*.json");
    if (files.size() < 5)
        return 1;
    rigx::Manifest m;
    for (const auto& file : files)
    {
        if (auto result = rigx::Manifest::parse(file.loadFileAsString(), m); result.failed())
        {
            std::cerr << result.getErrorMessage() << '\n';
            return 1;
        }
        if (m.id == "rigx.curated.dragonfly_hall")
        {
            const auto hall = rigx::Manifest::bind(&m, "Dragonfly Hall Reverb",
                { { "sym:decay", "Decay", "s" }, { "sym:dry_level", "Dry Level", "%" } });
            if (hall.controls.size() != 2 || hall.controls.front().index != 1 || hall.controls.back().index != 0)
                return 1;
        }
        if (m.id == "rigx.curated.nam_a2")
        {
            const std::vector<rigx::Parameter> params {
                { "65536", "Bypass", {} }, { "0", "Input", "dB" }, { "1", "Threshold", "dB" },
                { "2", "Bass", {} }, { "3", "Middle", {} }, { "4", "Treble", {} }, { "5", "Output", "dB" }
            };
            const auto bound = rigx::Manifest::bind(&m, "NeuralAmpModeler", params);
            if (bound.controls.size() != 5)
                return 1;
            for (const auto& c : bound.controls)
                if (params[std::size_t(c.index)].name != c.label)
                    return 1;
        }
    }
    const auto valid = juce::File(RIGX_FIXTURES).getChildFile("manifests/probe.json").loadFileAsString();
    for (const auto& bad : { valid.replace("Mod", "Invalid"), valid.replace("slider", "unknown"),
                              valid.replace("\"42\"", "false"), valid.replace("\"percent\"", "0") })
        if (rigx::Manifest::parse(bad, m).wasOk())
            return 1;
    if (rigx::Manifest::parse(valid, m).failed())
        return 1;
    const std::vector<rigx::Parameter> params { { "other", "Power", {}, 2 }, { "42", "Gain", "dB" } };
    auto bound = rigx::Manifest::bind(&m, "Probe", params);
    if (bound.controls.size() != 1 || bound.controls[0].index != 1)
        return 1;
    m.controls[0].id = "unknown";
    bound = rigx::Manifest::bind(&m, "Probe", params);
    return bound.theme == "generic" && bound.controls.size() == 2 && bound.controls[0].type == "toggle" ? 0 : 1;
}

int hostTest(const juce::String& format)
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000, 64);
    auto& graph = processor.getGraphEngine();
    auto& host = graph.pluginHost();
    if (auto status = host.scan(juce::File(RIGX_FIXTURES), false); status.failed())
    {
        std::cerr << status.getErrorMessage() << '\n';
        return 1;
    }
    for (const auto& d : host.getKnownPlugins().getTypes())
    {
        std::cout << d.pluginFormatName << ": " << d.name << '\n';
        if (d.name != "RigXProbe" || d.pluginFormatName != format)
            continue;
        for (int repeat = 0; repeat < 2; ++repeat)
        {
            if (auto status = graph.insertPlugin(3, d); status.failed())
            {
                std::cerr << status.getErrorMessage() << '\n';
                return 1;
            }
            auto* effect = graph.hostedEffect(3);
            if (! effect || effect->descriptor().controls.empty())
                return 1;
            const auto& controls = effect->descriptor().controls;
            const auto gain = std::find_if(controls.begin(), controls.end(),
                [](const auto& c) { return c.label.equalsIgnoreCase("Gain"); });
            if (gain == controls.end())
                return 1;
            const auto& control = *gain;
            const int i = control.index;
            std::cout << "PDC " << processor.getLatencySamples() << ", " << control.label
                      << " [" << control.id << "] " << effect->formatted(control) << '\n';
            const bool clap = format == "CLAP";
            if (processor.getLatencySamples() != 7 || graph.getLatencySamples() != 7
                || effect->write(-1, 0) || effect->write(i, std::numeric_limits<float>::quiet_NaN())
                || ! effect->write(i, -2) || effect->read(i) != 0.0f
                || ! effect->write(i, 2) || effect->read(i) != 1.0f
                || ! effect->write(i, 0.25f) || effect->formatted(control).isEmpty())
                return 1;
            if (clap && (effect->descriptor().id != "test.probe" || effect->formatted(control) != "25%"))
                return 1;
            juce::AudioBuffer<float> audio(2, 64);
            juce::MidiBuffer midi;
            audio.clear();
            processor.processBlock(audio, midi);
            audio.clear();
            audio.setSample(0, 0, 1);
            audio.setSample(1, 0, -1);
            processor.processBlock(audio, midi);
            const float peak = clap ? 0.875f : 0.625f;
            std::cout << "Aligned sample: " << audio.getSample(0, 7) << ", value: "
                      << effect->read(i).value_or(-1) << '\n';
            if (effect->read(i) != (clap ? 0.375f : 0.25f))
                return 1;
            for (int t = 0; t < 64; ++t)
            {
                const float expected = t == 7 ? peak : 0.0f;
                if (! (std::abs(audio.getSample(0, t) - expected) < 1.0e-5f
                    && std::abs(audio.getSample(1, t) + expected) < 1.0e-5f))
                    return 1;
            }
            if (! effect->write(i, 0.5f))
                return 1;
            audio.clear();
            processor.processBlock(audio, midi);
            if (effect->read(i) != 0.5f)
                return 1;
            processor.releaseResources();
            processor.prepareToPlay(48000, 64);
            if (! graph.clearSlot(3) || graph.hostedEffect(3) || processor.getLatencySamples() != 0)
                return 1;
            audio.clear();
            processor.processBlock(audio, midi);
        }
        processor.releaseResources();
        return 0;
    }
    std::cerr << "Missing fixture: " << format << '\n';
    return 1;
}

struct Render
{
    rigx::GraphEngine graph;
    juce::AudioBuffer<float> audio { 2, 64 };
    juce::MidiBuffer midi;

    void constant(float left, float right)
    {
        juce::FloatVectorOperations::fill(audio.getWritePointer(0), left, 64);
        juce::FloatVectorOperations::fill(audio.getWritePointer(1), right, 64);
        graph.processBlock(audio, midi);
    }

    ~Render() { graph.releaseResources(); }
};

juce::Result selectModel(Render& r, BuiltInType type, const juce::File& file)
{
    auto& graph = r.graph;
    if (auto result = graph.selectBuiltIn(0, type, file); result.failed())
        return result;
    for (int i = 0; i < 15000; ++i)
    {
        if (auto result = graph.modelLoadResult(0))
            return *result;
        juce::Thread::sleep(2);
    }
    return juce::Result::fail("Capture load timed out.");
}

bool loaded(const juce::Result& result)
{
    if (result.failed())
        std::cerr << result.getErrorMessage() << '\n';
    return result.wasOk();
}

int pluginStateTest()
{
    Render r;
    r.graph.prepareToPlay(48000, 64);
    auto& host = r.graph.pluginHost();
    if (! loaded(host.scan(juce::File(RIGX_FIXTURES), false)))
        return 1;
    juce::TemporaryFile file(".rigx");
    int tested = 0;
    for (const auto& d : host.getKnownPlugins().getTypes())
    {
        if (! loaded(r.graph.insertPlugin(0, d)))
            return 1;
        // The probe latches polarity privately, with no corresponding parameter.
        r.constant(0.8125f, 0);
        r.constant(0.125f, 0);
        const float expected = d.pluginFormatName == "CLAP" ? -0.25f : -0.125f;
        if (r.audio.getSample(0, 63) != expected || ! loaded(rigx::RigSerializer::save(file.getFile(), r.graph)))
            return 1;
        auto data = juce::JSON::parse(file.getFile());
        auto* slot = data["slots"][0].getDynamicObject();
        if (! slot || slot->getProperty("stateBase64").toString().isEmpty() || ! r.graph.clearSlot(0))
            return 1;
        if (! loaded(rigx::RigSerializer::restore(data, r.graph)))
            return 1;
        r.constant(0.125f, 0);
        std::cout << d.pluginFormatName << " restored sample " << r.audio.getSample(0, 63) << '\n';
        if (r.audio.getSample(0, 63) != expected || r.graph.getLatencySamples() != 7)
            return 1;
        auto* current = r.graph.hostedEffect(0);
        slot->setProperty("stateBase64", "broken!");
        if (rigx::RigSerializer::restore(data, r.graph).wasOk() || r.graph.hostedEffect(0) != current)
            return 1;
        if (d.pluginFormatName == "CLAP")
        {
            slot->setProperty("stateBase64", "AAAA");
            if (rigx::RigSerializer::restore(data, r.graph).wasOk() || r.graph.hostedEffect(0) != current)
                return 1;
        }
        ++tested;
    }
    return tested == 3 ? 0 : 1;
}

constexpr auto linearNam = R"({"version":"0.5.4","architecture":"Linear",
    "config":{"receptive_field":1,"bias":false},"weights":[0.5],
    "metadata":{"input_level_dbu":18},"sample_rate":48000})";
constexpr auto drive = R"({"in_shape":[null,null,1],"in_skip":0,"sample_rate":48000,
    "layers":[{"type":"dense","shape":[null,null,1],"activation":"tanh",
               "weights":[[[2.0]],[0.0]]}]})";

#if defined(_MSC_VER) && defined(_DEBUG)
thread_local int allocations = 0;
int __cdecl countAllocations(int op, void*, size_t, int, long, const unsigned char*, int)
{
    if (op == _HOOK_ALLOC || op == _HOOK_REALLOC)
        ++allocations;
    return true;
}
#endif

template<typename Fn>
bool allocationChecked(Fn render)
{
#if defined(_MSC_VER) && defined(_DEBUG)
    allocations = 0;
    const auto previous = _CrtSetAllocHook(countAllocations);
#endif
    render();
#if defined(_MSC_VER) && defined(_DEBUG)
    _CrtSetAllocHook(previous);
    if (allocations != 0)
    {
        std::cerr << "Render allocations: " << allocations << '\n';
        return false;
    }
#endif
    return true;
}

bool renderChecked(Render& r)
{
    return allocationChecked([&] { r.constant(0.25f, 0.25f); });
}

int conversionTest()
{
    juce::TemporaryFile file(".nam");
    const juce::String model = R"({"version":"0.5.4","architecture":"LSTM",
        "config":{"input_size":1,"hidden_size":1,"num_layers":1},
        "weights":[0,0,0,0,1,0,0,0,20,-20,0,20,0,0,1,0],"sample_rate":RATE})";
    for (const auto [trained, host] : { std::pair{48000, 44100}, {96000, 44100}, {44100, 96000}, {48000, 88200}, {48000, 96000}, {48000, 192000} })
    {
        Render r;
        r.graph.prepareToPlay(host, 64);
        if (! file.getFile().replaceWithText(model.replace("RATE", juce::String(trained)))
            || ! loaded(selectModel(r, BuiltInType::nam, file.getFile())))
            return 1;
        const auto latency = r.graph.getLatencySamples();
        auto capture = rigx::loadCapture(std::filesystem::path(file.getFile().getFullPathName().toWideCharPointer()),
                                         true, host, 512);
        float in[512] {}, out[1024] {};
        if (! allocationChecked([&]
            {
                for (int n : { 1, 63, 257, 512 })
                    capture->render(in, out, n);
            }))
            return 1;
        r.constant(0, 0); // JUCE sizes its graph output buffer on first render.
        in[0] = 0.1f;
        capture->render(in, out, 512);
        in[0] = 0;
        capture->render(in, out + 512, 512);
        if (std::max_element(out, out + 1024) - out != latency)
            return 1;
        for (int i = 0; i < 40; ++i)
            if (! renderChecked(r))
                return 1;
        for (int i = 0; i < 40; ++i)
            r.constant(0, 0);
        float peak = 0;
        int position = -1;
        for (int block = 0; block < 2 + latency / 64; ++block)
        {
            r.audio.clear();
            if (! block)
                for (int ch = 0; ch < 2; ++ch)
                    r.audio.setSample(ch, 0, 0.1f);
            r.graph.processBlock(r.audio, r.midi);
            for (int i = 0; i < 64; ++i)
                if (const auto v = r.audio.getSample(0, i); v > peak)
                {
                    peak = v;
                    position = block * 64 + i;
                }
        }
        std::cout << trained << " into " << host << ": reported " << latency << ", peak at " << position << " " << peak << '\n';
        if (position != latency || latency < 1 || peak < 0.08f * std::min(1.f, float(trained) / host))
            return 1;
        const auto tone = [host](int n) { return 0.01f * std::sin(float(n) * 6283.185307f / float(host)); };
        for (int block = 0; block < 100; ++block)
        {
            const int count = block % 2 ? 63 : 1;
            const int start = block / 2 * 64 + block % 2;
            juce::AudioBuffer<float> audio(r.audio.getArrayOfWritePointers(), 2, count);
            for (int i = 0; i < count; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    audio.setSample(ch, i, tone(start + i));
            r.graph.processBlock(audio, r.midi);
            for (int i = 0; i < count; ++i)
                if (start + i > latency * 2 && ! (std::abs(audio.getSample(0, i) - tone(start + i - latency)) < 0.00002f))
                    return 1;
        }
        if (! loaded(r.graph.swapSlots(0, 3)) || ! r.graph.setSlotBypassed(3, true))
            return 1;
        for (int i = 0; i < 40; ++i)
            r.constant(0, 0);
        for (int block = 0; block < 2 + latency / 64; ++block)
        {
            r.audio.clear();
            if (block == 0)
                r.audio.setSample(0, 0, 1);
            r.graph.processBlock(r.audio, r.midi);
            for (int i = 0; i < 64; ++i)
                if (r.audio.getSample(0, i) != (block * 64 + i == latency ? 1.f : 0.f))
                    return 1;
        }
    }
    return 0;
}

int foundryLevelsTest()
{
    using namespace rigx;
    juce::TemporaryFile tagged(".nam"), missing(".nam");
    for(int rate : {48000,44100,96000}) {
        // Linear resamples its IR on Reset. Isolate gain from the IR conversion.
        const auto fixture=juce::String(linearNam).replace("48000",juce::String(rate));
        if(!tagged.getFile().replaceWithText(fixture.replace("18}",R"(18,"output_level_dbu":21,"loudness":-24})"))
           || !missing.getFile().replaceWithText(fixture.replace("18}","null}"))) return 20;
        Render r;
        r.graph.prepareToPlay(rate,64);
        if(!loaded(selectModel(r,BuiltInType::nam,tagged.getFile()))) return 21;
        auto& m=r.graph.models[0];
        m.route=CaptureRoute::dual;
        m.interfaceDbu=15;
        auto check=[&](float db) {
            for(int j=0;j<60;++j) r.constant(.25f,-.125f);
            const float expected=.125f*juce::Decibels::decibelsToGain(db);
            for(int j=0;j<64;++j)
                if(!(std::abs(r.audio.getSample(0,j)-expected)<.0001f
                    && std::abs(r.audio.getSample(1,j)+expected*.5f)<.0001f)) {
                    std::cerr<<"Rate "<<rate<<" expected "<<expected<<" got "<<r.audio.getSample(0,j)<<" / "<<r.audio.getSample(1,j)<<" metadata "<<m.captureDbu.load()<<" "<<m.outputDbu.load()<<" "<<m.loudnessDb.load()<<std::endl;
                    return false;
                }
            return true;
        };
        if(!m.hasInput || !m.hasOutput || !m.hasLoudness) {
            std::cerr<<"Missing metadata "<<m.hasInput.load()<<m.hasOutput.load()<<m.hasLoudness.load()<<std::endl;
            return 22;
        }
        if(!check(-3)) return 22;
        m.outputRef=OutputReference::calibrated;
        if(rate==48000) {
            float last=r.audio.getSample(0,63);
            for(int n=0;n<15;++n) {
                r.constant(.25f,-.125f);
                for(int j=0;j<64;++j) {
                    float y=r.audio.getSample(0,j);
                    if(!(y>=last-1.e-6f && y-last<.00011f)) return 23;
                    last=y;
                }
            }
            if(std::abs(last-.125f*juce::Decibels::decibelsToGain(3.f))>1.e-5f) return 24;
        }
        if(!check(3)) return 25;
        m.interfaceDbu=12;
        if(!check(3)) return 26;
        m.outputRef=OutputReference::normalized;
        if(!check(0)) return 27;
        m.inputRef=InputReference::off;
        if(!check(6)) return 28;
        m.inputRef=InputReference::manual;
        m.manualDbu=21;
        if(!check(-3)) return 29;
        juce::var state;
        if(!loaded(RigSerializer::capture(r.graph,state))) return 30;
        const auto slot=state["slots"][0];
        if(double(slot["input_level_dbu"])!=18 || double(slot["output_level_dbu"])!=21
            || double(slot["loudness"])!=-24) return 37;
        m.manualDbu=12;
        m.inputRef=InputReference::off;
        m.outputRef=OutputReference::raw;
        if(!loaded(RigSerializer::restore(juce::JSON::parse(juce::JSON::toString(state)),r.graph,true))
           || m.inputRef!=InputReference::manual || m.outputRef!=OutputReference::normalized
           || std::abs(m.manualDbu-21.f)>.001f || !check(-3)) return 31;
        if(!loaded(selectModel(r,BuiltInType::nam,missing.getFile()))) return 32;
        m.inputRef=InputReference::metadata;
        m.interfaceDbu=18;
        if(m.hasInput || m.hasOutput || m.hasLoudness || !check(0)) return 33;
        m.outputRef=OutputReference::calibrated;
        if(!check(0)) return 34;
        m.inputRef=InputReference::legacy;
        if(!check(6)) return 35;
    }
    return 0;
}

int calibrationTest()
{
    using namespace rigx;
    if(auto error=foundryLevelsTest()) return error;
    InputCheck check;
    std::array<float,257> a{},b{};
    for(int rate:{44100,48000,96000}) {
        check.prepare(rate);
        check.start();
        int n=rate*10-1;
        a.fill(.25f); b.fill(.5f);
        while(n>0) { int step=std::min(n,257); check.process(a.data(),b.data(),step); n-=step; }
        if(check.result().done()) return 1;
        a[0]=.75f; a[1]=1; b[1]=1;
        check.process(a.data(),b.data(),257);
        auto m=check.result();
        if(!m.done() || std::abs(m.left-.75f)>.001f || std::abs(m.right-.5f)>.001f) return 2;
        check.start();
        if(check.result().done()) return 3;
        check.process(a.data(),b.data(),257);
        if(check.result().left!=1) return 4;
        check.cancel();
        if(check.result().left!=0) return 5;
    }
    Render r;
    r.graph.prepareToPlay(48000,64);
    juce::TemporaryFile file(".nam");
    if(!file.getFile().replaceWithText(linearNam) || !loaded(selectModel(r,BuiltInType::nam,file.getFile()))) return 6;
    juce::var state;
    if(!loaded(RigSerializer::capture(r.graph,state))) return 7;
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& graph=processor.getGraphEngine();
    if(!loaded(RigSerializer::restore(state,graph,true))) return 8;
    RigXAudioProcessorEditor editor(processor);
    auto* chain=findWidget<SignalChainView>(editor);
    if(!chain) return 9;
    chain->select(0);
    auto* menu=findWidget<juce::ComboBox>(editor,"Interface profile");
    if(!findWidget<juce::TextButton>(editor,"DC Block")) return 38;
    auto* inputMode=findWidget<juce::ComboBox>(editor,"Input Cal");
    auto* outputMode=findWidget<juce::ComboBox>(editor,"Output Mode");
    if(!inputMode || inputMode->getNumItems()!=4 || !outputMode || outputMode->getNumItems()!=3) return 36;
    auto* start=findWidget<juce::TextButton>(editor,"Input peak check");
    auto* undo=findWidget<juce::TextButton>(editor,"Undo");
    auto* redo=findWidget<juce::TextButton>(editor,"Redo");
    if(!menu || !menu->isVisible() || menu->getNumItems()!=11 || !start || !undo || !redo) return 10;
    auto& m=graph.models[0];
    if(std::abs(m.interfaceDbu-12.f)>.001f) return 11;
    for(int j=0;j<menu->getNumItems();++j)
        if(menu->getItemText(j).contains("MOTU M4")) menu->setSelectedItemIndex(j,juce::sendNotificationSync);
    if(m.profileId!="motu-m4" || m.interfaceDbu!=16 || m.inputDb!=0) return 12;
    undo->onClick();
    if(m.profileId.isNotEmpty() || std::abs(m.interfaceDbu-12.f)>.001f) return 13;
    redo->onClick();
    if(m.profileId!="motu-m4" || std::abs(m.interfaceDbu-16.f)>.001f) return 14;
    juce::AudioBuffer<float> audio(2,64);
    juce::MidiBuffer midi;
    start->onClick();
    for(int i=0;i<7500;++i) {
        for(int c=0;c<2;++c) juce::FloatVectorOperations::fill(audio.getWritePointer(c),.25f,64);
        graph.processBlock(audio,midi);
    }
    auto result=graph.inputCheck.result();
    if(!result.done() || std::abs(result.left-.25f)>.001f
        || std::abs(audio.getSample(0,63)-.125f*juce::Decibels::decibelsToGain(-2.f))>1.e-5f) return 15;
    if(!loaded(RigSerializer::capture(graph,state))
        || !loaded(RigSerializer::restore(juce::JSON::parse(juce::JSON::toString(state)),r.graph,true))
        || r.graph.models[0].profileId!="motu-m4" || std::abs(r.graph.models[0].interfaceDbu-16.f)>.001f) return 16;
    auto* drawer=findWidget<BlockFaceplateView>(editor);
    drawer->sync();
    editor.setSize(1000,600);
    if(!checkEditorImage(editor)) return 17;
    auto path=juce::SystemStats::getEnvironmentVariable("RIGX_CAL_PREVIEW",{});
    if(path.isNotEmpty()) {
        juce::FileOutputStream out(juce::File(path).getChildFile("calibration.png"));
        out.setPosition(0); out.truncate();
        juce::PNGImageFormat().writeImageToStream(editor.createComponentSnapshot(editor.getLocalBounds()),out);
    }
    return 0;
}

int foundryTransparencyTest()
{
    using namespace rigx;
    Render r;
    r.graph.prepareToPlay(48000,64);
    if(!loaded(selectModel(r,BuiltInType::nam,juce::File(RIGX_A2_FILE)))) return 14;
    auto reference=loadCapture(std::filesystem::path(RIGX_A2_FILE),true,48000,512);
    r.graph.models[0].inputRef=InputReference::off;
    juce::MemoryBlock recording;
    auto path=juce::SystemStats::getEnvironmentVariable("RIGX_INTEGRITY_DI",{});
    if(path.isNotEmpty() && (!juce::File(path).loadFileAsData(recording) ||
        recording.getSize()==0 || recording.getSize()%sizeof(float))) return 15;
    const int length=path.isEmpty()?48000:int(recording.getSize()/sizeof(float));
    float peak=0,err=0;
    double tail=0;
    for(int start=-1024;start<length+48000;start+=64) {
        float input[64]{},output[64]{};
        if(start>=0 && start<length) {
            if(path.isEmpty()) {
                for(int i=0;i<64;++i) input[i]=float(.63*std::sin(.09*(start+i))+.23*std::sin(.31*(start+i)));
            } else recording.copyTo(input,start*sizeof(float),std::min(64,length-start)*sizeof(float));
        }
        for(int ch=0;ch<2;++ch) r.audio.copyFrom(ch,0,input,64);
        reference->render(input,output,64);
        r.graph.processBlock(r.audio,r.midi);
        if(start<0) continue;
        for(int j=0;j<64;++j) {
            if(!std::isfinite(output[j])) return 16;
            if(start+j>=length+24000 && start+j<length+48000) tail+=output[j];
            peak=std::max(peak,std::abs(output[j]));
            for(int ch=0;ch<2;++ch) {
                const float delta=std::abs(output[j]-r.audio.getSample(ch,j));
                if(!std::isfinite(delta)) return 17;
                err=std::max(err,delta);
            }
        }
    }
    std::cout<<"A2 source frames "<<length<<" reference peak "<<peak<<" max error "<<err<<std::endl;
    r.graph.models[0].dcBlock=true;
    double filtered=0;
    for(int i=0;i<48000;i+=64) {
        r.constant(0,0);
        if(i>=24000) for(int j=0;j<64;++j) filtered+=r.audio.getSample(0,j);
    }
    std::cout<<"A2 quiet mean before "<<tail/24000<<" after "<<filtered/24000<<std::endl;
    return peak>1.e-5f && err<1.e-6f && std::isfinite(filtered) ? 0 : 18;
}

int foundryLifecycleTest()
{
    using namespace rigx;
    Render r;
    auto& graph=r.graph;
    graph.prepareToPlay(48000,64);
    juce::TemporaryFile a(".nam"),b(".nam"),bad(".nam"),missing(".nam");
    auto fileA=a.getFile(),fileB=b.getFile();
    if(!fileA.replaceWithText(linearNam) ||
       !fileB.replaceWithText(juce::String(linearNam).replace("[0.5]","[0.75]")) ||
       !bad.getFile().replaceWithText("invalid")) return 1;
    auto request=[&](juce::File file){return loaded(graph.selectBuiltIn(0,BuiltInType::nam,file));};
    auto finish=[&] {
        for(int n=0;n<10000;++n) {
            if(auto result=graph.modelLoadResult(0)) return loaded(*result);
            juce::Thread::sleep(1);
        }
        return false;
    };
    if(!request(bad.getFile()) || !request(fileB) || !request(fileA) || !finish()
       || graph.getSlot(0)->fileA!=fileA) return 2;
    auto& settings=graph.models[0];
    settings.inputRef=InputReference::off;
    settings.route=CaptureRoute::dual;
    settings.profileId="test-profile";
    for(int i=0;i<32;++i) r.constant(.25f,-.25f);
    juce::var state;
    if(!loaded(RigSerializer::capture(graph,state))) return 3;
    if(selectModel(r,BuiltInType::nam,bad.getFile()).wasOk() || graph.getSlot(0)->fileA!=fileA) return 4;
    r.constant(.25f,-.25f);
    if(r.audio.getSample(0,63)!=.125f) return 5;
    std::atomic<int> blocks{0},failure{0};
    {
        std::jthread audio([&](std::stop_token stop) {
            float last=.125f;
            while(!stop.stop_requested()) {
                int allocs=0,frees=0;
                startJamAllocationCheck(allocs);
                trackRealtimeFrees(&frees);
                r.constant(.25f,-.25f);
                trackRealtimeFrees(nullptr);
                endJamAllocationCheck();
                if(allocs || frees) failure=6;
                for(int j=0;j<64;++j) {
                    const float v=r.audio.getSample(0,j);
                    if(!(v>=.12499f && v<=.18751f && std::abs(v-last)<.00014f
                         && std::abs(v+r.audio.getSample(1,j))<1.e-6f)) failure=7;
                    last=v;
                }
                ++blocks;
                std::this_thread::yield();
            }
        });
        for(int i=0;i<32;++i) {
            if(!request(i%2?fileA:fileB) || !finish()) return 8;
            if(i%4==0) juce::Thread::sleep(2);
        }
        if(!request(fileB) || !finish()) return 9;
        juce::Thread::sleep(5);
        if(!request(bad.getFile()) || !loaded(RigSerializer::restore(state,graph,true))) return 10;
        if(graph.loading(0) || graph.getSlot(0)->fileA!=fileA) return 11;
        juce::Thread::sleep(5);
    }
    std::cout<<"Concurrent blocks "<<blocks.load()<<" failure "<<failure.load()<<std::endl;
    if(failure) return failure.load();
    if(blocks<32) return 12;
    for(int i=0;i<32;++i) r.constant(.25f,-.25f);
    if(r.audio.getSample(0,63)!=.125f) return 13;
    // A host change during a job must not install the obsolete rate.
    if(!request(fileB)) return 14;
    graph.releaseResources();
    graph.prepareToPlay(44100,64);
    if(!finish() || graph.getSlot(0)->fileA!=fileB) return 15;
    for(int i=0;i<32;++i) r.constant(.25f,-.25f);
    graph.releaseResources();
    graph.prepareToPlay(96000,64);
    graph.releaseResources();
    graph.prepareToPlay(44100,64);
    if(graph.modelLoadResult(0).has_value() || !finish()) return 16;
    for(int i=0;i<32;++i) r.constant(.25f,-.25f);
    if(!(r.audio.getSample(0,63)>.19f && r.audio.getSample(0,63)<.22f)) return 17;
    auto offline=state.clone();
    offline["slots"][0].getDynamicObject()->setProperty("a",missing.getFile().getFullPathName());
    if(!loaded(RigSerializer::restore(offline,graph,true)) || !graph.getSlot(0)->unavailable.isObject()) return 18;
    r.constant(.25f,-.25f);
    if(r.audio.getSample(1,63)!=-.25f) return 19;
    juce::var saved;
    if(!loaded(RigSerializer::capture(graph,saved)) ||
        saved["slots"][0]["interfaceProfile"].toString()!="test-profile") return 20;
    saved["slots"][0].getDynamicObject()->setProperty("a",fileA.getFullPathName());
    if(!loaded(RigSerializer::restore(saved,graph,true)) || graph.getSlot(0)->unavailable.isObject()
       || settings.route!=CaptureRoute::dual || settings.profileId!="test-profile") return 21;
    if(!request(fileB) || !graph.clearSlot(0) || graph.loading(0)) return 22;
    if(!request(fileA) || !finish() || graph.getSlot(0)->fileA!=fileA) return 23;
    if(!loaded(selectModel(r,BuiltInType::nam,juce::File(RIGX_A2_FILE)))) return 24;
    int delay=graph.getLatencySamples();
    if(delay<=0 || !loaded(RigSerializer::capture(graph,state))) return 25;
    auto lost=juce::JSON::parse(juce::JSON::toString(state));
    lost["slots"][0].getDynamicObject()->setProperty("a",missing.getFile().getFullPathName());
    if(!loaded(RigSerializer::restore(lost,graph,true)) || graph.getLatencySamples()!=delay) return 26;
    for(int pos=0;pos<delay+128;pos+=64) {
        r.audio.clear();
        if(pos==0) r.audio.setSample(1,0,.75f);
        graph.processBlock(r.audio,r.midi);
        for(int j=0;j<64;++j)
            if(r.audio.getSample(1,j)!=(pos+j==delay?.75f:0.f)) return 27;
    }
    lost["slots"][0].getDynamicObject()->setProperty("captureHostHz",96000);
    if(!loaded(RigSerializer::restore(lost,graph,true)) || graph.getLatencySamples()!=0) return 28;
    if(!loaded(RigSerializer::restore(state,graph,true)) || graph.getLatencySamples()!=delay
        || graph.getSlot(0)->unavailable.isObject()) return 29;
    return 0;
}

int foundryIntegrityTest()
{
    using namespace rigx;
    for(int rate : {44100,48000,96000,192000}) {
        Render r;
        juce::TemporaryFile file(".nam");
        auto model=juce::String(linearNam).replace("48000",juce::String(rate))
            .replace("false","true").replace("[0.5]","[1.0,0.125]");
        r.graph.prepareToPlay(rate,64);
        if(!file.getFile().replaceWithText(model) || !loaded(selectModel(r,BuiltInType::nam,file.getFile()))) return 1;
        auto& m=r.graph.models[0];
        m.route=CaptureRoute::dual;
        m.inputRef=InputReference::off;
        if(m.dcBlock || r.graph.getLatencySamples()!=0) return 2;
        for(int i=0;i<rate/64/10;++i) r.constant(0,0);
        m.foundryPeak.exchange(0);
        r.constant(2,-3);
        if(r.audio.getSample(0,63)!=2.125f || r.audio.getSample(1,63)!=-2.875f
           || m.foundryPeak.exchange(0)!=2.875f) return 3;
        // An isolated bad sample must not poison the other side or subsequent audio.
        r.audio.clear();
        r.audio.setSample(0,1,std::numeric_limits<float>::quiet_NaN());
        r.audio.setSample(0,2,std::numeric_limits<float>::infinity());
        r.audio.setSample(1,2,.5f);
        r.graph.processBlock(r.audio,r.midi);
        if(r.audio.getSample(1,2)!=.625f || r.audio.getSample(0,1)!=.125f || r.audio.getSample(0,2)!=.125f) return 4;
        for(int i=0;i<rate/64;++i) r.constant(.125f,-.25f);
        float last=.25f,worst=0;
        m.dcBlock=true;
        for(int i=0;i<rate/64;++i) {
            r.constant(.125f,-.25f);
            for(int j=0;j<64;++j) {
                const float a=r.audio.getSample(0,j), b=r.audio.getSample(1,j);
                if(!(std::abs(a+2*b)<1.e-6f)) return 5;
                worst=std::max(worst,std::abs(a-last));
                last=a;
            }
        }

        std::cout<<rate<<" Hz: DC residual "<<last<<", toggle peak step "<<worst<<std::endl;
        if(worst>.26f/int(rate*.02) || std::abs(last)>1.e-7f || r.graph.getLatencySamples()!=0) return 6;
        juce::var state;
        if(!loaded(RigSerializer::capture(r.graph,state))) return 7;
        m.dcBlock=false;
        if(!loaded(RigSerializer::restore(state,r.graph,true)) || !m.dcBlock) return 8;
        for(int hz : {5,41,82,1000}) {
            double energy=0;
            for(int start=0;start<2*rate;start+=64) {
                for(int j=0;j<64;++j) {
                    r.audio.setSample(0,j,float(.5*std::sin(juce::MathConstants<double>::twoPi*hz*(start+j)/rate)));
                    r.audio.setSample(1,j,0);
                }
                r.graph.processBlock(r.audio,r.midi);
                for(int j=0;j<64 && start+j<2*rate;++j) if(start+j>=rate) {
                    if(!(std::abs(r.audio.getSample(1,j))<1.e-7f)) return 9;
                    double x=r.audio.getSample(0,j);
                    energy+=x*x;
                }
            }
            double db=10*std::log10(8*energy/rate);
            std::cout<<hz<<" Hz gain "<<db<<" dB"<<std::endl;
            if(!(std::abs(db+10*std::log10(1.+25./(hz*hz)))<.0001)) return 10;
        }
        m.dcBlock=false;
        for(int n=0;n<rate/64/20;++n) r.constant(0,0);
        if(r.audio.getSample(0,63)!=.125f) return 11;
        m.inputDb=24;
        m.outputDb=24;
        for(int n=0;n<rate/64/20;++n) r.constant(.5f,0);
        const float g=juce::Decibels::decibelsToGain(24.f);
        if(!(std::abs(r.audio.getSample(0,63)-(.5f*g+.125f)*g)<.001f)) return 12;
        r.constant(std::numeric_limits<float>::max(),0);
        r.constant(0,0);
        if(!(std::abs(r.audio.getSample(0,63)-.125f*g)<1.e-5f)) return 13;
    }
    return foundryTransparencyTest();
}

int foundryChannelsTest()
{
    using namespace rigx;
    Render r;
    juce::TemporaryFile file(".nam");
    r.graph.prepareToPlay(48000,64);
    if (!file.getFile().replaceWithText(linearNam) || !loaded(selectModel(r,BuiltInType::nam,file.getFile()))) return 1;
    auto& mode=r.graph.models[0].route;
    const float v=.125f*juce::Decibels::decibelsToGain(-6.f);
    auto check=[&](float l,float right) {
        for(int i=0;i<20;++i) r.constant(.25f,-.25f);
        return std::abs(r.audio.getSample(0,63)-l)<1.e-5f && std::abs(r.audio.getSample(1,63)-right)<1.e-5f;
    };
    if(!check(0,0)) return 2;
    mode=CaptureRoute::left;
    if(!check(v,v)) return 3;
    mode=CaptureRoute::right;
    if(!check(-v,-v)) return 4;
    mode=CaptureRoute::dual;
    if(!check(v,-v)) return 5;
    juce::var state;
    if(!loaded(RigSerializer::capture(r.graph,state))) return 6;
    mode=CaptureRoute::sum;
    if(!loaded(RigSerializer::restore(state,r.graph,true)) || mode!=CaptureRoute::dual) return 7;
    auto slot=state["slots"][0];
    auto& params=*slot["parameters"].getArray();
    if(params.size()<5 || params[params.size()-5]["id"].toString()!="channelMode") return 8;
    params.removeLast(5);
    r.graph.models[0].dcBlock=true;
    slot.getDynamicObject()->setProperty("stateBase64",juce::Base64::toBase64(juce::JSON::toString(slot["parameters"],true)));
    if(!loaded(RigSerializer::restore(state,r.graph,true)) || mode!=CaptureRoute::sum || r.graph.models[0].dcBlock || r.graph.models[0].inputRef!=InputReference::legacy || !check(0,0)) return 9;
    for(int rate : {44100,48000,96000}) {
        Render pair, mono;
        for(auto* x : {&pair,&mono}) {
            x->graph.prepareToPlay(rate,64);
            if(!loaded(selectModel(*x,BuiltInType::nam,juce::File(RIGX_A2_FILE)))) return 10;
        }
        pair.graph.models[0].route=CaptureRoute::dual;
        mono.graph.models[0].route=CaptureRoute::right;
        if(pair.graph.getLatencySamples()!=mono.graph.getLatencySamples()) return 11;
        float difference=0;
        for(int i=0;i<64;++i) {
            float b=i<30?.1f:0.f;
            pair.constant(i%2?.6f:-.3f,b);
            mono.constant(0,b);
            for(int j=0;j<64;++j) {
                float y=pair.audio.getSample(1,j);
                if(!(std::abs(y-mono.audio.getSample(1,j))<1.e-6f)) return 12;
                difference+=std::abs(y-pair.audio.getSample(0,j));
            }
        }
        if(!(difference>.01f)) return 13;
    }
    return 0;
}

int namTest()
{
    Render r;
    juce::TemporaryFile linear(".nam");
    if (! linear.getFile().replaceWithText(linearNam))
        return 1;
    r.graph.prepareToPlay(44100, 64);
    if (! loaded(selectModel(r, BuiltInType::nam, juce::File(RIGX_A2_FILE))) || r.graph.getLatencySamples() <= 0)
        return 1;
    r.constant(0, 0);
    for (int n = 0; n < 16; ++n)
        if (! renderChecked(r))
            return 1;
    if (! (r.audio.getMagnitude(0, 64) > 1.e-8f) || std::abs(r.audio.getSample(0, 63) - 0.25f) < 1.e-4f)
        return 1;
    if (! loaded(selectModel(r, BuiltInType::nam, linear.getFile())))
        return 1;
    for (int i = 0; i < 10; ++i)
        r.constant(0.25f, 0.25f);
    if (! std::isfinite(r.audio.getSample(0, 63)) || r.audio.getSample(0, 63) <= 0)
        return 1;
    r.graph.releaseResources();
    r.graph.prepareToPlay(48000, 64);
    if (! loaded(selectModel(r, BuiltInType::nam, linear.getFile())))
        return 1;
    for (int i = 0; i < 10; ++i)
        r.constant(0.25f, 0.25f);
    if (r.graph.models[0].captureDbu != 18.0f
        || std::abs(r.audio.getSample(0, 63) - 0.125f * juce::Decibels::decibelsToGain(-6.0f)) > 1.0e-5f)
        return 1;
    if (! loaded(selectModel(r, BuiltInType::nam, juce::File(RIGX_A2_FILE))))
        return 1;
    for (int n = 0; n < 16; ++n)
        if (! renderChecked(r))
            return 1;
    const auto peak = r.audio.getMagnitude(0, 64);
    std::cout << "A2 peak: " << peak << '\n';
    if (! std::isfinite(peak) || peak <= 1.0e-8f || std::abs(peak - 0.25f) < 1.0e-4f)
        return 1;
    r.graph.releaseResources();
    r.graph.prepareToPlay(44100, 64);
    r.constant(0.25f, -0.25f);
    if(r.graph.modelLoadResult(0).has_value() || !r.graph.loading(0)
       || r.audio.getSample(0,63)!=.25f || r.audio.getSample(1,63)!=-.25f) return 1;
    for(int n=0;n<10000;++n) {
        if(auto result=r.graph.modelLoadResult(0)) {
            if(!loaded(*result) || r.graph.getLatencySamples()!=130) return 1;
            for(int j=0;j<32;++j) r.constant(.25f,.25f);
            return std::abs(r.audio.getSample(0,63)-.25f)>1.e-5f ? 0 : 1;
        }
        juce::Thread::sleep(1);
    }
    return 1;
}

int aidaTest()
{
    Render r;
    juce::TemporaryFile pedal(".aidax");
    r.graph.prepareToPlay(48000, 64);
    if (! pedal.getFile().replaceWithText(drive)
        || ! loaded(selectModel(r, BuiltInType::aidax, pedal.getFile())))
        return 1;
    r.graph.models[0].outputDb = -6;
    for (int n = 0; n < 12; ++n)
        r.constant(0.25f, 0.25f);
    if (! renderChecked(r))
        return 1;
    const float expected = std::tanh(0.5f) * juce::Decibels::decibelsToGain(-6.0f);
    if (std::abs(r.audio.getSample(0, 63) - expected) > 1.0e-5f
        || std::abs(r.audio.getSample(1, 63) - expected) > 1.0e-5f)
        return 1;
    const auto recurrent = R"({"in_shape":[null,null,1],"metadata":{"samplerate":"48000"},
        "layers":[{"type":"lstm","shape":[null,null,1],
                   "weights":[[[0,0,1,0]],[[0,0,0,0]],[0,0,0,0]]},
                  {"type":"dense","shape":[null,null,1],"weights":[[[1]],[0]]}]})";
    if (! pedal.getFile().replaceWithText(juce::String(recurrent).replace("48000", "44100"))
        || ! selectModel(r, BuiltInType::aidax, pedal.getFile()).getErrorMessage().contains("44100")
        || ! renderChecked(r) || std::abs(r.audio.getSample(0, 63) - expected) > 1.0e-5f)
        return 1;
    if (! pedal.getFile().replaceWithText(recurrent)
        || ! loaded(selectModel(r, BuiltInType::aidax, pedal.getFile())))
        return 1;
    for (int n = 0; n < 12; ++n)
        if (! renderChecked(r))
            return 1;
    const float lstm = 0.5f * std::tanh(std::tanh(0.25f)) * juce::Decibels::decibelsToGain(-6.0f);
    return std::abs(r.audio.getSample(0, 63) - lstm) < 1.0e-5f ? 0 : 1;
}

int swapTest()
{
    Render r;
    juce::TemporaryFile pedal(".json"), amp(".nam");
    r.graph.prepareToPlay(48000, 64);
    if (! pedal.getFile().replaceWithText(drive) || ! amp.getFile().replaceWithText(linearNam)
        || ! loaded(selectModel(r, BuiltInType::aidax, pedal.getFile())))
        return 1;
    for (int n = 0; n < 10; ++n)
        r.constant(0.25f, 0.25f);
    float last = r.audio.getSample(0, 63);
    if (! loaded(r.graph.selectBuiltIn(0, BuiltInType::nam, amp.getFile())))
        return 1;
    int after = 0;
    for (int block = 0; block < 5000 && after < 12; ++block)
    {
        if (auto result = r.graph.modelLoadResult(0))
        {
            if (! loaded(*result))
                return 1;
            ++after;
        }
        else
            juce::Thread::sleep(1);
        if (! renderChecked(r))
            return 1;
        for (int i = 0; i < 64; ++i)
        {
            const auto x = r.audio.getSample(0, i);
            if (! std::isfinite(x) || x < 0.06f || std::abs(x - last) > 0.001f)
                return 1;
            last = x;
        }
    }
    return after == 12 && std::abs(last - 0.125f * juce::Decibels::decibelsToGain(-6.0f)) < 1.0e-5f ? 0 : 1;
}

// Coherent 48 kHz tones: allow filter tails to settle before measuring.
double response(Render& r, int hz, float amplitude = 0.01f, int harmonic = 1)
{
    double real = 0, imag = 0;
    const double step = juce::MathConstants<double>::twoPi * hz / 48000;
    const int blocks = hz % 50 == 0 ? 15 : 75;
    for (int block = 0; block < 128 + blocks; ++block)
    {
        r.audio.clear();
        for (int i = 0; i < 64; ++i)
            r.audio.setSample(0, i, amplitude * float(std::sin(step * (64 * block + i))));
        r.graph.processBlock(r.audio, r.midi);
        if (block < 128)
            continue;
        if (r.audio.getMagnitude(1, 0, 64) > 1.e-6f)
            return NAN;
        for (int i = 0; i < 64; ++i)
        {
            const double phase = harmonic * step * (64 * block + i);
            real += r.audio.getSample(0, i) * std::cos(phase);
            imag += r.audio.getSample(0, i) * std::sin(phase);
        }
    }
    return juce::Decibels::gainToDecibels(std::hypot(real, imag) / (32 * blocks * amplitude));
}

int squeezeLiftTest()
{
    Render r;
    r.graph.prepareToPlay(48000, 64);
    auto& s = r.graph.effects[0];
    s.squeeze.attack = 1;
    if (! loaded(r.graph.selectBuiltIn(0, BuiltInType::squeeze)))
        return 1;
    for (int i = 0; i < 20; ++i)
        r.constant(1, -0.1f);
    const float compressed = juce::Decibels::decibelsToGain(-15.f);
    if (std::abs(r.audio.getSample(0, 63) - compressed) > 1.e-5f
        || std::abs(r.audio.getSample(1, 63) + 0.1f * compressed) > 1.e-5f)
        return 1;
    s.squeeze.mix = 0.5f;
    for (int i = 0; i < 16; ++i)
        r.constant(1, 0);
    if (std::abs(r.audio.getSample(0, 63) - (1 + compressed) / 2) > 1.e-5f)
        return 1;
    s.lift.level = 24;
    if (! loaded(r.graph.selectBuiltIn(0, BuiltInType::lift)) || !(std::abs(response(r, 1000) - 24) < 0.01))
        return 1;
    s.lift.tilt = 6;
    const auto bass = response(r, 100);
    const auto treble = response(r, 8000);
    return bass < 20 && treble > 28 && response(r, 8000, 2) < treble - 1 ? 0 : 1;
}

int contourTest()
{
    Render r;
    r.graph.prepareToPlay(48000, 64);
    auto& eq = r.graph.effects[0].contour;
    if (! loaded(r.graph.selectBuiltIn(0, BuiltInType::contour)))
        return 1;
    eq.bands[1].hz = 600;
    eq.bands[2].hz = 3200;
    for (int j = 0; j < 4; ++j)
    {
        auto& b = eq.bands[j];
        b.gain = j % 2 ? 9.f : -9.f;
        const auto db = response(r, int(b.hz.load()));
        const double expected = b.gain * (j == 0 || j == 3 ? 0.5 : 1.0);
        if (! (std::abs(db - expected) < 0.05))
        {
            std::cerr << "Band " << j << ": " << db << " dB, expected " << expected << '\n';
            return 1;
        }
        b.gain = 0;
    }
    eq.bands[0].cut = eq.bands[3].cut = true;
    eq.bands[0].hz = 200;
    eq.bands[3].hz = 5000;
    eq.output = -3;
    return response(r, 50) < -25 && response(r, 18000) < -30
        && std::abs(response(r, 1000) + 3) < 0.5 ? 0 : 1;
}

int dirtTest(bool yellowOnly = false)
{
    for (auto type : { BuiltInType::verdant, BuiltInType::riot, BuiltInType::velvet, BuiltInType::yellowDrive })
    {
        if ((type == BuiltInType::yellowDrive) != yellowOnly)
            continue;
        Render r;
        r.graph.prepareToPlay(48000, 64);
        auto& d = r.graph.effects[0].dirt(type);
        d.drive = 0.85f;
        if (! loaded(r.graph.selectBuiltIn(0, type)))
            return 1;
        const int delay = r.graph.getLatencySamples();
        if (delay <= 0)
            return 1;
        r.constant(0, 0); // JUCE sizes the graph output on its first render.
        for (bool high : { true, false, true })
        {
            d.fourX = high;
            bool stable = true;
            if (! allocationChecked([&]
                {
                    for (int b = 0; b < 24; ++b)
                    {
                        r.constant(0.7f, -0.4f);
                        for (int ch = 0; ch < 2; ++ch)
                            for (int i = 0; i < 64; ++i)
                                stable &= std::abs(r.audio.getSample(ch, i)) < 1;
                    }
                }) || ! stable || r.graph.getLatencySamples() != delay)
                return 1;
            const auto fundamental = response(r, 500, 0.5f);
            const auto third = response(r, 500, 0.5f, 3);
            if (yellowOnly)
            {
                const auto second = response(r, 500, 0.5f, 2);
                if (! (second > fundamental - 45 && second < fundamental - 10))
                {
                    std::cerr << "Yellow Drive H2: " << second - fundamental << " dBc\n";
                    return 1;
                }
            }
            const auto loud = response(r, 500, 1.f);
            if (! (fundamental > -12 && third > fundamental - 20 && third < fundamental - 6
                   && loud < fundamental - 4))
            {
                std::cerr << rigx::nativeEffect(type)->name << ": " << fundamental << ", " << third << ", " << loud << '\n';
                return 1;
            }
            for (int block = 0; block < 128; ++block)
                r.constant(0, 0);
            float peak = 0;
            int position = -1;
            for (int start = 0; start <= delay + 64; start += 64)
            {
                r.audio.clear();
                if (start == 0)
                    r.audio.setSample(0, 0, 0.0001f);
                r.graph.processBlock(r.audio, r.midi);
                for (int i = 0; i < 64; ++i)
                    if (const float level = std::abs(r.audio.getSample(0, i)); level > peak)
                    {
                        position = start + i;
                        peak = level;
                    }
            }
            if (position != delay)
            {
                std::cerr << rigx::nativeEffect(type)->name << ": impulse at " << position << ", PDC " << delay << '\n';
                return 1;
            }
        }
    }
    return 0;
}

int nativeStateTest()
{
    {
        using namespace rigx;
        RigXAudioProcessor plugin;
        plugin.prepareToPlay(48000,128);
        auto& graph=plugin.getGraphEngine();
        if(!loaded(graph.selectBuiltIn(0,BuiltInType::halo))) return 81;
        auto* mode=graph.spatialHost[0][haloStart];
        if(!mode || mode->getNumSteps()!=5) return 82;
        {
            BlockFaceplateView face(graph);
            face.setSize(1270,420);
            face.showSlot(0,"HALO");
            auto* effect=findWidget<juce::ComboBox>(face,"Effect");
            auto* vibe=findWidget<juce::ComboBox>(face,"Vibe Mode");
            auto* cross=findWidget<juce::Slider>(face,"Crossover");
            auto* pan=findWidget<juce::ComboBox>(face,"Pan Law");
            if(!effect || !vibe || !cross || !pan) return 86;
            const char* names[]={"Optical Tremolo","Bias Tremolo","Harmonic Tremolo","Uni-Vibe","Auto-Pan"};
            for(int i:{0,1,2,3,4,0,3}) {
                mode->setValueNotifyingHost(i*.25f);
                face.sync();
                if(effect->getText()!=names[i] || vibe->getParentComponent()->isVisible()!=(i==3)
                   || cross->getParentComponent()->isVisible()!=(i==2)
                   || pan->getParentComponent()->isVisible()!=(i==4)) return 87;
            }
        }
        auto id=MidiLearnEngine::parameter(graph,0,"expression");
        if(!graph.midiLearn.bind({id,0xb0,1,11})) return 83;
        juce::AudioBuffer<float> audio(2,128);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(1,11,127),0);
        for(int n=0;n<40;++n) {
            audio.clear();
            plugin.processBlock(audio,midi);
            midi.clear();
        }
        if(graph.spatialHost[0][haloStart+12]->getValue()<.99f) return 84;
        // HALO 0.9.81 host contract. Use non-default values in both serializers.
        constexpr const char* keys[]={"mode","vibe","cross","pan","rate","wave","clock",
                                    "division","tap","depth","mix","target","expression","heel","toe"};
        constexpr float values[]={.75f,1,.375f,1,.32f,.5f,1,.625f,1,.85f,.72f,2.f/3,1,.84f,.16f};
        static_assert(std::size(keys)==std::size(values) && haloStart+std::size(keys)==spatialCount);
        auto matches=[&] {
            for(size_t i=0;i<std::size(keys);++i)
                if(std::abs(graph.spatialHost[0][haloStart+i]->getValue()-values[i])>1.e-6f)
                    return false;
            return true;
        };
        for(size_t i=0;i<std::size(keys);++i) {
            auto* param=dynamic_cast<juce::AudioProcessorParameterWithID*>(graph.spatialHost[0][haloStart+i]);
            if(!param || param->paramID!=juce::String("slot1.halo.")+keys[i]) return 88;
            param->setValueNotifyingHost(values[i]);
        }
        if(!matches()) return 89;
        juce::TemporaryFile haloFile(".rigx");
        if(!loaded(RigSerializer::save(haloFile.getFile(),graph))) return 90;
        auto clearControls=[&] {
            graph.midiLearn.remove(id);
            for(size_t i=0;i<std::size(keys);++i)
                graph.spatialHost[0][haloStart+i]->setValueNotifyingHost(0);
        };
        clearControls();
        if(!loaded(RigSerializer::restore(juce::JSON::parse(haloFile.getFile()),graph))
           || !matches() || !graph.midiLearn.find(id)) return 91;
        juce::MemoryBlock saved;
        plugin.getStateInformation(saved);
        clearControls();
        plugin.setStateInformation(saved.getData(),int(saved.getSize()));
        if(!matches() || !graph.midiLearn.find(id)) return 85;
        midi.addEvent(juce::MidiMessage::controllerEvent(1,11,0),0);
        for(int n=0;n<40;++n) {
            audio.clear();
            plugin.processBlock(audio,midi);
            midi.clear();
        }
        if(graph.spatialHost[0][haloStart+12]->getValue()>.01f) return 92;
    }
    rigx::NativeSettings controls;
    juce::AudioBuffer<float> silence(2, 37);
    for (const auto& effect : rigx::nativeEffects)
    {
        if(effect.type==rigx::BuiltInType::halo)
            controls.spatial.set(rigx::haloStart,.75f);
        auto node = rigx::makeNativeEffect(effect.type, controls);
        for (double rate : { 44100., 96000. })
        {
            node->prepare(rate, 128);
            silence.clear();
            if (! allocationChecked([&] { node->process(silence); }) || silence.getMagnitude(0, 37) != 0)
                return 1;
            if(effect.type==rigx::BuiltInType::halo) {
                silence.setSample(0,0,.8f);
                if(!allocationChecked([&]{ node->process(silence); }) ||
                   silence.getMagnitude(0,37)==0 || node->latencySamples()!=0) return 88;
            }
        }
    }
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000, 64);
    auto& graph = processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library = findWidget<PresetBrowser>(editor);
    auto* chain = findWidget<SignalChainView>(editor);
    auto* undo = findWidget<juce::TextButton>(editor, "Undo");
    auto* redo = findWidget<juce::TextButton>(editor, "Redo");
    auto* ab = findWidget<juce::TextButton>(editor, "A/B");
    if (! library || ! chain || ! undo || ! redo || ! ab || library->items.size() < 10)
        return 1;
    const char* labels[] { "Threshold", "Level", "Drive", "Gain", "Fuzz", "Mid 1 Gain" };
    for (int i = 0; i < 6; ++i)
    {
        chain->select(i);
        library->activate(i + 4);
        auto* dial = findWidget<juce::Slider>(editor, labels[i]);
        if (! dial || chain->title(i) != rigx::nativeEffects[i].name)
            return 1;
        dial->setValue(0.75, juce::sendNotificationSync);
    }
    undo->onClick();
    if (graph.effects[5].contour.bands[1].gain != 0)
        return 1;
    redo->onClick();
    if (graph.effects[5].contour.bands[1].gain != 9)
        return 1;
    chain->select(2);
    auto* quality = findWidget<juce::ComboBox>(editor, "Oversampling");
    if (! quality)
        return 1;
    quality->setSelectedId(1, juce::sendNotificationSync);
    ab->onClick();
    graph.effects[2].verdant.drive = 0.25f;
    ab->onClick();
    if (graph.effects[2].verdant.drive != 0.75f || graph.effects[2].verdant.fourX || ! checkEditorImage(editor))
        return 1;
    juce::TemporaryFile file(".rigx");
    Render restored;
    restored.graph.prepareToPlay(48000, 64);
    if (! loaded(rigx::RigSerializer::save(file.getFile(), graph))
        || ! loaded(rigx::RigSerializer::restore(juce::JSON::parse(file.getFile()), restored.graph)))
        return 1;
    auto& bank = restored.graph.effects;
    return bank[0].squeeze.threshold == -15 && bank[1].lift.level == 18
        && bank[2].verdant.drive == 0.75f && ! bank[2].verdant.fourX && bank[3].riot.drive == 0.75f
        && bank[4].velvet.drive == 0.75f && bank[5].contour.bands[1].gain == 9
        && loaded(restored.graph.swapSlots(2, 8)) && bank[8].verdant.drive == 0.75f ? 0 : 1;
}

int analogDriveTest()
{
    if (dirtTest(true))
        return 1;
    Render r;
    r.graph.prepareToPlay(48000, 64);
    auto& metal = r.graph.effects[0].chainsaw;
    metal.drive = metal.low = metal.colour = 0;
    if (! loaded(r.graph.selectBuiltIn(0, BuiltInType::chainsaw)))
        return 1;
    for (const int centre : { 90, 1200 })
    {
        auto& control = centre == 90 ? metal.low : metal.colour;
        const int spacing = centre == 90 ? 10 : 100;
        for (const int hz : { centre - spacing, centre, centre + spacing })
        {
            control = 0;
            const double neutral = response(r, hz, 0.001f);
            control = 14;
            const double boost = response(r, hz, 0.001f) - neutral;
            if (! (hz == centre ? std::abs(boost - 14) < 0.05 : boost < 13.6))
            {
                std::cerr << "Chainsaw " << hz << " Hz: " << boost << " dB\n";
                return 1;
            }
        }
        control = 0;
    }
    return 0;
}

int modulationTest()
{
    for (auto type : { BuiltInType::blueChorus, BuiltInType::dimension,
                       BuiltInType::jetFlange, BuiltInType::warmPhase })
    {
        rigx::NativeSettings s;
        auto node = rigx::makeNativeEffect(type, s);
        node->prepare(48000, 64);
        juce::AudioBuffer<float> buffer(2, 64);
        float previous[2] {}, step = 0, peak = 0, tail = 0, spread = 0, monoError = 0;
        bool finite = true;
        if (! allocationChecked([&]
        {
            for (int block = 0; block < 1800; ++block)
            {
                if (block == 100 || block == 500)
                {
                    s.blueChorus.stereo = true;
                    s.blueChorus.depth = s.jetFlange.depth = s.warmPhase.depth = 1;
                    s.blueChorus.rate = s.jetFlange.rate = s.warmPhase.rate = 3;
                    s.dimension.mode = block == 100 ? 4 : 2;
                    s.jetFlange.manual = block == 100 ? 12.f : 0.5f;
                    s.jetFlange.resonance = block == 100 ? 0.9f : -0.9f;
                    s.warmPhase.resonance = 0.85f;
                }
                for (int i = 0; i < 64; ++i)
                {
                    const float x = block < 900 ? 0.15f * float(std::sin(juce::MathConstants<double>::twoPi
                                                                      * (block * 64 + i) / 192)) : 0.f;
                    buffer.setSample(0, i, x);
                    buffer.setSample(1, i, x);
                }
                node->process(buffer);
                for (int i = 0; i < 64; ++i)
                {
                    const float diff = std::abs(buffer.getSample(0, i) - buffer.getSample(1, i));
                    if (block < 100) monoError = std::max(monoError, diff);
                    if (block > 150 && block < 900) spread = std::max(spread, diff);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const auto y = buffer.getSample(ch, i);
                        finite &= std::isfinite(y);
                        step = std::max(step, std::abs(y - previous[ch]));
                        previous[ch] = y;
                        peak = std::max(peak, std::abs(y));
                        if (block >= 1700) tail = std::max(tail, std::abs(y));
                    }
                }
            }
        })) return 1;
        if (! finite || peak > 1 || spread < 0.005f || step > 0.06f || tail > 1.e-5f
            || (type == BuiltInType::blueChorus && monoError > 1.e-6f))
        {
            std::cerr << rigx::nativeEffect(type)->name << " peak " << peak << ", spread " << spread
                      << ", step " << step << ", tail " << tail << '\n';
            return 1;
        }
    }
    return 0;
}

int bucketDelayTest()
{
    for (const int ms : { 20, 300, 600 })
    {
        rigx::NativeSettings s;
        s.bucketDelay.extended = ms == 600;
        s.bucketDelay.time = ms == 20 ? 0.f : 1.f;
        s.bucketDelay.mix = 1;
        s.bucketDelay.feedback = 0.7f;
        auto node = rigx::makeNativeEffect(BuiltInType::bucketDelay, s);
        constexpr int rate = 48000;
        const int period = ms * (rate / 1000);
        const int repeats = ms == 20 ? 30 : 4;
        juce::AudioBuffer<float> audio(2, period * repeats + 256);
        audio.clear();
        audio.setSample(0, 0, 0.1f);
        node->prepare(rate, audio.getNumSamples());
        if (! allocationChecked([&] { node->process(audio); })
            || audio.getMagnitude(0, 0, period) != 0 || audio.getSample(0, period) <= 0
            || audio.getMagnitude(1, 0, audio.getNumSamples()) != 0)
            return 1;
        auto magnitude = [&](int repeat, int hz)
        {
            double re = 0, im = 0;
            for (int i = 0; i < 256; ++i)
            {
                const auto angle = juce::MathConstants<double>::twoPi * hz * i / rate;
                const auto sample = audio.getSample(0, repeat * period + i);
                re += sample * std::cos(angle);
                im += sample * std::sin(angle);
            }
            return std::hypot(re, im);
        };
        const auto low = magnitude(3, 300) / magnitude(1, 300);
        const auto high = magnitude(3, 8000) / magnitude(1, 8000);
        if (! (low > 0.45 && low < 0.5 && high < low * 0.05)
            || (ms == 20 && magnitude(30, 300) > 1.e-5))
            return 1;
    }
    Render r;
    r.graph.prepareToPlay(48000, 64);
    r.graph.effects[0].bucketDelay.time = 0;
    if (! loaded(r.graph.selectBuiltIn(0, BuiltInType::bucketDelay)))
        return 1;
    r.constant(1, 1);
    r.graph.setSlotBypassed(0, true);
    r.constant(0, 0);
    r.constant(0, 0);
    r.graph.setSlotBypassed(0, false);
    for (int i = 0; i < 32; ++i)
    {
        r.constant(0, 0);
        if (r.audio.getMagnitude(0, 64) != 0)
            return 1;
    }
    return 0;
}

int analogStateTest()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000, 64);
    auto& graph = processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library = findWidget<PresetBrowser>(editor);
    auto* chain = findWidget<SignalChainView>(editor);
    auto* undo = findWidget<juce::TextButton>(editor, "Undo");
    auto* redo = findWidget<juce::TextButton>(editor, "Redo");
    auto* ab = findWidget<juce::TextButton>(editor, "A/B");
    if (! library || ! chain || ! undo || ! redo || ! ab || library->items.size() < 17)
        return 1;
    const char* labels[] { "Drive", "High/Color", "Depth", "Mix", "Manual", "Resonance", "Intensity" };
    for (int i = 0; i < 7; ++i)
    {
        chain->select(i);
        library->activate(i + 10);
        auto* dial = findWidget<juce::Slider>(editor, labels[i]);
        if (! dial || chain->title(i) != rigx::nativeEffects[6 + i].name)
            return 1;
        dial->setValue(0.75, juce::sendNotificationSync);
    }
    if (processor.getTailLengthSeconds() < 40)
        return 1;
    chain->select(3);
    auto* four = findWidget<juce::TextButton>(editor, "Mode 4");
    if (! four)
        return 1;
    four->onClick();
    undo->onClick();
    if (graph.effects[3].dimension.mode != 1)
        return 1;
    redo->onClick();
    ab->onClick();
    graph.effects[3].dimension.mode = 2;
    ab->onClick();
    if (graph.effects[3].dimension.mode != 4 || ! checkEditorImage(editor))
        return 1;
    graph.effects[6].bucketDelay.extended = true;
    graph.effects[2].blueChorus.stereo = true;
    graph.effects[0].yellowDrive.fourX = false;
    juce::TemporaryFile file(".rigx");
    Render r;
    r.graph.prepareToPlay(48000, 64);
    if (! loaded(rigx::RigSerializer::save(file.getFile(), graph))
        || ! loaded(rigx::RigSerializer::restore(juce::JSON::parse(file.getFile()), r.graph)))
        return 1;
    for (int i = 0; i < 7; ++i)
    {
        const auto type = graph.getSlot(i)->type;
        if (r.graph.getSlot(i)->type != type)
            return 1;
        const auto saved = rigx::RigSerializer::bindings(graph, i, type, nullptr);
        const auto recalled = rigx::RigSerializer::bindings(r.graph, i, type, nullptr);
        for (std::size_t j = 0; j < saved.size(); ++j)
            if (std::abs(saved[j].read() - recalled.at(j).read()) > 1.e-5f)
                return 1;
    }
    return 0;
}

int gateTest()
{
    Render r;
    auto& gate = r.graph.gates[0];
    gate.thresholdDb = -30;
    gate.attackMs = 0;
    gate.holdMs = 2;
    gate.releaseMs = 1;
    if (r.graph.selectBuiltIn(0, BuiltInType::gate).failed())
        return 1;
    r.graph.prepareToPlay(48000, 64);
    r.constant(0.5f, 0.001f);
    if (r.audio.getSample(1, 63) < 0.00099f)
        return 1;
    gate.stereoLink = false;
    r.constant(0.5f, 0.001f);
    if (r.audio.getSample(1, 63) < 0.00099f)
        return 1;
    for (int n = 0; n < 12; ++n)
        r.constant(0.5f, 0.001f);
    std::cout << "Quiet channel peak: " << r.audio.getMagnitude(1, 0, 64) << '\n';
    if (r.audio.getMagnitude(1, 0, 64) >= 1.0e-7f || r.audio.getSample(0, 63) < 0.49f)
        return 1;

    // The post gate should hear the original input, not the attenuated mixer output.
    r.graph.setPathGains(0.01f, 0.0f);
    auto& post = r.graph.gates[9];
    post.thresholdDb = -30;
    post.attackMs = post.holdMs = post.releaseMs = 0;
    post.rms = true;
    if (r.graph.selectBuiltIn(9, BuiltInType::gate).failed())
        return 1;
    for (int n = 0; n < 32; ++n)
        r.constant(0.5f, 0.001f);
    if (r.audio.getMagnitude(0, 64) > 1.0e-7f)
        return 1;
    post.inputTap = true;
    r.constant(0.5f, 0.001f);
    return std::abs(r.audio.getSample(0, 63) - 0.005f) < 1.0e-6f ? 0 : 1;
}

bool writeImpulse(const juce::File& file, float amplitude)
{
    juce::WavAudioFormat wav;
    auto stream = file.createOutputStream();
    if (! stream)
        return false;
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wav.createWriterFor(stream.get(), 48000, 1, 24, {}, 0));
    if (! writer)
        return false;
    stream.release();
    juce::AudioBuffer<float> impulse(1, 32);
    impulse.clear();
    impulse.setSample(0, 0, amplitude);
    return writer->writeFromAudioSampleBuffer(impulse, 0, 32);
}

int assetCatalogTest()
{
    using Catalog=rigx::AssetCatalog;
    using Health=Catalog::Health;
    using Kind=Catalog::Kind;
    Catalog installed(juce::File{});
    if (installed.discover().failed()) return 1;
    installed.verify();
    int rigs=0, models=0, local=0, uses=0;
    for (const auto& item:installed.entries)
    {
        if (!item.factory || item.expected.isEmpty() || item.duplicateOf.isNotEmpty()) return 2;
        if (item.kind==Kind::rig)
        {
            if (item.health!=Health::ready || item.distribution!="included") return 3;
            ++rigs;
            auto dependencies=installed.dependencies(juce::JSON::parse(item.file),item.file,{});
            if (dependencies.empty()) return 4;
            for (const auto& d:dependencies)
            {
                if (d.kind!=Kind::nam || !d.reference.startsWith("factory://")) return 5;
                ++uses;
            }
        }
        else
        {
            if (item.kind!=Kind::nam || item.creator!="Amalgam Audio" || item.distribution!="local-only") return 6;
            ++models;
            if (item.health==Health::ready) ++local;
            else if (item.health!=Health::missing) return 7;
        }
    }
    std::cout<<rigs<<" presets, "<<uses<<" NAM references, "<<local<<"/"<<models<<" local captures verified"<<std::endl;
    if (rigs!=25 || uses!=27 || models!=5) return 8;
    juce::TemporaryFile temp;
    auto root=temp.getFile(), factory=root.getChildFile("Factory"), user=root.getChildFile("Personal");
    auto session=user.getChildFile("Original"), moved=user.getChildFile("Moved session");
    if (factory.createDirectory().failed() || session.createDirectory().failed()) return 9;
    struct Cleanup {juce::File dir; ~Cleanup(){dir.deleteRecursively();}} cleanup{root};
    Catalog assets(user,factory);
    auto preset=session.getChildFile("Test.rigx");
    for (auto ref:{"factory://../file.nam","factory://bad.wav","rig://../escape.wav",
                   "library://../escape.wav","library://C:/file.wav","rig://sub//file.nam"})
        if (assets.resolve(ref,preset)!=juce::File()) return 10;
    auto a=session.getChildFile("Cab A.wav"), b=session.getChildFile("Cab B.wav");
    if (!writeImpulse(a,.5f) || !writeImpulse(b,.25f)) return 11;
    RigXAudioProcessor proc;
    proc.prepareToPlay(48000,64);
    auto& graph=proc.getGraphEngine();
    if (graph.selectBuiltIn(0,BuiltInType::dualIR,a,b).failed() || rigx::RigSerializer::save(preset,graph).failed()) return 12;
    auto data=juce::JSON::parse(preset);
    auto slot=data["slots"][0];
    if (slot["a"].toString()!=a.getFullPathName() || slot["relativeA"].toString()!="rig://Cab A.wav"
        || slot["relativeB"].toString()!="rig://Cab B.wav") return 13;
    if (!session.moveFileTo(moved)) return 14;
    auto relocated=moved.getChildFile("Test.rigx");
    RigXAudioProcessorEditor editor(proc);
    if (editor.loadPreset(relocated).failed() || graph.getSlot(0)->fileA!=moved.getChildFile("Cab A.wav")
        || graph.getSlot(0)->fileB!=moved.getChildFile("Cab B.wav")) return 15;
    if (!moved.getChildFile("Cab A.wav").copyFileTo(user.getChildFile("Copy.wav"))) return 16;
    auto model=user.getChildFile("Test.aidax");
    if (!model.replaceWithText("{}")) return 17;
    if (assets.discover().failed()) return 18;
    assets.verify();
    int duplicates=0;
    for (auto& asset:assets.entries)
    {
        if (asset.factory || asset.health!=Health::ready || asset.distribution!="unknown") return 19;
        if (asset.duplicateOf.isNotEmpty()) ++duplicates;
    }
    if (duplicates!=1) return 20;
    auto deps=assets.dependencies(juce::JSON::parse(R"({"slots":[{"type":"aidax","a":"library://Test.aidax"},
        {"type":"hosted","plugin":"available"},{"type":"hosted","plugin":"missing"},
        {"type":"namPedal","a":"library://Missing.nam"},{"type":"irReverb","a":"rig://Cab B.wav"}]})"),relocated,{"available"});
    if (deps.size()!=5 || !deps[0].available || !deps[1].available || deps[2].available
        || deps[3].available || !deps[4].available || deps[4].slot!=5) return 21;
    auto f=factory.getChildFile("Test.rigx"), manifest=factory.getChildFile("Factory.rigassets");
    if (!f.replaceWithText("{}")) return 22;
    auto text=juce::String(R"({"version":1,"assets":[{"id":"rig.test","kind":"rig","path":"Test.rigx",
        "creator":"RigX","source":"Test","distribution":"included","sha256":"HASH"}]})").replace("HASH",Catalog::digest(f));
    if (!manifest.replaceWithText(text) || assets.discover().failed()) return 23;
    if (!f.replaceWithText("changed")) return 24;
    assets.verify();
    if (assets.entries.front().health!=Health::changed || !f.deleteFile()) return 25;
    assets.verify();
    if (assets.entries.front().health!=Health::missing) return 26;
    if (!manifest.replaceWithText(text.replace("Test.rigx","../Test.rigx")) || assets.discover().wasOk()
        || assets.entries.empty() || assets.entries.front().factory) return 27;
    return 0;
}

int templatesTest()
{
    namespace t = rigx::templates;
    using rigx::RigSerializer;
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& g=processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    editor.setSize(1400,900);
    auto* grip=findWidget<juce::Component>(editor,"Resize slot editor");
    auto* panel=findWidget<BlockFaceplateView>(editor);
    if(!grip || !panel || grip->getMouseCursor()!=juce::MouseCursor::UpDownResizeCursor) return 80;
    auto drag=[&](float y) {
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),{5.f,y},
            juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,
            grip,grip,{}, {5,4},{},1,y!=4);
    };
    const int before=panel->getHeight(), top=grip->getY();
    grip->mouseDown(drag(4));
    grip->mouseDrag(drag(-76));
    if(panel->getHeight()!=before+80 || grip->getY()!=top-80) return 81;
    grip->mouseDown(drag(4));
    grip->mouseDrag(drag(104));
    if(panel->getHeight()!=before-20 || grip->getBottom()!=panel->getY()) return 82;
    grip->mouseDoubleClick(drag(4));
    if(panel->getHeight()!=before) return 83;
    g.inputMode=1;
    for (int kind=t::empty; kind<=t::bass; ++kind)
    {
        editor.createRig(kind);
        const int layout=kind==t::empty ? 1 : kind==t::wetDryWet || kind==t::parallel ? 3 : 2;
        if (g.routing().layout!=layout || g.inputMode!=1) return 10+kind;
        if (layout==1) continue;
        auto& p=g.paths;
        const auto slot=[&](int branch){return g.routing().sections[size_t(branch+1)].start;};
        if (kind==t::wide || kind==t::centre)
        {
            const bool wide=kind==t::wide;
            if (!p[0].mono || !p[1].mono || p[0].pan!=(wide?-1.f:0.f)
                || p[1].pan!=(wide?1.f:0.f) || p[1].blend!=(wide?1.f:.5f)) return 20+kind;
        }
        else if (kind==t::bass)
        {
            if (g.split.mode!=rigx::SplitMode::crossover || std::abs(g.split.frequencyHz-180.f)>.1f
                || p[0].blend!=1.f || p[1].blend!=1.f) return 30;
        }
        else
        {
            auto verb=slot(layout==2?0:2);
            if (g.getSlot(verb)->type!=BuiltInType::ambientFdnVerb) return 40+kind;
            bool wet=false;
            for (const auto& c:RigSerializer::bindings(g,verb,BuiltInType::ambientFdnVerb,nullptr))
                if (c.id=="mix") wet=c.read()==1.f;
            if (!wet) return 50+kind;
            if (layout==3)
            {
                auto delay=slot(kind==t::parallel?1:0);
                if (g.getSlot(delay)->type!=BuiltInType::bucketDelay || g.effects[delay].bucketDelay.mix!=1.f
                    || p[2].pan!=(kind==t::parallel?0.f:1.f)) return 60+kind;
            }
        }
    }
    juce::TemporaryFile a(".wav"), b(".wav"), model(".nam"), modelB(".nam"), preset(".rigx");
    if (!writeImpulse(a.getFile(),.5f) || !writeImpulse(b.getFile(),.25f)) return 71;
    editor.createRig(t::acoustic,a.getFile(),b.getFile());
    if (g.getSlot(0)->type!=BuiltInType::dualIR || g.getSlot(0)->fileB!=b.getFile()) return 72;
    if (!model.getFile().replaceWithText(linearNam) || !modelB.getFile().replaceWithText(linearNam)) return 73;
    juce::var amps;
    if (t::make(t::wide,1,amps,model.getFile(),modelB.getFile()).failed()
        || RigSerializer::restore(amps,g,true).failed()) return 74;
    if (g.getSlot(3)->type!=BuiltInType::nam || g.getSlot(6)->fileA!=modelB.getFile()) return 75;
    if (RigSerializer::save(preset.getFile(),g).failed()) return 76;
    g.paths[0].pan=0;
    if (editor.loadPreset(preset.getFile()).failed() || g.paths[0].pan!=-1.f) return 77;
    return 0;
}

// Optional local benchmark. Never instantiate third-party plugins in normal CTest runs.
int profileReverb()
{
    using namespace rigx;
    Render r;
    auto& g=r.graph;
    g.setTemplate(RoutingPlan::serial);
    g.prepareToPlay(48000,128);
    auto dir=juce::File(RIGX_ASSETS).getChildFile("starter_pack/Factory/NAM");
    auto ir=dir.getChildFile("Strymon Bigsky/01_BigSky_Cloud_AmbientWash_7.5s.wav");
    auto catalog=juce::XmlDocument::parse(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                          .getChildFile("RigX/Plugins-v1.xml"));
    if (!catalog || !ir.existsAsFile()) return 1;
    juce::KnownPluginList plugins;
    for (auto* child:catalog->getChildIterator())
    {
        juce::PluginDescription desc;
        if (desc.loadFromXml(*child)) plugins.addType(desc);
    }
    auto measure=[&](const char* name)
    {
        juce::AudioBuffer<float> block(2,128);
        std::vector<double> times;
        times.reserve(6000);
        int late=0,clip=0;
        float peak=0,delta=0;
        double phase=0;
        for (int k=-500;k<6000;++k)
        {
            for (int i=0;i<128;++i)
            {
                phase+=.04;
                float x=float(.1*(sin(phase)+sin(phase*1.51)+sin(phase*2.13)));
                for(int c=0;c<2;++c) block.setSample(c,i,x);
            }
            auto start=juce::Time::getHighResolutionTicks();
            g.processBlock(block,r.midi);
            double ms=1000*juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks()-start);
            if(k<0) continue;
            times.push_back(ms);
            late+=ms>128./48;
            float level=block.getMagnitude(0,128);
            peak=std::max(peak,level);
            delta=std::max(delta,std::abs(block.getSample(0,127)-float(.1*(sin(phase)+sin(phase*1.51)+sin(phase*2.13)))));
            clip+=level>=1;
        }
        std::sort(times.begin(),times.end());
        std::cout<<name<<" median "<<times[3000]<<" p99 "<<times[5940]<<" max "<<times.back()
                 <<" ms late "<<late<<" clip "<<clip<<" peak "<<peak<<" delta "<<delta<<std::endl;
    };
    if (!loaded(g.selectBuiltIn(2,BuiltInType::irReverb,ir))) return 2;
    measure("Cloud");
    for (auto d:plugins.getTypes())
        if (d.name=="TONEX" && d.pluginFormatName=="VST3")
        {
            if (!loaded(g.insertPlugin(1,d))) return 3;
            measure("TONEX + Cloud");
            g.clearSlot(2);
            measure("TONEX");
            return 0;
        }
    return 4;
}

// Check both tails against a known stereo response, including samples on
// either side of the FFT boundary, after a reset and with uneven buffers.
bool staggeredReverbTest()
{
    using namespace rigx;
    juce::TemporaryFile wav(".wav");
    juce::WavAudioFormat format;
    auto stream=wav.getFile().createOutputStream();
    if (!stream) return false;
    std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
    if (!writer) return false;
    stream.release();
    constexpr int n=4096;
    juce::AudioBuffer<float> ir(2,n);
    ir.clear();
    for (int j:{0,511,512,1537})
    {
        ir.setSample(0,j,.5f);
        ir.setSample(1,j+37,-.5f);
    }
    if (!writer->writeFromAudioSampleBuffer(ir,0,n)) return false;
    writer.reset();
    ReverbIRSettings controls;
    controls.mix=1;
    controls.lowCut=controls.highCut=0;
    controls.decay=.4f;
    IRReverbNode verb(controls);
    if (verb.load(wav.getFile()).failed()) return false;
    verb.prepare(48000,128);
    for (int size:{128,97})
    {
        verb.resetTail();
        juce::AudioBuffer<float> block(2,size);
        for (int offset=0;offset<n;offset+=size)
        {
            block.clear();
            if (!offset) for (int c=0;c<2;++c) block.setSample(c,0,1);
            verb.process(block);
            for (int i=0;i<size && i+offset<n;++i)
                for (int c=0;c<2;++c)
                {
                    float expected=ir.getSample(c,i+offset)*(.4f+.6f*std::exp(-12.f*(offset+i)/n));
                    if (!(std::abs(block.getSample(c,i)-expected)<1.e-5f)) return false;
                }
        }
    }
    return true;
}

int pedalLoaderTest()
{
    using namespace rigx;
    if (!staggeredReverbTest()) return 18;
    juce::TemporaryFile wav(".wav"),model(".nam");
    if (!writeImpulse(wav.getFile(),.5f) || !model.getFile().replaceWithText(linearNam)) return 1;
    ReverbIRSettings settings;
    settings.delay=1;
    settings.lowCut=settings.highCut=0;
    settings.mix=.5f;
    IRReverbNode verb(settings);
    if (verb.load(wav.getFile()).failed()) return 2;
    verb.prepare(48000,64);
    juce::AudioBuffer<float> block(2,64);
    block.clear();
    block.setSample(0,0,1);
    verb.process(block);
    if (std::abs(block.getSample(0,0)-.5f)>.001f || std::abs(block.getSample(0,48)-.5f)>.001f
        || block.getMagnitude(1,0,64)>.001f) return 3;

    Render r;
    auto& g=r.graph;
    g.prepareToPlay(48000,64);
    if (!loaded(selectModel(r,BuiltInType::namPedal,model.getFile()))) return 4;
    for (int i=0;i<40;++i) r.constant(.5f,.5f);
    if (std::abs(r.audio.getSample(0,63)-.1253f)>.002f) return 5;
    g.models[0].pedalMix=0;
    for (int i=0;i<16;++i) r.constant(.25f,.25f);
    if (std::abs(r.audio.getSample(0,63)-.25f)>.001f) return 6;
    if (g.selectBuiltIn(9,BuiltInType::irReverb,wav.getFile()).failed()) return 7;
    g.reverbs[9].delay=71;
    auto state=RigSerializer::snapshot(g);
    g.clearSlot(0);
    g.clearSlot(9);
    g.reverbs[9].delay=0;
    g.models[0].pedalMix=1;
    if (!loaded(RigSerializer::restore(state,g,true)) || g.getSlot(9)->type!=BuiltInType::irReverb
        || g.getSlot(0)->type!=BuiltInType::namPedal || g.reverbs[9].delay!=71
        || g.models[0].pedalMix!=0 || g.tailSeconds()<.25) return 8;

    // Optional local captures are never packaged as fixtures.
    auto dir=juce::File(RIGX_ASSETS).getChildFile("starter_pack/Factory/NAM/Strymon Bigsky");
    auto files=dir.findChildFiles(juce::File::findFiles,false,"*.wav");
    for (auto file:files)
    {
        if (!loaded(g.selectBuiltIn(9,BuiltInType::irReverb,file))) return 9;
        r.constant(.1f,.1f);
        float peak=0;
        for (int i=0;i<1500;++i)
        {
            r.constant(0,0);
            auto x=r.audio.getMagnitude(0,64);
            if (!std::isfinite(x)) return 10;
            peak=std::max(peak,x);
        }
        if (peak<1.e-7f) return 11;
    }
    if (files.size()>1)
    {
        files.sort();
        RigXAudioProcessor processor;
        processor.prepareToPlay(48000,128);
        auto& graph=processor.getGraphEngine();
        if (!loaded(graph.selectBuiltIn(0,BuiltInType::irReverb,files[0]))) return 12;
        RigXAudioProcessorEditor editor(processor);
        auto* panel=findWidget<BlockFaceplateView>(editor);
        if (!panel) return 13;
        panel->showSlot(0,"IR Reverb");
        auto* forward=findWidget<juce::TextButton>(*panel,">");
        if (!forward || !forward->isVisible() || !forward->onClick) return 14;
        forward->onClick();
        if (graph.getSlot(0)->fileA!=files[1] || !checkEditorImage(*panel)) return 15;
        auto* undo=findWidget<juce::TextButton>(editor,"Undo");
        if (!undo || !undo->onClick) return 16;
        undo->onClick();
        if (graph.getSlot(0)->fileA!=files[0]) return 17;
    }
    std::cout<<"Rendered "<<files.size()<<" local reverb impulses\n";
    return 0;
}

int cabinetTest()
{
    juce::TemporaryFile a(".wav"), b(".wav");
    Render r;
    auto& cab = r.graph.cabinets[9];
    cab.blend = 0;
    if (! writeImpulse(a.getFile(), 0.5f) || ! writeImpulse(b.getFile(), 0.25f))
        return 1;
    auto result = r.graph.selectBuiltIn(9, BuiltInType::dualIR, a.getFile(), b.getFile());
    if (result.failed())
    {
        std::cerr << result.getErrorMessage() << '\n';
        return 1;
    }
    r.graph.prepareToPlay(48000, 64);
    r.constant(1, -1);
    float last = r.audio.getSample(0, 63);
    if (std::abs(last - 0.5f) > 1.0e-5f)
        return 1;
    cab.blend = 1;
    for (int n = 0; n < 16; ++n)
    {
        r.constant(1, -1);
        for (int i = 0; i < 64; ++i)
        {
            const float value = r.audio.getSample(0, i);
            if (! std::isfinite(value) || std::abs(last - value) > 0.0004f)
                return 1;
            last = value;
        }
    }
    if (std::abs(last - 0.25f) > 1.0e-5f)
        return 1;
    cab.invertB = true;
    cab.blend = 2.0f / 3.0f;
    for (int n = 0; n < 17; ++n)
        r.constant(1, -1);
    const float residual = r.audio.getMagnitude(0, 64);
    std::cout << "Cancellation peak: " << residual << '\n';
    if (residual >= 1.0e-5f)
        return 1;
    cab.blend = 0;
    cab.postHP = 200;
    for (int n = 0; n < 48; ++n)
        r.constant(1, -1);
    if (r.audio.getMagnitude(0, 64) >= 1.0e-5f)
        return 1;
    cab.captureIncludesCab = true;
    for (int n = 0; n < 17; ++n)
        r.constant(1, -1);
    return r.audio.getSample(0, 63) == 1 && r.audio.getSample(1, 63) == -1 ? 0 : 1;
}

int crossoverTest()
{
    Render r;
    r.graph.split.mode = rigx::SplitMode::crossover;
    r.graph.split.frequencyHz = 1000;
    if (r.graph.selectBuiltIn(r.graph.splitPosition, BuiltInType::splitter).failed()
        || r.graph.selectBuiltIn(r.graph.mixPosition, BuiltInType::mixer).failed())
        return 1;
    r.graph.paths[0].pan = -1;
    r.graph.paths[1].pan = 1;
    r.graph.paths[0].blend = r.graph.paths[1].blend = 1;
    r.graph.prepareToPlay(48000, 64);
    for (const int hz : { 125, 8000 })
    {
        double energy[2] {};
        for (int n = 0; n < 60; ++n)
        {
            for (int i = 0; i < 64; ++i)
            {
                const auto x = static_cast<float>(std::sin(juce::MathConstants<double>::twoPi
                                                            * hz * (64 * n + i) / 48000.0));
                for (int ch = 0; ch < 2; ++ch)
                    r.audio.setSample(ch, i, x);
            }
            r.graph.processBlock(r.audio, r.midi);
            if (n >= 30)
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float rms = r.audio.getRMSLevel(ch, 0, 64);
                    energy[ch] += rms * rms;
                }
        }
        const int pass = hz < 1000 ? 0 : 1;
        std::cout << hz << " Hz rejection (dB): " << 10 * std::log10(energy[pass] / energy[1-pass]) << '\n';
        if (! (energy[pass] > 14 && energy[1-pass] < energy[pass] * 1.0e-6))
            return 1;
    }
    return 0;
}

struct TestDelay final : rigx::GraphEngine::SlotProcess
{
    explicit TestDelay(int length) : delay(2, length) {}
    int latencySamples() const noexcept override { return delay.getNumSamples(); }
    void prepare(double, int) override
    {
        delay.clear();
        position = 0;
    }
    void process(juce::AudioBuffer<float>& audio) noexcept override
    {
        ++calls;
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
                std::swap(audio.getWritePointer(ch)[i], delay.getWritePointer(ch)[position]);
            position = (position + 1) % latencySamples();
        }
    }
    juce::AudioBuffer<float> delay;
    int position = 0, calls = 0;
};

int tunerPitchTest()
{
    rigx::Tuner t;
    std::array<float,257> l{},r{};
    double worst=0;
    int count=0;
    for(int rate:{44100,48000,96000}) {
        t.prepare(rate);
        for(int ref:{432,440,446}) for(int tuning=0;tuning<4;++tuning)
            for(int midi:t.strings[tuning]) for(double detune:{-24.5,0.,17.25}) {
                t.reference=ref;
                t.open(true);
                const double hz=ref*std::exp2((midi-69+detune/100)/12);
                for(int j=0;j<rate/5;j+=257) {
                    for(int i=0;i<257;++i) {
                        double a=juce::MathConstants<double>::twoPi*hz*(j+i)/rate;
                        r[i]=float(.3*std::sin(a)+.16*std::sin(2*a)+.09*std::sin(3*a)+.03);
                        l[i]=tuning%2?-r[i]:0;
                    }
                    t.capture(l.data(),r.data(),257);
                }
                auto reading=t.poll();
                worst=std::max(worst,std::abs(reading.cents-detune));
                if(reading.midi!=midi || worst>1) {
                    std::cerr<<"Frequency "<<hz<<" detected "<<reading.hz<<" error "<<worst<<std::endl;
                    return 1;
                }
                ++count;
            }
        r.fill(0); l.fill(0);
        for(int j=0;j<rate/5;j+=257) t.capture(l.data(),r.data(),257);
        if(t.poll().hz!=0) return 2;
    }
    t.tuning=1; t.selected=0; t.reference=440;
    auto d=t.describe(82.406889);
    if(d.midi!=38 || std::abs(d.cents-200)>.01) return 3;
    std::cout<<count<<" notes, worst error "<<worst<<" cents"<<std::endl;
    return 0;
}

int tunerEditorTest()
{
    RigXAudioProcessor p;
    p.prepareToPlay(48000,256);
    auto& graph=p.getGraphEngine();
    if(!loaded(graph.selectBuiltIn(0,BuiltInType::transpose))) return 1;
    graph.effects[0].spatial.set(55,.75f);
    juce::AudioBuffer<float> audio(2,256);
    juce::MidiBuffer midi;
    int clock=0;
    auto play=[&] {
        for(int i=0;i<256;++i)
            for(int c=0;c<2;++c) audio.setSample(c,i,.25f*float(std::sin((clock+i)*220.*juce::MathConstants<double>::twoPi/48000)));
        clock+=256;
        p.processBlock(audio,midi);
    };
    {
        RigXAudioProcessorEditor ui(p);
        auto* tab=findWidget<juce::TextButton>(ui,"Tuner");
        auto* rig=findWidget<juce::TextButton>(ui,"Rig");
        auto* jam=findWidget<juce::TextButton>(ui,"Jam");
        auto* panel=findWidget<TunerPanel>(ui);
        auto* mute=findWidget<juce::TextButton>(ui,"Mute output");
        if(!tab || !rig || !jam || !panel || !mute) return 2;
        tab->onClick();
        if(!panel->isVisible()) return 3;
        for(int i=0;i<38;++i) play();
        if(std::abs(p.tuner.poll().hz-220)>.1 || p.getLatencySamples()!=1024) return 4;
        for(int i=0;i<10;++i) play();
        panel->tick();
        auto path=juce::SystemStats::getEnvironmentVariable("RIGX_TUNER_PREVIEW",{});
        for(int width:{1280,1000}) {
            ui.setSize(width,width==1000?600:720);
            if(!checkEditorImage(ui)) return 5;
            if(path.isNotEmpty()) {
                juce::FileOutputStream out(juce::File(path).getChildFile("tuner-"+juce::String(width)+".png"));
                out.setPosition(0); out.truncate();
                juce::PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()),out);
            }
        }
        mute->onClick();
        play(); play();
        if(audio.getMagnitude(0,256)!=0) return 6;
        jam->onClick(); play(); play();
        if(panel->isVisible() || audio.getMagnitude(0,256)<.01f) return 7;
        rig->onClick(); tab->onClick(); play(); play();
        if(audio.getMagnitude(0,256)!=0) return 8;
        ui.setVisible(true); ui.setVisible(false);
        play(); play();
        if(audio.getMagnitude(0,256)<.01f) return 10;
        tab->onClick(); play(); play();
        if(audio.getMagnitude(0,256)!=0) return 11;
    }
    play(); play();
    return audio.getMagnitude(0,256)>.01f?0:9;
}

int timberTest()
{
    using namespace rigx;
    constexpr auto type=BuiltInType::timber;
    NativeSettings settings;
    auto node=makeNativeEffect(type,settings);
    if(!node || node->latencySamples()!=0) return 1;
    auto set=[&](int i,float v){settings.spatial.set(timberStart+i,v);};
    juce::AudioBuffer<float> audio(2,127);
    for(int rate:{44100,48000,96000}) {
        for(int j=0;j<9;++j) set(j,0);
        set(6,.5f);
        node->prepare(rate,127);
        auto measure=[&](float hz,float amp=.2f) {
            node->resetTail();
            double in=0,out=0;
            for(int n=0;n<rate/4;n+=127) {
                for(int i=0;i<127;++i) {
                    float x=amp*std::sin(juce::MathConstants<float>::twoPi*hz*(n+i)/rate);
                    for(int c:{0,1}) audio.setSample(c,i,x);
                    if(n>rate/8) in+=x*x;
                }
                if(!allocationChecked([&]{node->process(audio);})) return -1.;
                for(int i=0;i<127;++i) {
                    float y=audio.getSample(0,i);
                    if(!std::isfinite(y)) return -1.;
                    if(n>rate/8) out+=y*y;
                }
            }
            return std::sqrt(out/in);
        };
        if(std::abs(measure(440)-1)>.0001) return 2;
        set(2,1);
        if(std::abs(measure(2450)-.23)>.01) return 3;
        set(2,0); set(3,1);
        if(std::abs(measure(5350)-.14)>.02 || measure(440)<.99 || measure(5350,.001f)<.99) return 4;
        set(3,0); set(5,1);
        if(measure(96)>.36 || measure(96,.005f)<.99) return 5;
        set(5,0); set(4,1);
        if(measure(10500)<1.15) return 6;
        set(4,0); set(1,1);
        std::array<double,7> levels{};
        for(int i=0;i<7;++i) {
            set(0,float(i)/6);
            levels[i]=measure(100);
            if(!(levels[i]>0)) return 7;
            for(int j=0;j<i;++j) if(std::abs(levels[j]-levels[i])<.00001) return 8;
        }
        set(1,0);set(8,1);node->resetTail();
        float side=0;
        for(int n=0;n<rate/20;n+=127) {
            audio.clear();
            if(!n) for(int c:{0,1}) audio.setSample(c,0,1);
            node->process(audio);
            for(int i=0;i<127;++i) {
                float l=audio.getSample(0,i),r=audio.getSample(1,i);
                if(std::abs((l+r)*.5f-float(n+i==0))>.00001f) return 9;
                side+=std::abs(l-r);
            }
        }
        if(side<.1f) return 10;
    }
    juce::TemporaryFile a(".wav"),b(".wav");
    if(!writeImpulse(a.getFile(),.5f) || !writeImpulse(b.getFile(),.25f)) return 11;
    juce::var data;
    if(!loaded(templates::make(templates::timber,1,data,a.getFile(),b.getFile()))) return 12;
    Render r;
    auto& g=r.graph;
    g.prepareToPlay(48000,64);
    if(!loaded(RigSerializer::restore(data,g,true)) || g.getSlot(0)->type!=type ||
       g.getSlot(1)->type!=BuiltInType::dualIR || g.getSlot(1)->fileB!=b.getFile()) return 13;
    auto& st=g.effects[0].spatial;
    if(std::abs(st.params[timberStart+1]-.15f)>.001f) return 14;
    CustomLookAndFeel style;
    BlockFaceplateView view(g);
    view.setLookAndFeel(&style);
    view.setSize(1320,335);
    view.showSlot(0,"TIMBER");
    auto* menu=findWidget<juce::ComboBox>(view,"Pedal presets");
    auto* profile=findWidget<juce::ComboBox>(view,"Profile");
    if(!menu || !profile || profile->getNumItems()!=7) return 15;
    menu->setSelectedId(3,juce::sendNotificationSync);
    for(int n=0;n<96;++n) {
        for(int i=0;i<64;++i) {
            float x=0,t=(n*64+i)/48000.f;
            for(int h=1;h<=40;++h) x+=.11f*std::sin(juce::MathConstants<float>::twoPi*196*t*h)/h;
            for(int c:{0,1}) r.audio.setSample(c,i,x);
        }
        g.processBlock(r.audio,r.midi);
        if(n%32==31) view.sync();
    }
    if(r.audio.getMagnitude(0,64)<.001f || !checkEditorImage(view)) return 16;
    view.detach();
    auto saved=RigSerializer::snapshot(g);
    g.clearSlot(0);
    if(!loaded(RigSerializer::restore(saved,g,true)) ||
       std::abs(g.effects[0].spatial.params[timberStart]-1.f/6)>.001f) return 17;
    return 0;
}

int undertowTest()
{
    using namespace rigx;
    using T=BuiltInType;
    for(int rate:{44100,48000,96000}) {
        Undertow u;
        u.prepare(rate);
        u.configure(12,-30,5,150,0,80);
        float gain=1;
        for(int n=0;n<rate/2;++n) gain=u.tick(0,.3f*std::sin(juce::MathConstants<float>::twoPi*800*n/rate));
        if(std::abs(gain-.25119f)>.002f) return 1;
        for(int n=0;n<rate;++n) gain=u.tick(0,0);
        if(gain<.995f) return 2;
        u.reset();
        u.configure(12,-30,5,150,0,1200);
        for(int n=0;n<rate;++n) gain=u.tick(.1f*std::sin(juce::MathConstants<float>::twoPi*60*n/rate),0);
        if(gain<.99f) return 3;
        u.configure(20,-40,1,2500,0,0);
        for(int n=0;n<rate/10;++n) gain=u.tick(.2f,0);
        if(gain>.11f) return 12;
        u.configure(0,-40,1,2500,0,0);
        for(int n=0;n<rate/10;++n) gain=u.tick(.2f,0);
        if(gain!=1) return 13;
    }
    juce::TemporaryFile wav(".wav");
    if(!writeImpulse(wav.getFile(),.5f)) return 4;
    for(auto type:{T::ambientFdnVerb,T::ethereal,T::bucketDelay,T::crystalsReverseDelay,T::fracture,T::irReverb}) {
        Render r;
        auto& g=r.graph;
        g.prepareToPlay(48000,64);
        if(!loaded(g.selectBuiltIn(0,type,type==T::irReverb?wav.getFile():juce::File()))) return 5;
        auto controls=RigSerializer::bindings(g,0,type,nullptr);
        auto set=[&](juce::String id,float v) {
            for(auto& c:controls) if(c.id==id) { c.write(v); return true; }
            return false;
        };
        if(!set(type==T::irReverb?"Mix":type==T::bucketDelay?"Echo":"mix",1)) return 6;
        auto legacy=RigSerializer::snapshot(g);
        auto* object=legacy["slots"][0].getDynamicObject();
        object->removeProperty("stateBase64");
        auto* params=object->getProperty("parameters").getArray();
        params->removeRange(params->size()-6,6);
        if(!set("duck_amount",1.f/3) || !set("duck_threshold",.4f)) return 7;
        auto saved=RigSerializer::snapshot(g);
        if(!loaded(RigSerializer::restore(legacy,g,true)) || g.effects[0].spatial.params[duckIndex(type)]!=0) return 8;
        if(!loaded(RigSerializer::restore(saved,g,true)) ||
           std::abs(g.effects[0].spatial.params[duckIndex(type)]-1.f/3)>.001f) return 9;
        auto energy=[&](float amount) {
            set("duck_amount",amount);
            double sum=0;
            for(int n=0;n<144000;n+=64) {
                for(int j=0;j<64;++j) {
                    float x=.25f*std::sin(juce::MathConstants<float>::twoPi*500*(n+j)/48000);
                    for(int c:{0,1}) r.audio.setSample(c,j,x);
                }
                g.processBlock(r.audio,r.midi);
                if(n>=96000) for(int j=0;j<64;++j) {
                    float y=r.audio.getSample(0,j);
                    sum+=y*y;
                }
            }
            return sum;
        };
        const double wet=energy(0),ducked=energy(1.f/3);
        std::cout<<int(type)<<" wet "<<wet<<" ducked "<<ducked<<std::endl;
        if(!(wet>1.e-6 && ducked>0 && ducked<wet*.35)) return 10;
        if(type==T::ambientFdnVerb) {
            CustomLookAndFeel style;
            BlockFaceplateView view(g);
            view.setLookAndFeel(&style);
            view.setSize(1300,515);
            view.showSlot(0,"Afterglow");
            auto* menu=findWidget<juce::ComboBox>(view,"Pedal presets");
            if(!menu || menu->getNumItems()!=4) return 14;
            menu->setSelectedId(2,juce::sendNotificationSync);
            if(std::abs(g.effects[0].spatial.params[undertowStart+3]-(490.f-30)/2470)>.001f) return 15;
            for(int n=0;n<64;++n) {
                r.constant(.15f*std::sin(.13f*n),.12f*std::cos(.21f*n));
                if(n%32==31) view.sync();
            }
            if(!findWidget<juce::Slider>(view,"Duck") || !checkEditorImage(view)) return 11;
        }
    }
    return 0;
}

int hushTest()
{
    using namespace rigx;
    constexpr auto type=BuiltInType::silence;
    NativeSettings normal,difference;
    auto& s=normal.spatial;
    auto& d=difference.spatial;
    s.hush=d.hush=true;
    d.set(hushStart+3,1);
    auto live=makeNativeEffect(type,normal),delta=makeNativeEffect(type,difference);
    if(live->latencySamples()!=0 || delta->latencySamples()!=0) return 1;
    juce::AudioBuffer<float> a(2,127),b(2,127);
    for(int rate:{44100,48000,96000}) {
        for(auto* p:{&s,&d}) {
            p->set(66,0); p->set(71,0); p->set(hushStart,0);
            p->set(70,1); p->set(hushStart+1,1);
        }
        live->prepare(rate,127); delta->prepare(rate,127);
        double in=0,out=0,tail=0,tailOut=0;
        for(int n=0;n<rate*4;n+=127) {
            const int onset=rate*3;
            for(int i=0;i<127;++i) {
                const float t=float(n+i)/rate;
                const float noise=.002f*std::sin(juce::MathConstants<float>::twoPi*60*t);
                float note=0;
                if(n+i==onset) note=.3f;
                if(n+i>onset) note=.11f*std::exp(-5*(t-3))*std::sin(juce::MathConstants<float>::twoPi*440*t);
                for(auto* buffer:{&a,&b}) {
                    buffer->setSample(0,i,noise+note);
                    buffer->setSample(1,i,-noise+note*.4f);
                }
            }
            float dry[2][127];
            for(int c:{0,1}) std::copy_n(a.getReadPointer(c),127,dry[c]);
            if(!allocationChecked([&]{live->process(a);delta->process(b);})) return 2;
            for(int i=0;i<127;++i) for(int c:{0,1}) {
                float x=dry[c][i],y=a.getSample(c,i);
                if(!std::isfinite(y) || std::abs(y+b.getSample(c,i)-x)>1.e-6f) return 3;
                if(n+i>rate*2 && n+i<onset) {in+=x*x;out+=y*y;}
                if(n+i==onset && std::abs(y-x)>1.e-5f) return 4;
                if(c==0 && n+i>onset+.4*rate && n+i<onset+.6*rate) {tail+=x*x;tailOut+=y*y;}
            }
        }
        std::cout<<rate<<" hum reduction "<<10*std::log10(in/out)<<" dB, tail ratio "<<std::sqrt(tailOut/tail)<<std::endl;
        if(out>in*.1 || tailOut<tail*.65) return 5;
        s.set(66,1);s.set(71,1);
        for(int n=0;n<rate/4;n+=127) {a.clear();live->process(a);}
        if(s.noiseStatus!=1) return 6;
        s.set(66,0);live->resetTail();live->process(a);
        if(s.noiseStatus==1) return 7;
        s.set(66,1);
        for(int n=0;n<rate/4;n+=127) {a.clear();live->process(a);}
        s.set(66,0);live->process(a);
        if(s.noiseStatus!=2) return 8;
        live->resetTail();
        s.set(hushStart,.8f);
        for(int n=0;n<rate;n+=127) {
            for(int c:{0,1}) juce::FloatVectorOperations::fill(a.getWritePointer(c),.001f,127);
            live->process(a);
        }
        if(s.noiseStatus!=2 || a.getMagnitude(0,127)>.00001f) return 9;
    }
    Render r;
    auto& g=r.graph;
    g.prepareToPlay(48000,64);
    if(!loaded(g.selectBuiltIn(0,type)) || g.getLatencySamples()!=1024) return 10;
    auto legacy=RigSerializer::snapshot(g);
    auto* item=legacy["slots"][0].getDynamicObject();
    item->removeProperty("stateBase64");
    item->getProperty("parameters").getArray()->removeRange(6,5);
    CustomLookAndFeel style;
    BlockFaceplateView view(g);
    view.setLookAndFeel(&style);view.setSize(1270,420);view.showSlot(0,"Silence");
    auto* engine=findWidget<juce::ComboBox>(view,"Engine");
    if(!engine) return 11;
    engine->setSelectedId(2,juce::sendNotificationSync);
    if(g.getLatencySamples()!=0 || !g.effects[0].spatial.hush) return 12;
    for(int i=0;i<100;++i) r.constant(.0001f,.0001f);
    r.audio.clear(); r.audio.setSample(0,5,.5f);
    g.processBlock(r.audio,r.midi);
    if(r.audio.getSample(0,5)<.39f || !checkEditorImage(view)) return 13;
    auto saved=RigSerializer::snapshot(g);
    view.detach();
    if(!loaded(RigSerializer::restore(legacy,g,true)) || g.getLatencySamples()!=1024 || g.effects[0].spatial.hush) return 14;
    g.clearSlot(0);
    if(!loaded(RigSerializer::restore(saved,g,true)) || g.getLatencySamples()!=0 || !g.effects[0].spatial.hush) return 15;
    return 0;
}

int silenceRoutingTest()
{
    using namespace rigx;
    constexpr auto type=BuiltInType::silence;
    for(int layout:{RoutingPlan::dual,RoutingPlan::nested}) {
        Render render;
        auto& graph=render.graph;
        graph.prepareToPlay(48000,64);
        if(!loaded(graph.setTemplate(layout))) return 1;
        auto slot=graph.routing().sections[layout==RoutingPlan::dual?1:3].start;
        if(!loaded(graph.selectBuiltIn(slot,type)) || graph.getLatencySamples()!=1024) return 2;
        auto controls=RigSerializer::bindings(graph,slot,type,nullptr);
        if(controls.size()!=11) return 3;
        for(bool bypass:{false,true,false}) {
            graph.setSlotBypassed(slot,bypass);
            for(int i=0;i<60;++i) render.constant(0,0);
            for(int n=0;n<2048;n+=64) {
                render.audio.clear();
                if(!n) { render.audio.setSample(0,7,.5f); render.audio.setSample(1,41,-.25f); }
                graph.processBlock(render.audio,render.midi);
                for(int j=0;j<64;++j)
                    if(std::abs(render.audio.getSample(0,j)-(n+j==1031?.5f:0.f))>1.e-5f
                        || std::abs(render.audio.getSample(1,j)-(n+j==1065?-.25f:0.f))>1.e-5f) return 4;
            }
        }
    }
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& g=processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library=findWidget<PresetBrowser>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    auto* undo=findWidget<juce::TextButton>(editor,"Undo");
    auto* redo=findWidget<juce::TextButton>(editor,"Redo");
    auto* ab=findWidget<juce::TextButton>(editor,"A/B");
    if(!library || !chain || !undo || !redo || !ab) return 5;
    chain->select(0);
    for(size_t i=0;i<library->items.size();++i)
        if(library->items[i].type==type) library->activate(int(i));
    auto* learn=findWidget<juce::TextButton>(editor,"Learn");
    auto* reduction=findWidget<juce::Slider>(editor,"Reduction");
    if(!learn || !reduction || chain->title(0)!="Silence" || processor.getLatencySamples()!=1024) return 6;
    auto controls=RigSerializer::bindings(g,0,type,nullptr);
    for(auto& c:controls) if(c.id!="engine" && !c.automation) return 7;
    reduction->setValue(.25,juce::sendNotificationSync);
    undo->onClick();
    if(controls[1].read()!=.5f) return 8;
    redo->onClick();
    if(controls[1].read()!=.25f) return 9;
    learn=findWidget<juce::TextButton>(editor,"Learn");
    if(!learn) return 10;
    learn->setToggleState(true,juce::sendNotificationSync);
    if(controls[0].read()!=1 || controls[5].read()!=1) return 11;
    juce::AudioBuffer<float> audio(2,64);
    juce::MidiBuffer midi;
    auto feed=[&] {
        for(int i=0;i<250;++i) {
            for(int j=0;j<64;++j)
                for(int c=0;c<2;++c) audio.setSample(c,j,float(.01*std::sin(.01*(64*i+j))));
            g.processBlock(audio,midi);
        }
    };
    feed();
    auto& s=g.effects[0].spatial;
    if(s.noiseStatus!=1) return 12;
    juce::TemporaryFile file(".rigx");
    if(!loaded(RigSerializer::save(file.getFile(),g))) return 13;
    controls[0].automation->setValue(0);
    feed();
    if(s.noiseStatus!=2 || s.suppressionDb<3 || s.noiseDb<-80) return 14;
    ab->onClick();
    controls[1].automation->setValue(.75f);
    ab->onClick();
    if(controls[1].read()!=.25f || !checkEditorImage(editor)) return 15;
    Render other;
    other.graph.prepareToPlay(48000,64);
    if(!loaded(RigSerializer::restore(juce::JSON::parse(file.getFile()),other.graph))
       || other.graph.getSlots()[0].type!=type || other.graph.getLatencySamples()!=1024) return 16;
    auto restored=RigSerializer::bindings(other.graph,0,type,nullptr);
    for(int j=0;j<6;++j) if(restored[j].read()!=controls[j].read()) return 17;
    for(int j=0;j<20;++j) other.constant(0,0);
    if(other.graph.effects[0].spatial.noiseStatus!=0) return 18;
    return 0;
}

int pedalToolsTest()
{
    using namespace rigx;
    using T=BuiltInType;
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,128);
    auto& graph=processor.getGraphEngine();
    std::vector<T> types{T::gate,T::nam,T::aidax,T::dualIR,T::namPedal,T::irReverb};
    for(auto& fx:nativeEffects) types.push_back(fx.type);
    for(auto type:types) {
        auto controls=RigSerializer::bindings(graph,0,type,nullptr);
        auto defaults=RigSerializer::defaults(graph,0,type,nullptr);
        if(defaults.size()!=controls.size() || pedalPresets(type).size()!=(type==T::bigSqueeze || type==T::sculpt || type==T::ember || type==T::timber?4u:duckIndex(type)<spatialCount?3u:2u)) return 1;
        for(const auto& patch:pedalPresets(type))
            for(const auto& [key,x]:patch.changes) {
                auto it=std::find_if(controls.begin(),controls.end(),[&](auto& c){return c.id==key;});
                if(it==controls.end() || !(it->fromNumber(x)>=0 && it->fromNumber(x)<=1)) {
                    std::cerr<<patch.name<<" "<<key<<std::endl; return 2;
                }
            }
    }
    if(!loaded(graph.selectBuiltIn(0,T::squeeze))) return 3;
    BlockFaceplateView view(graph);
    int edits=0;
    view.beforeEdit=[&]{++edits;};
    view.setSize(975,295);
    view.showSlot(0,"Squeeze");
    auto* a=findWidget<juce::TextButton>(view,"Pedal A");
    auto* b=findWidget<juce::TextButton>(view,"Pedal B");
    auto* copy=findWidget<juce::TextButton>(view,"Copy pedal settings");
    auto* menu=findWidget<juce::ComboBox>(view,"Pedal presets");
    auto* knob=findWidget<juce::Slider>(view,"Threshold");
    auto* field=findWidget<juce::TextEditor>(view,"Threshold value");
    if(!a || !b || !copy || !menu || !knob || !field || !menu->isVisible()) return 4;
    auto& comp=graph.effects[0].squeeze;
    auto event=[&](int flags,int clicks,float x) {
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),{x,0},
            juce::ModifierKeys(flags|juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,
            knob,knob,{}, {0,0},{},clicks,x!=0);
    };
    auto* dial=knob->getParentComponent();
    auto clickReadout=[&](int flags) {
        auto pos=juce::Point<float>(float(dial->getWidth()/2),float(dial->getHeight()-9));
        dial->mouseDown(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),pos,
            juce::ModifierKeys(flags|juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,
            dial,dial,{},pos,{},1,false));
    };
    if (!knob->getProperties().contains("rigxDefault")) return 51;
    clickReadout(0);
    if (!field->isVisible()) return 52;
    field->setText("-37",false);
    field->onEscapeKey();
    if (field->isVisible() || edits!=0 || std::abs(comp.threshold+20)>.001f) return 53;
    clickReadout(0);
    field->setText("-24",false);
    field->onReturnKey();
    if (edits!=1 || std::abs(comp.threshold+24)>.001f) return 54;
    clickReadout(juce::ModifierKeys::ctrlModifier);
    if (edits!=2 || std::abs(comp.threshold+20)>.001f) return 55;
    if (!knob->getWantsKeyboardFocus() || !knob->keyPressed(juce::KeyPress(juce::KeyPress::returnKey))
        || !field->isVisible()) return 56;
    field->setText("-30",false); field->onReturnKey();
    if (std::abs(comp.threshold+30)>.001f) return 57;
    if (!knob->keyPressed(juce::KeyPress(juce::KeyPress::homeKey,juce::ModifierKeys::ctrlModifier,0))
        || std::abs(comp.threshold+20)>.001f) return 58;
    knob->mouseDoubleClick(event(0,2,0));
    if(!field->isVisible()) return 5;
    field->setText("-31.25",false); field->onReturnKey();
    if(std::abs(comp.threshold+31.25f)>.001f) return 6;
    knob->mouseDown(event(juce::ModifierKeys::shiftModifier,1,0));
    knob->mouseDrag(event(juce::ModifierKeys::shiftModifier,1,16));
    knob->mouseUp(event(0,1,16));
    if(std::abs(comp.threshold+30.65f)>.001f) return 7;
    knob->mouseDown(event(juce::ModifierKeys::ctrlModifier,1,0));
    if(std::abs(comp.threshold+20)>.001f) return 8;
    b->onClick();
    edits=0;
    menu->setSelectedId(3,juce::sendNotificationSync);
    if(edits!=1 || std::abs(comp.ratio-6)>.001f) return 9;
    a->onClick();
    if(std::abs(comp.ratio-4)>.001f) return 10;
    b->onClick(); copy->onClick(); a->onClick();
    if(std::abs(comp.ratio-6)>.001f) return 11;
    auto* monitor=graph.pedalMonitor(0);
    juce::AudioBuffer<float> audio(2,128);
    juce::MidiBuffer midi;
    for(int n=0;n<PedalMonitor::size/128;++n) {
        for(int j=0;j<128;++j) {
            float x=.7f*std::sin(.07f*(n*128+j));
            audio.setSample(0,j,x); audio.setSample(1,j,-x);
        }
        if(!allocationChecked([&]{graph.processBlock(audio,midi);})) return 12;
    }
    if(!monitor || monitor->state!=PedalMonitor::ready || monitor->rate!=48000 ||
       graph.effects[0].spatial.reduction<=0) return 13;
    view.sync();
    if(!checkEditorImage(view)) return 14;
    PedalSpectrum analyzer;
    PedalMonitor frame;
    for(int rate:{44100,48000,96000,192000}) {
        frame.rate=rate;
        // A centred impulse is flat across all 48 bands, including the narrow bass bands.
        frame.samples[1][PedalMonitor::size/2]=1;
        const auto flat=analyzer.measure(frame);
        for(float x:flat) if(!(x>.2f && std::abs(x-flat.front())<.001f)) return 15;
        frame.samples[1][PedalMonitor::size/2]=0;
        for(float x:analyzer.measure(frame)) if(x!=0) return 16;
    }
    return 0;
}

int emberTest()
{
    using namespace rigx;
    NativeSettings settings;
    auto& state=settings.spatial;
    auto node=makeNativeEffect(BuiltInType::ember,settings);
    if(!node || node->latencySamples()<=0) return 1;
    const int latency=node->latencySamples();
    auto set=[&](int j,float x) {
        state.set(emberStart+j,spatialControls[emberStart+j].normalize(x,false));
    };
    juce::AudioBuffer<float> audio(2,127);
    for(int rate:{44100,48000,96000}) {
        for(size_t i=emberStart;i<emberStart+29;++i) state.set(i,spatialControls[i].normal());
        auto run=[&](int n,float freq) {
            for(int i=0;i<127;++i) {
                float x=.15f*std::sin(juce::MathConstants<float>::twoPi*freq*(n+i)/rate);
                audio.setSample(0,i,x);
                audio.setSample(1,i,0);
            }
            if(!allocationChecked([&]{node->process(audio);})) return false;
            for(int i=0;i<127;++i)
                if(!std::isfinite(audio.getSample(0,i)) || std::abs(audio.getSample(1,i))>1.e-5f) {
                    std::cerr<<"EMBER stereo "<<rate<<" Hz "<<n+i<<" "<<audio.getSample(0,i)<<" "<<audio.getSample(1,i)<<std::endl;
                    return false;
                }
            return true;
        };
        auto rms=[&](float hz) {
            node->prepare(rate,127);
            double sum=0;
            int count=0;
            for(int n=0;n<rate*2;n+=127) {
                if(!run(n,hz)) return -1.;
                if(n>rate*3/2) for(int j=0;j<127;++j) {
                    float y=audio.getSample(0,j);
                    sum+=y*y; ++count;
                }
            }
            return std::sqrt(sum/count);
        };
        set(4,0);
        for(float f:{80.f,160.f,750.f,2400.f,6500.f})
            if(std::abs(rms(f)-.106066)>.002) return 2;
        set(4,100); set(11,1);
        if(rms(4000)>.001 || rms(55)<.099) return 3;
        set(11,0); set(19,1); set(17,100); set(14,18); set(3,0);
        if(rms(700)<.35) return 4;
        set(3,1);
        if(std::abs(rms(700)-.106066)>.01) return 5;
        set(20,1);
        if(std::abs(rms(700)-.106066)>.01) return 6;
        set(20,0); set(18,100);
        const double compressed=rms(700);
        if(compressed<.04 || compressed>.095) return 14;
        set(18,0); set(2,1);
        if(std::abs(rms(700)-.106066)>.01) return 15;
        set(19,0); set(20,0);
        for(int m=0;m<10;++m) {
            set(2,float(m%2));
            for(int i:{5,13,21}) set(i,float(m%5));
            for(int n=0;n<rate/20;n+=127)
                if(!run(n,600) || node->latencySamples()!=latency) return 7;
        }
        node->resetTail();
        audio.clear();
        node->process(audio);
        if(audio.getMagnitude(0,127)>1.e-5f) return 8;
    }
    Render r;
    r.graph.prepareToPlay(48000,64);
    if(!loaded(r.graph.selectBuiltIn(0,BuiltInType::ember))) return 9;
    auto& st=r.graph.effects[0].spatial;
    st.set(emberStart+2,1);
    st.set(emberStart+21,1);
    auto data=RigSerializer::snapshot(r.graph);
    r.graph.clearSlot(0);
    if(!loaded(RigSerializer::restore(data,r.graph,true)) ||
       r.graph.effects[0].spatial.params[emberStart+21]!=1 ||
       r.graph.effects[0].spatial.params[emberStart+2]!=1) return 10;
    CustomLookAndFeel style;
    BlockFaceplateView view(r.graph);
    view.setLookAndFeel(&style);
    view.setSize(1250,620);
    view.showSlot(0,"EMBER");
    auto* menu=findWidget<juce::ComboBox>(view,"Pedal presets");
    if(!menu || menu->getNumItems()!=5) return 11;
    menu->setSelectedId(2,juce::sendNotificationSync);
    if(r.graph.effects[0].spatial.params[emberStart+4]!=1) return 12;
    for(int n=0;n<96;++n) {
        for(int j=0;j<64;++j) {
            float x=.12f*std::sin(.01f*(n*64+j));
            for(int c:{0,1}) r.audio.setSample(c,j,x);
        }
        r.graph.processBlock(r.audio,r.midi);
        if(n%32==31) view.sync();
    }
    return checkEditorImage(view)?0:13;
}

int sculptTest()
{
    using namespace rigx;
    NativeSettings s;
    auto& state=s.spatial;
    auto node=makeNativeEffect(BuiltInType::sculpt,s);
    auto set=[&](int i,float x){state.set(sculptStart+i,spatialControls[sculptStart+i].normalize(x,false));};
    juce::AudioBuffer<float> buf(2,128);
    for(int rate:{44100,48000,96000}) {
        auto measure=[&](float frequency,float amplitude) {
            node->prepare(rate,128);
            double sum=0,ref=0;
            for(int n=0;n<rate;n+=128) {
                for(int i=0;i<128;++i) {
                    float x=float(amplitude*std::sin(juce::MathConstants<double>::twoPi*frequency*(n+i)/rate));
                    buf.setSample(0,i,x); buf.setSample(1,i,-x);
                    if(n>rate/2) ref+=x*x;
                }
                if(!allocationChecked([&]{node->process(buf);})) return -1.;
                for(int i=0;i<128;++i) {
                    float x=buf.getSample(0,i);
                    if(!std::isfinite(x) || x!=-buf.getSample(1,i)) return -1.;
                    if(n>rate/2) sum+=x*x;
                }
            }
            return std::sqrt(sum/ref);
        };
        set(0,100); set(1,0); set(3,0); set(64,20); set(65,20000); set(66,0); set(67,0);
        if(std::abs(measure(100,.3f)-1)>.001) return 1;
        set(1,6);
        if(std::abs(measure(100,.3f)-2)>.02) return 2;
        set(1,0); set(3,1); set(4,-24); set(5,6);
        if(std::abs(measure(100,.4f)-.501)>.02 || std::abs(measure(100,.01f)-1)>.01) return 3;
        if(std::abs(measure(3500,.4f)-1)>.01) return 4;
        set(3,0); set(67,1);
        if(measure(3500,.4f)>.03 || measure(100,.4f)<.98) return 5;
        set(67,0); set(64,200); set(65,4000);
        if(measure(50,.4f)>.09 || measure(12000,.4f)>.13) return 6;
        set(64,20); set(65,20000); set(1,6); set(66,1);
        if(std::abs(measure(100,.3f)-1)>.22) return 7;
    }
    Render r;
    r.graph.prepareToPlay(48000,64);
    if(!loaded(r.graph.selectBuiltIn(0,BuiltInType::sculpt))) return 8;
    auto& params=r.graph.effects[0].spatial;
    params.set(sculptStart+56,.58f);
    auto data=RigSerializer::snapshot(r.graph);
    r.graph.clearSlot(0);
    if(!loaded(RigSerializer::restore(data,r.graph,true)) ||
       std::abs(r.graph.effects[0].spatial.params[sculptStart+56]-.58f)>.001f) return 9;
    BlockFaceplateView view(r.graph);
    view.setSize(1240,460);
    view.showSlot(0,"SCULPT");
    auto* viewport=findWidget<juce::Viewport>(view);
    if(!viewport || !viewport->getViewedComponent()) return 11;
    auto* plot=viewport->getViewedComponent();
    auto& st=r.graph.effects[0].spatial;
    auto event=[&](int flags,float dx,float dy) {
        juce::Point<float> p(38+(plot->getWidth()-72)*spatialControls[sculptStart].normal(),
                             38+.5f*(plot->getHeight()-162));
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),p.translated(dx,dy),
            juce::ModifierKeys(flags),1,0,0,0,0,plot,plot,{},p,{},1,dx!=0);
    };
    const auto right=juce::ModifierKeys::rightButtonModifier;
    plot->mouseDown(event(right,0,0));
    if(st.audition!=1) return 12;
    plot->mouseDrag(event(right,25,10));
    plot->mouseUp(event(right,25,10));
    if(st.audition!=0 || st.params[sculptStart+1]!=.5f ||
       st.params[sculptStart]<=spatialControls[sculptStart].normal()) return 13;
    st.set(sculptStart,spatialControls[sculptStart].normal());
    const auto left=juce::ModifierKeys::leftButtonModifier;
    plot->mouseDown(event(left,0,0));
    plot->mouseDrag(event(left,12,20));
    plot->mouseUp(event(left,12,20));
    if(st.params[sculptStart+1]>=.5f) return 14;
    // Exercise the actual pedal preset loader, linked detector and output FFT.
    auto* menu=findWidget<juce::ComboBox>(view,"Pedal presets");
    if(!menu || menu->getNumItems()!=5) return 15;
    menu->setSelectedId(2,juce::sendNotificationSync);
    if(st.params[sculptStart+3]<.5f) return 16;
    for(int block=0;block<160;++block) {
        for(int j=0;j<64;++j) {
            const float phase=juce::MathConstants<float>::twoPi*90*(block*64+j)/48000;
            float v=0;
            for(int h=1;h<=60;++h) v+=.22f*std::sin(phase*h)/h;
            for(int c:{0,1}) r.audio.setSample(c,j,v);
        }
        r.graph.processBlock(r.audio,r.midi);
        if(block%32==31) view.sync();
    }
    if(st.sculptCut[0]<1 || st.sculptCut[0]>7) return 17;
    CustomLookAndFeel style;
    view.setLookAndFeel(&style);
    const bool ok=checkEditorImage(view);
    view.setLookAndFeel(nullptr);
    return ok?0:10;
}

int twinTest()
{
    using namespace rigx;
    NativeSettings settings;
    auto node=makeNativeEffect(BuiltInType::twin,settings);
    if(!node || node->latencySamples()!=0) return 1;
    juce::AudioBuffer<float> audio(2,128);
    for(int rate:{44100,48000,96000}) for(int mode=0;mode<5;++mode) {
        settings.spatial.set(twinStart,mode*.25f);
        node->prepare(rate,128);
        int first=-1;
        float lateLeft=0, lateRight=0;
        for(int n=0;n<rate/10;n+=128) {
            audio.clear();
            if(!n) for(int ch:{0,1}) audio.setSample(ch,0,1.f);
            if(!allocationChecked([&]{node->process(audio);})) return 2;
            for(int i=0;i<128;++i) {
                float l=audio.getSample(0,i), r=audio.getSample(1,i);
                if(!std::isfinite(l+r)) return 3;
                if(!n && !i && (l<.49f || r!=0)) return 4;
                if(n+i>0) lateLeft+=std::abs(l);
                if(first<0 && std::abs(r)>.001f) first=n+i;
                lateRight+=std::abs(r);
            }
        }
        if(first<rate*.002 || lateRight<.15f || (lateLeft>.01f)!=(mode==3)) return 5;
        node->resetTail();
        audio.clear();
        node->process(audio);
        if(audio.getMagnitude(0,128)!=0) return 6;
    }
    // With motion disabled and fixed timing, a hard split must be sample accurate.
    settings.spatial.set(twinStart,0);
    settings.spatial.set(twinStart+1,1);
    for(int index:{2,3,4}) settings.spatial.set(twinStart+index,0);
    settings.spatial.set(twinStart+6,.5f);
    node->prepare(48000,128);
    for(int n=0;n<512;n+=128) {
        audio.clear();
        if(!n) for(int ch:{0,1}) audio.setSample(ch,0,1);
        node->process(audio);
        for(int i=0;i<128;++i)
            if(audio.getSample(0,i)!=float(n+i==0) || audio.getSample(1,i)!=float(n+i==288)) return 11;
    }
    // Two real linear NAM instances should reproduce the impulse on separate buses.
    juce::TemporaryFile a(".nam"), b(".nam");
    if(!a.getFile().replaceWithText(linearNam) || !b.getFile().replaceWithText(linearNam)) return 7;
    Render render;
    auto& g=render.graph;
    g.prepareToPlay(48000,64);
    juce::var rig;
    if(!loaded(templates::make(templates::twin,1,rig,a.getFile(),b.getFile())) ||
       !loaded(RigSerializer::restore(rig,g,true))) return 8;
    if(g.split.mode!=SplitMode::leftRight || g.getSlot(0)->type!=BuiltInType::twin ||
       g.getSlot(3)->type!=BuiltInType::nam || g.getSlot(6)->type!=BuiltInType::nam) return 9;
    for(int i=0;i<120;++i) render.constant(0,0);
    int arrival[2]={-1,-1};
    for(int n=0;n<4096;n+=64) {
        render.audio.clear();
        if(!n) render.audio.setSample(0,0,.5f);
        g.processBlock(render.audio,render.midi);
        for(int ch:{0,1}) for(int i=0;i<64;++i)
            if(arrival[ch]<0 && std::abs(render.audio.getSample(ch,i))>.001f) arrival[ch]=n+i;
    }
    if(arrival[0]<0 || arrival[1]-arrival[0]<200) {
        std::cerr<<"TWIN arrivals "<<arrival[0]<<" "<<arrival[1]<<std::endl;
        return 10;
    }
    return 0;
}

int bigSqueezeTest()
{
    using namespace rigx;
    constexpr auto type=BuiltInType::bigSqueeze;
    NativeSettings settings;
    auto& state=settings.spatial;
    auto node=makeNativeEffect(type,settings);
    if(!node || node->latencySamples()!=0) return 1;
    juce::AudioBuffer<float> audio(2,128);
    for(int rate:{44100,48000,96000}) {
        // Integer cycles over the last half second isolate each component.
        auto measure=[&](double bass,double treble,double bassLevel=.5) {
            node->prepare(rate,128);
            std::array<double,4> bins{};
            for(int start=0;start<rate;start+=128) {
                for(int j=0;j<128;++j) {
                    double phase=juce::MathConstants<double>::twoPi*(start+j)/rate;
                    float x=float(bassLevel*std::sin(phase*bass)+.08*std::sin(phase*treble));
                    audio.setSample(0,j,x); audio.setSample(1,j,-.5f*x);
                }
                if(!allocationChecked([&]{node->process(audio);})) return std::array<double,2>{};
                for(int j=0;j<128;++j) {
                    int n=start+j;
                    if(n<rate/2 || n>=rate) continue;
                    double x=audio.getSample(0,j);
                    if(!std::isfinite(x) || std::abs(audio.getSample(1,j)+.5*x)>1.e-5)
                        return std::array<double,2>{};
                    double phase=juce::MathConstants<double>::twoPi*n/rate;
                    bins[0]+=x*std::cos(phase*bass); bins[1]+=x*std::sin(phase*bass);
                    bins[2]+=x*std::cos(phase*treble); bins[3]+=x*std::sin(phase*treble);
                }
            }
            return std::array<double,2>{4*std::hypot(bins[0],bins[1])/rate,4*std::hypot(bins[2],bins[3])/rate};
        };
        state.set(bigSqueezeStart+17,1);
        auto wet=measure(80,6000);
        std::cout<<rate<<" Hz: low "<<wet[0]<<" high "<<wet[1]<<std::endl;
        if(!(wet[0]>.05 && wet[0]<.3 && std::abs(wet[1]-.08)<.001)) return 2;
        if(state.bandReduction[0]<5 || state.bandReduction[2]!=0) return 3;
        node->resetTail();
        if(state.bandReduction[0]!=0) return 4;
        state.set(bigSqueezeStart+17,0);
        auto dry=measure(160,2400);
        if(std::abs(dry[0]-.5)>.0001 || std::abs(dry[1]-.08)>.0001) return 5;
        auto extra=[&](size_t n,float v){state.set(squeezeExtras+n,v);};
        state.set(bigSqueezeStart+17,1);
        extra(0,3.f/60);
        auto limited=measure(80,6000);
        if(limited[0]<.35 || limited[0]>.39 || state.bandReduction[0]>3.001f) return 13;
        extra(3,1); // bypass the low band without muting it
        auto bypass=measure(80,6000);
        if(std::abs(bypass[0]-.5)>.001 || state.bandReduction[0]!=0) return 14;
        extra(2,1);
        auto solo=measure(80,6000);
        if(solo[0]<.45 || solo[1]>.001) return 15;
        extra(10,1);
        auto pair=measure(80,6000);
        if(pair[0]<.45 || pair[1]<.075) return 16;
        extra(10,0); extra(2,0);
        extra(12,1);
        auto null=measure(80,6000);
        if(null[0]>.0001 || null[1]>.0001) return 17;
        extra(3,0); extra(0,1);
        auto removed=measure(80,6000);
        if(std::abs(removed[0]+wet[0]-.5)>.001 || removed[1]>.0001) return 18;
        extra(12,0); extra(1,1);
        auto quiet=measure(80,6000,.01);
        if(quiet[0]<.025 || quiet[0]>.04 || state.bandReduction[0]<-12.001f) return 19;
        extra(0,3.f/60);
        auto lifted=measure(80,6000,.01);
        if(lifted[0]<.013 || lifted[0]>.0142) return 20;
        extra(0,1);
        auto floor=measure(80,6000,0);
        std::cout<<"floor component "<<floor[0]<<" gain "<<state.bandReduction[0].load()<<std::endl;
        // The high tone's onset excites the low filter. Allow its 105 ms
        // release to decay below 0.01 dB and check for actual low-band leakage.
        if(floor[0]>.00001 || std::abs(state.bandReduction[0].load())>.01f) return 27;
        node->resetTail();
        audio.clear();
        node->process(audio);
        if(audio.getMagnitude(0,128)!=0 || state.bandReduction[0]!=0) return 29;
        auto loud=measure(80,6000);
        if(std::abs(loud[0]-.5)>.001) return 21;
        extra(0,1); extra(1,0);
    }
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& graph=processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library=findWidget<PresetBrowser>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    if(!library || !chain) return 6;
    chain->select(0);
    for(size_t i=0;i<library->items.size();++i)
        if(library->items[i].type==type) library->activate(int(i));
    if(chain->title(0)!="Big Squeeze" || !findWidget<juce::Slider>(editor,"Low Ratio")) return 7;
    auto controls=RigSerializer::bindings(graph,0,type,nullptr);
    if(controls.size()!=32 || !findWidget<juce::TextButton>(editor,"Low Solo") ||
       !findWidget<juce::TextButton>(editor,"High Upward") ||
       !findWidget<juce::TextButton>(editor,"Delta")) return 8;
    auto* panel=findWidget<BlockFaceplateView>(editor);
    if(!panel) return 22;
    juce::AudioBuffer<float> tone(2,64);
    juce::MidiBuffer cc;
    for(int n=0;n<64;++n) {
        for(int j=0;j<64;++j) {
            float t=float(n*64+j)/48000;
            float x=.45f*std::sin(502.65f*t)+.19f*std::sin(2764.6f*t)+.09f*std::sin(27017.7f*t);
            tone.setSample(0,j,x); tone.setSample(1,j,-x);
        }
        graph.processBlock(tone,cc);
    }
    panel->sync();
    if(!checkEditorImage(*panel)) return 22;
    auto* presets=findWidget<juce::ComboBox>(*panel,"Pedal presets");
    if(!presets) return 28;
    auto* toolbar=presets->getParentComponent();
    // Sweep the spectrum to locate the low handle, then drag it right.
    auto mouse=[&](int x) {
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),{float(x),16.f},
            juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),1,0,0,0,0,
            toolbar,toolbar,{}, {float(x),16.f},{},1,false);
    };
    const float original=controls[0].read();
    for(int x=330;x<toolbar->getWidth()-20 && controls[0].read()==original;x+=8) {
        toolbar->mouseDown(mouse(x));
        toolbar->mouseDrag(mouse(x+20));
        toolbar->mouseUp(mouse(x+20));
    }
    if(controls[0].read()<=original) return 28;
    for(auto& c:controls) {
        if(!c.automation) return 9;
        c.automation->setValue(.375f);
    }
    juce::var snapshot;
    Render other;
    other.graph.prepareToPlay(48000,64);
    if(!loaded(RigSerializer::capture(graph,snapshot)) ||
       !loaded(RigSerializer::restore(snapshot,other.graph)) ||
       other.graph.getSlots()[0].type!=type) return 10;
    auto restored=RigSerializer::bindings(other.graph,0,type,nullptr);
    if(restored.size()!=32) return 11;
    for(size_t i=0;i<restored.size();++i)
        if(restored[i].read()!=(i>=19 && restored[i].type=="toggle"?0.f:.375f)) return 12;
    // Restore a v0.5.0 file into a slot with audition switches still active.
    auto legacy=RigSerializer::snapshot(graph);
    auto slot=legacy["slots"][0];
    auto& entries=*slot["parameters"].getArray();
    entries.removeRange(19,entries.size()-19);
    for(size_t i=19;i<restored.size();++i) restored[i].write(1);
    if(!loaded(RigSerializer::restore(legacy,other.graph)) || entries.size()!=19) return 23;
    for(size_t i=19;i<restored.size();++i)
        if(restored[i].read()!=spatialControls[bigSqueezeStart+i].normal()) return 24;
    slot.getDynamicObject()->setProperty("stateBase64",juce::Base64::toBase64(juce::JSON::toString(slot["parameters"],true)));
    if(!loaded(RigSerializer::restore(legacy,other.graph))) return 25;
    slot.getDynamicObject()->removeProperty("stateBase64");
    entries.removeLast();
    if(RigSerializer::restore(legacy,other.graph).wasOk()) return 26;
    return 0;
}

int fractureTest()
{
    using namespace rigx;
    Fracture dsp;
    FractureDisplay display;
    dsp.display=&display;
    std::array<float,127> l{},r{};
    for(int rate:{44100,48000,96000}) {
        dsp.prepare(rate,127);
        Fracture::Params p{0,180,12,140,12,0,65,15,15,8000,20,100,0,0,0,0,120,2,0,100};
        for(int mode=0;mode<11;++mode) {
            dsp.reset();
            p[0]=float(mode);
            float peak=0;
            for(int n=0;n<rate;n+=127) {
                for(int j=0;j<127;++j) { l[j]=.25f*std::sin(.054f*(n+j)); r[j]=-l[j]; }
                if(!allocationChecked([&]{dsp.process(l,r,p);})) return 1;
                for(int j=0;j<127;++j) {
                    if(!std::isfinite(l[j]) || !std::isfinite(r[j])) return 2;
                    peak=std::max(peak,std::abs(l[j]));
                }
            }
            if(peak<.001f || peak>3) return 3;
        }
        p[0]=1; p[12]=1;
        int head=display.head;
        for(int n=0;n<rate;n+=127) { l.fill(0); r.fill(0); dsp.process(l,r,p); }
        if(head!=display.head) return 4;
        dsp.reset();
        p[11]=p[12]=0;
        auto run=[&](int command,float level) {
            p[18]=float(command);
            l.fill(level); r.fill(-level);
            dsp.process(l,r,p);
        };
        for(int i=0;i<40;++i) run(1,.2f);
        for(int i=0;i<5;++i) run(2,0);
        if(l.back()!=.2f || r.back()!=-.2f) return 5;
        for(int i=0;i<40;++i) run(3,.1f);
        for(int i=0;i<5;++i) run(2,0);
        if(l.back()<.25f || r.back()>-.25f) return 6;
        run(4,0); run(2,0);
        if(display.transport!=0 || l.back()!=0) return 7;
        if(rate==44100) {
            // Cross the history wrap and auto-close the 60-second phrase.
            p[15]=2; dsp.hostBpm=123; p[17]=4;
            for(int n=0;n<rate*60;n+=127) run(1,.1f);
            if(display.transport!=2 || display.head<80) return 16;
            for(int n=0;n<10;++n) run(1,0);
            if(std::abs(l.back()-.1f)>.0001f) return 17;
        }
    }
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& graph=processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library=findWidget<PresetBrowser>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    if(!library || !chain) return 8;
    chain->select(0);
    constexpr auto type=BuiltInType::fracture;
    for(size_t i=0;i<library->items.size();++i)
        if(library->items[i].type==type) library->activate(int(i));
    if(chain->title(0)!="FRACTURE" || !findWidget<juce::Slider>(editor,"Scatter")) return 9;
    auto controls=RigSerializer::bindings(graph,0,type,nullptr);
    if(controls.size()!=26 || graph.getLatencySamples()!=0) return 10;
    for(auto& c:controls) if(!c.automation) return 11;
    controls[12].write(1);
    if(graph.tailSeconds()<1.e8) return 12;
    controls[12].write(0);
    controls[0].write(.7f);
    controls[4].write(.375f);
    controls[18].write(.25f);
    juce::var snapshot;
    Render other;
    other.graph.prepareToPlay(48000,64);
    if(!loaded(RigSerializer::capture(graph,snapshot)) ||
       !loaded(RigSerializer::restore(snapshot,other.graph)) ||
       other.graph.getSlots()[0].type!=type) return 13;
    auto restored=RigSerializer::bindings(other.graph,0,type,nullptr);
    if(restored.size()!=controls.size() || restored[18].read()!=0) return 14;
    controls[18].write(0);
    for(size_t i=0;i<controls.size();++i)
        if(std::abs(controls[i].read()-restored[i].read())>.00001f) return 15;
    return 0;
}

int patinaTest()
{
    using namespace rigx;
    Patina dsp;
    for(int rate:{44100,48000,96000}) {
        dsp.prepare(rate,128);
        Patina::Params p{};
        p[19]=100; p[20]=120;
        std::array<float,128> l{},r{};
        auto run=[&](float level) {
            l.fill(level); r.fill(-level);
            dsp.process(l,r,p);
        };
        for(int n=0;n<100;++n) run(.25f);
        if(l.back()!=.25f || r.back()!=-.25f) return 13;
        p[24]=1;
        for(int n=0;n<10;++n) run(0);
        if(l.back()!=.25f || r.back()!=-.25f) return 14;
        p[24]=0;
        run(0);
        if(l.back()!=0 || r.back()!=0) return 15;
        p[0]=3; p[1]=p[2]=p[3]=100; p[19]=0; p[23]=1;
        for(int n=0;n<100;++n) run(.1f);
        p[19]=100; p[23]=2;
        for(int n=0;n<100;++n) run(.1f);
        if(std::abs(l.back()-.1f)>.001f) return 16;
        p[23]=0;
        for(int n=0;n<100;++n) run(.1f);
        if(l.back()<.4f) return 17;
    }
    constexpr auto type=BuiltInType::patina;
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& g=processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library=findWidget<PresetBrowser>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    if(!library || !chain) return 1;
    chain->select(0);
    for(size_t i=0;i<library->items.size();++i)
        if(library->items[i].type==type) library->activate(int(i));
    if(chain->title(0)!="PATINA" || !findWidget<juce::Slider>(editor,"Wear")) return 2;
    auto controls=RigSerializer::bindings(g,0,type,nullptr);
    if(controls.size()!=25 || g.getLatencySamples()!=0) return 3;
    for(auto& c:controls) if(!c.automation) return 4;
    juce::AudioBuffer<float> audio(2,64);
    juce::MidiBuffer midi;
    for(int order=0;order<24;++order) {
        controls[16].write(float(order)/23);
        for(int j:{0,4,8,12}) controls[j].write(float(1+order%5)/5);
        for(int n=0;n<160;++n) {
            for(int i=0;i<64;++i) {
                float x=.24f*std::sin(.036f*(64*n+i));
                audio.setSample(0,i,x); audio.setSample(1,i,-x);
            }
            if(!allocationChecked([&]{g.processBlock(audio,midi);})) return 5;
            for(int c=0;c<2;++c) for(int i=0;i<64;++i)
                if(!std::isfinite(audio.getSample(c,i)) || std::abs(audio.getSample(c,i))>4) return 6;
        }
    }
    controls[24].write(1);
    if(g.tailSeconds()<1.e8) return 7;
    controls[24].write(0);
    if(g.tailSeconds()>1.e8) return 8;
    juce::TemporaryFile file(".rigx");
    if(!loaded(RigSerializer::save(file.getFile(),g))) return 9;
    Render other;
    other.graph.prepareToPlay(48000,64);
    if(!loaded(RigSerializer::restore(juce::JSON::parse(file.getFile()),other.graph))
        || other.graph.getSlots()[0].type!=type) return 10;
    auto restored=RigSerializer::bindings(other.graph,0,type,nullptr);
    if(controls.size()!=restored.size()) return 11;
    for(size_t i=0;i<controls.size();++i)
        if(std::abs(controls[i].read()-restored[i].read())>1.e-5f) return 12;
    return 0;
}

int etherealTest()
{
    using namespace rigx;
    constexpr auto type=BuiltInType::ethereal;
    for(int layout:{RoutingPlan::dual,RoutingPlan::nested}) {
        Render render;
        auto& graph=render.graph;
        graph.prepareToPlay(48000,64);
        if(!loaded(graph.setTemplate(layout))) return 1;
        auto slot=graph.routing().sections[layout==RoutingPlan::dual?1:3].start;
        if(!loaded(graph.selectBuiltIn(slot,type)) || graph.getLatencySamples()!=2048) return 2;
        auto controls=RigSerializer::bindings(graph,slot,type,nullptr);
        if(controls.size()!=13) return 3;
        controls[5].write(0);
        for(bool bypass:{false,true,false}) {
            controls[5].write(bypass?1.f:0.f);
            graph.setSlotBypassed(slot,bypass);
            for(int i=0;i<100;++i) render.constant(0,0);
            for(int n=0;n<4096;n+=64) {
                render.audio.clear();
                if(!n) { render.audio.setSample(0,7,.5f); render.audio.setSample(1,41,-.25f); }
                graph.processBlock(render.audio,render.midi);
                for(int j=0;j<64;++j) {
                    if(std::abs(render.audio.getSample(0,j)-(n+j==2055?.5f:0.f))>1.e-5f
                        || std::abs(render.audio.getSample(1,j)-(n+j==2089?-.25f:0.f))>1.e-5f) return 4;
                }
            }
        }
        auto& s=graph.effects[slot].spatial;
        s.momentary=true;
        for(int i=0;i<120;++i) render.constant(.1f,-.2f);
        if(!s.held || controls[0].read()!=0) return 5;
        s.momentary=false;
        for(int i=0;i<120;++i) render.constant(0,0);
        if(s.held) return 6;
    }
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& g=processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library=findWidget<PresetBrowser>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    auto* undo=findWidget<juce::TextButton>(editor,"Undo");
    auto* redo=findWidget<juce::TextButton>(editor,"Redo");
    auto* ab=findWidget<juce::TextButton>(editor,"A/B");
    if(!library || !chain || !undo || !redo || !ab) return 7;
    chain->select(0);
    for(size_t i=0;i<library->items.size();++i)
        if(library->items[i].type==type) library->activate(int(i));
    auto* smear=findWidget<juce::Slider>(editor,"Smear");
    if(!smear || !findWidget<juce::TextButton>(editor,"Momentary Freeze")
       || chain->title(0)!="Ethereal" || processor.getLatencySamples()!=2048) return 8;
    auto controls=RigSerializer::bindings(g,0,type,nullptr);
    smear->setValue(.25,juce::sendNotificationSync);
    undo->onClick();
    if(controls[1].read()==.25f) return 9;
    redo->onClick();
    if(controls[1].read()!=.25f) return 10;
    for(auto& c:controls) {
        if(!c.automation) return 11;
        c.automation->setValue(c.type=="toggle"?1.f:.625f);
    }
    if(g.tailSeconds()<1.e8) return 12;
    ab->onClick();
    controls.front().write(0);
    if(g.tailSeconds()>100) return 13;
    ab->onClick();
    if(controls.front().read()!=1 || !checkEditorImage(editor)) return 14;
    juce::TemporaryFile file(".rigx");
    if(!loaded(RigSerializer::save(file.getFile(),g))) return 15;
    Render other;
    other.graph.prepareToPlay(48000,64);
    if(!loaded(RigSerializer::restore(juce::JSON::parse(file.getFile()),other.graph))
       || other.graph.getSlots()[0].type!=type || other.graph.getLatencySamples()!=2048) return 16;
    auto restored=RigSerializer::bindings(other.graph,0,type,nullptr);
    for(auto& c:restored) if(c.read()!=(c.type=="toggle"?1.f:.625f)) return 17;
    return 0;
}

int transposeTest()
{
    using namespace rigx;
    constexpr auto type=BuiltInType::transpose;
    for(int layout:{RoutingPlan::dual,RoutingPlan::nested}) {
        Render r;
        auto& graph=r.graph;
        graph.prepareToPlay(48000,64);
        if(!loaded(graph.setTemplate(layout))) return 1;
        auto slot=graph.routing().sections[layout==RoutingPlan::dual?1:3].start;
        if(!loaded(graph.selectBuiltIn(slot,type))) return 2;
        auto controls=RigSerializer::bindings(graph,slot,type,nullptr);
        if(controls.size()!=5) return 3;
        for(int size:{1024,2048,1024}) {
            controls.back().write(size==2048?1.f:0.f);
            if(graph.getLatencySamples()!=size) return 4;
            for(bool bypass:{false,true,false}) {
                controls.front().write(bypass?.25f:.5f);
                graph.setSlotBypassed(slot,bypass);
                for(int n=0;n<3*size;n+=64) r.constant(0,0);
                for(int n=0;n<2*size;n+=64) {
                    r.audio.clear();
                    if(!n) {
                        r.audio.setSample(0,5,.5f);
                        r.audio.setSample(1,47,-.25f);
                    }
                    graph.processBlock(r.audio,r.midi);
                    for(int j=0;j<64;++j)
                        if(std::abs(r.audio.getSample(0,j)-(n+j==size+5?.5f:0.f))>1.e-5f
                           || std::abs(r.audio.getSample(1,j)-(n+j==size+47?-.25f:0.f))>1.e-5f)
                            return 5;
                }
            }
        }
    }
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    auto& graph=processor.getGraphEngine();
    RigXAudioProcessorEditor editor(processor);
    auto* library=findWidget<PresetBrowser>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    auto* undo=findWidget<juce::TextButton>(editor,"Undo");
    auto* redo=findWidget<juce::TextButton>(editor,"Redo");
    auto* ab=findWidget<juce::TextButton>(editor,"A/B");
    if(!library || !chain || !undo || !redo || !ab) return 6;
    chain->select(0);
    for(size_t i=0;i<library->items.size();++i)
        if(library->items[i].type==type) library->activate(int(i));
    auto* coarse=findWidget<juce::Slider>(editor,"Coarse");
    auto* quality=findWidget<juce::ComboBox>(editor,"Quality");
    if(!coarse || !quality || chain->title(0)!="Transpose") return 7;
    coarse->setValue(.25,juce::sendNotificationSync);
    quality->setSelectedId(2,juce::sendNotificationSync);
    if(processor.getLatencySamples()!=2048) return 8;
    undo->onClick();
    if(processor.getLatencySamples()!=1024) return 9;
    redo->onClick();
    if(processor.getLatencySamples()!=2048) return 10;
    auto controls=RigSerializer::bindings(graph,0,type,nullptr);
    for(int j=0;j<4;++j) if(!controls[j].automation) return 11;
    controls[1].automation->setValue(.625f);
    controls[2].automation->setValue(1);
    controls[3].automation->setValue(.75f);
    ab->onClick();
    controls.back().write(0);
    ab->onClick();
    if(processor.getLatencySamples()!=2048 || !checkEditorImage(editor)) return 12;
    juce::TemporaryFile file(".rigx");
    if(!loaded(RigSerializer::save(file.getFile(),graph))) return 13;
    Render other;
    other.graph.prepareToPlay(48000,64);
    if(!loaded(RigSerializer::restore(juce::JSON::parse(file.getFile()),other.graph))
       || other.graph.getLatencySamples()!=2048 || other.graph.getSlots()[0].type!=type) return 14;
    auto restored=RigSerializer::bindings(other.graph,0,type,nullptr);
    const float expected[]{.25f,.625f,1,.75f,1};
    for(int j=0;j<5;++j) if(restored[j].read()!=expected[j]) return 15;
    return 0;
}

int spectralPdcTest()
{
    struct Transparent final : rigx::SlotProcess {
        rigx::spectral::StereoSTFT engine;
        explicit Transparent(int size) : engine(size,4) {}
        void prepare(double sr,int block) override { engine.prepare(sr,block); }
        int latencySamples() const noexcept override { return engine.getLatencySamples(); }
        void resetTail() noexcept override { engine.reset(); }
        void process(juce::AudioBuffer<float>& audio) noexcept override {
            auto count=std::size_t(audio.getNumSamples());
            engine.process({audio.getWritePointer(0),count},{audio.getWritePointer(1),count});
        }
    };
    using rigx::RoutingPlan;
    for(int layout:{RoutingPlan::dual,RoutingPlan::nested})
        for(int size:{512,1024,2048,4096})
        {
            Render r;
            r.graph.prepareToPlay(48000,64);
            if(!loaded(r.graph.setTemplate(layout))) return 1;
            auto slot=r.graph.routing().sections[layout==RoutingPlan::dual?1:3].start;
            if(!r.graph.replaceSlot(slot,std::make_unique<Transparent>(size))
                || r.graph.getLatencySamples()!=size) return 2;
            for(int block=0;block<2*size;block+=64) {
                r.audio.clear();
                if(block==0) {
                    r.audio.setSample(0,7,.5f);
                    r.audio.setSample(1,41,-.75f);
                }
                r.graph.processBlock(r.audio,r.midi);
                for(int j=0;j<64;++j) {
                    if(std::abs(r.audio.getSample(0,j)-(block+j==size+7?.5f:0.f))>1.e-6f
                       || std::abs(r.audio.getSample(1,j)-(block+j==size+41?-.75f:0.f))>1.e-6f)
                        return 3;
                }
            }
        }
    return 0;
}

int performanceEditorTest()
{
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000,64);
    RigXAudioProcessorEditor editor(processor);
    auto* library=findWidget<PresetBrowser>(editor);
    auto* chain=findWidget<SignalChainView>(editor);
    auto* master=findWidget<juce::TextButton>(editor,"Master Ceiling");
    auto* undo=findWidget<juce::TextButton>(editor,"Undo");
    if(!library || !chain || !master || !undo) return 16;
    int found=0;
    for(size_t i=0;i<library->items.size();++i) {
        auto entry=library->items[i];
        if(entry.type<rigx::BuiltInType::ceiling || entry.type>rigx::BuiltInType::nebula) continue;
        chain->select(found++);
        library->activate(int(i));
        if(chain->title(found-1)!=entry.name) return 17;
        auto* slider=findWidget<juce::Slider>(editor,entry.name=="Ceiling"?"Ceiling":
                    entry.name=="Flux"?"Cutoff":"Grain Size");
        if(!slider) return 18;
        slider->setValue(.45,juce::sendNotificationSync);
        if(entry.name!="Ceiling") {
            auto* menu=findWidget<juce::ComboBox>(editor,entry.name=="Flux"?"Mode":"Window");
            if(!menu || menu->getNumItems()<3) return 19;
            menu->setSelectedId(2,juce::sendNotificationSync);
        }
    }
    master->onClick();
    if(!processor.getGraphEngine().masterEnabled()) return 20;
    undo->onClick();
    return (found==3 && !processor.getGraphEngine().masterEnabled())?0:21;
}

int performanceRoutingTest()
{
    using namespace rigx;
    for(int layout:{RoutingPlan::dual,RoutingPlan::nested})
    {
        RigXAudioProcessor proc;
        proc.prepareToPlay(48000,64);
        auto& g=proc.getGraphEngine();
        if(!loaded(g.setTemplate(layout))) return 1;
        auto slot=g.routing().sections[layout==RoutingPlan::dual?1:3].start;
        for(auto type:{BuiltInType::flux,BuiltInType::nebula,BuiltInType::ceiling})
        {
            if(!loaded(g.selectBuiltIn(slot,type))) return 2;
            auto bindings=RigSerializer::bindings(g,slot,type,nullptr);
            if(bindings.size()!=(type==BuiltInType::ceiling?3:12)) return 3;
            for(auto& b:bindings) {
                if(!b.automation) return 4;
                b.automation->setValue(.75f);
                if(b.type=="selector" && b.display()!=b.choices[juce::roundToInt(.75f*(b.choices.size()-1))]) return 5;
            }
            juce::var data;
            if(!loaded(RigSerializer::capture(g,data))) return 6;
            for(auto& b:bindings) b.write(0);
            if(!loaded(RigSerializer::restore(juce::JSON::parse(juce::JSON::toString(data)),g))) return 7;
            for(auto& b:bindings) {
                if(b.read()<.6f) return 8;
                b.write(b.automation->getDefaultValue());
            }
            if(g.getLatencySamples()!=(type==BuiltInType::ceiling?128:0)) return 9;
        }
        juce::AudioBuffer<float> audio(2,64); juce::MidiBuffer midi;
        for(bool master:{false,true}) {
            g.setMasterEnabled(master);
            int latency=master?256:128;
            if(proc.getLatencySamples()!=latency) return 10;
            for(int n=0;n<32;++n) { audio.clear(); g.processBlock(audio,midi); }
            for(int n=0;n<6;++n) {
                audio.clear();
                if(n==0) audio.setSample(0,0,.25f);
                g.processBlock(audio,midi);
                for(int j=0;j<64;++j)
                    if(std::abs(audio.getSample(0,j)-(64*n+j==latency?.25f:0.f))>1.e-5f) return 11;
            }
        }
        auto state=RigSerializer::snapshot(g);
        g.setMasterEnabled(false);
        if(!loaded(RigSerializer::restore(state,g)) || !g.masterEnabled()) return 12;
        if(!g.clearSlot(slot)) return 13;
        g.jam.settings[JamEngine::Volume]=100;
        g.jam.playing=true;
        float gr=0;
        for(int n=0;n<400;++n) {
            for(int c=0;c<2;++c) for(int j=0;j<64;++j) audio.setSample(c,j,.88f);
            g.processBlock(audio,midi);
            if(audio.getMagnitude(0,64)>.892f) return 14;
            gr=std::max(gr,g.masterReduction());
        }
        if(gr<.05f) return 15;
    }
    return performanceEditorTest();
}

int spatialRoutingTest()
{
    using namespace rigx;
    for (int layout : {RoutingPlan::dual, RoutingPlan::nested})
        for (auto type : {BuiltInType::ambientFdnVerb, BuiltInType::microPitchDelay, BuiltInType::crystalsReverseDelay})
        {
            RigXAudioProcessor processor;
            processor.prepareToPlay(48000,64);
            auto& graph=processor.getGraphEngine();
            if (!loaded(graph.setTemplate(layout))) return 1;
            const auto& sections=graph.routing().sections;
            const auto slot=sections[layout==RoutingPlan::nested?3:1].start;
            const auto other=sections[layout==RoutingPlan::nested?4:2].start;
            if (!loaded(graph.selectBuiltIn(slot,type))) return 2;
            auto controls=RigSerializer::bindings(graph,slot,type,nullptr);
            if (controls.size()!=(type==BuiltInType::crystalsReverseDelay?14:type==BuiltInType::ambientFdnVerb?16:10)) return 3;
            for (auto& b:controls)
            {
                if (!b.automation || !processor.getParameters().contains(b.automation)) return 4;
                b.automation->setValue(b.type=="toggle"?1.f:.375f);
                if (b.read()!=(b.type=="toggle"?1.f:.375f)) return 5;
            }
            juce::TemporaryFile file(".rigx");
            if (!loaded(RigSerializer::save(file.getFile(),graph))) return 6;
            auto data=juce::JSON::parse(file.getFile());
            auto* saved=data["slots"][int(slot)].getDynamicObject();
            if (!saved || saved->getProperty("stateBase64").toString().isEmpty()) return 7;
            saved->removeProperty("parameters");
            if (!loaded(graph.swapSlots(slot,other))) return 8;
            controls.front().automation->setValue(.125f);
            if (RigSerializer::bindings(graph,other,type,nullptr).front().read()!=.375f) return 9;
            if (!loaded(RigSerializer::restore(data,graph)) || graph.getSlots()[slot].type!=type) return 10;
            controls=RigSerializer::bindings(graph,slot,type,nullptr);
            for (auto& b:controls)
                if (b.read()!=(b.type=="toggle"?1.f:.375f)) return 11;
            saved->setProperty("stateBase64","bad!");
            if (RigSerializer::restore(data,graph).wasOk()) return 12;

            // Only the dry signal can arrive in the first block. Unity dry
            // must coincide with the delayed sibling, including the inner fork.
            controls.front().automation->setValue(0);
            if (!graph.replaceSlot(other,std::make_unique<TestDelay>(17)) || graph.getLatencySamples()!=17)
                return 13;
            juce::AudioBuffer<float> audio(2,64);
            juce::MidiBuffer midi;
            for(int n=0;n<64;++n) { audio.clear(); graph.processBlock(audio,midi); }
            audio.clear();
            audio.setSample(0,0,1);
            graph.processBlock(audio,midi);
            for(int j=0;j<64;++j)
                if(std::abs(audio.getSample(0,j)-(j==17?1.f:0.f))>1.e-5f) return 14;
        }
    return 0;
}

int powerAmpTest()
{
    {
        using namespace rigx;
        if(ui::group(nativeEffect(BuiltInType::powerAmp)->category,BuiltInType::powerAmp)!=ui::amp) return 22;
        RoutingPlan plan;
        if(!loaded(RoutingPlan::make(RoutingPlan::dual,{1,1,1,1},plan))) return 23;
        std::array<Slot,4> slots{};
        auto note=[&]{
            auto checks=ui::chainChecks(plan,slots);
            return checks.empty()?juce::String():checks.front().message;
        };
        slots[1].type=BuiltInType::nam;
        slots[1].fileA=juce::File::getCurrentWorkingDirectory().getChildFile("[AMP] JCM.nam");
        slots[2].type=BuiltInType::powerAmp;
        if(note().isNotEmpty()) return 24;
        slots[2].type=BuiltInType::empty;
        slots[3].type=BuiltInType::powerAmp;
        if(!note().contains("power amp")) return 25;
        slots[1].gearType="preamp";
        if(note().isNotEmpty()) return 26;
        slots[1].gearType="amp_cab";
        if(!note().contains("Baffle")) return 27;
        std::atomic<bool> bypass{true};
        slots[3].bypassed.flag=&bypass;
        if(note().isNotEmpty()) return 28;
        bypass=false;
        slots[1].gearType.clear();
        slots[1].fileA=slots[1].fileA.getSiblingFile("JMP CLEAN.nam");
        if(!note().contains("unknown")) return 29;
        slots[1].fileA=slots[1].fileA.getSiblingFile("[PREAMP] JMP CLEAN.nam");
        if(note().isNotEmpty()) return 30;
        slots[2].type=BuiltInType::powerAmp;
        if (!note().contains("also runs FORGE")) return 31;
        slots[1].type=slots[2].type=BuiltInType::dualIR;
        slots[3].type=BuiltInType::empty;
        if (note().isNotEmpty()) return 32;
        slots[3].type=BuiltInType::dualIR;
        if (!note().contains("also runs a cabinet")) return 33;
        slots[1].type=BuiltInType::nam;
        slots[1].gearType="amp_cab";
        slots[2].type=BuiltInType::irReverb;
        if (!note().contains("may include a cabinet")) return 34;
        bypass=true;
        if (note().isNotEmpty()) return 35;
        slots[2].unavailable=new juce::DynamicObject();
        slots[2].unavailable.getDynamicObject()->setProperty("plugin","test");
        if (!note().contains("Missing plugin")) return 36;
        if (!loaded(RoutingPlan::make(RoutingPlan::nested,{1,1,1,1,1,1},plan))) return 37;
        ui::SignalRoutes routes(plan);
        if (routes.upstream[3][1] || routes.upstream[4][3] || !routes.upstream[5][4]) return 38;
        for (auto e:plan.edges)
            if (routes.through(e,3) != (e.to!=1 && e.from!=1 && e.to!=4 && e.from!=4)) return 39;
    }
    {
        RigXAudioProcessor processor;
        processor.prepareToPlay(48000,64);
        auto& graph=processor.getGraphEngine();
        if (!loaded(graph.setTemplate(rigx::RoutingPlan::serial))) return 40;
        for (size_t i=0;i<3;++i)
            if (!loaded(graph.selectBuiltIn(i,BuiltInType::powerAmp))) return 41;
        RigXAudioProcessorEditor editor(processor);
        editor.setSize(1000,600);
        auto* chain=findWidget<SignalChainView>(editor);
        auto* show=findWidget<juce::TextButton>(editor,"Show slot");
        auto* next=findWidget<juce::TextButton>(editor,"Next");
        if (!chain || !show || !next || !show->isVisible() || !next->isVisible() || chain->checks.size()!=2) return 42;
        next->onClick();
        show->onClick();
        if (chain->selected!=2 || !checkEditorImage(editor)) return 43;
        chain->bypass(2);
        if (next->isVisible() || !show->isVisible()) return 44;
        chain->bypass(1);
        if (show->isVisible() || !chain->checks.empty()) return 45;
    }
    using namespace rigx;
    for(int rate:{44100,48000,88200,96000,192000})
    for(int layout=RoutingPlan::serial;layout<=RoutingPlan::nested;++layout) {
        Render r;
        auto& graph=r.graph;
        graph.prepareToPlay(rate,64);
        if(!loaded(graph.setTemplate(layout))) return 1;
        graph.setMasterEnabled(true);
        int masterDelay=graph.getLatencySamples();
        graph.setMasterEnabled(false);
        const auto& sections=graph.routing().sections;
        auto slot=sections[layout==1?0:layout==RoutingPlan::nested?3:1].start;
        if(!loaded(graph.selectBuiltIn(slot,BuiltInType::powerAmp))) return 2;
        if(layout==RoutingPlan::cascade &&
           !loaded(graph.selectBuiltIn(sections[4].start,BuiltInType::powerAmp))) return 3;
        int expected=layout==RoutingPlan::cascade?32:16;
        if(graph.getLatencySamples()!=expected) return 4;
        graph.setMasterEnabled(true);
        if(graph.getLatencySamples()!=expected+masterDelay) return 9;
        graph.setMasterEnabled(false);
        graph.effects[slot].spatial.set(powerAmpStart+4,.73f);
        auto data=RigSerializer::snapshot(graph);
        graph.effects[slot].spatial.set(powerAmpStart+4,.15f);
        if(!loaded(RigSerializer::restore(data,graph)) ||
           std::abs(graph.effects[slot].spatial.params[powerAmpStart+4]-.73f)>.001f) return 5;
        for(bool bypass:{false,true,false}) {
            graph.setSlotBypassed(slot,bypass);
            if(layout==RoutingPlan::cascade) graph.setSlotBypassed(graph.routing().sections[4].start,bypass);
            int count=0;
            startJamAllocationCheck(count);
            for(int n=0;n<24;n++) r.constant(0,0);
            endJamAllocationCheck();
            if(count) return 10;
            if(graph.getLatencySamples()!=expected) return 6;
            r.audio.clear();
            r.audio.setSample(0,0,.1f);
            graph.processBlock(r.audio,r.midi);
            int peak=0;
            for(int i=0;i<64;i++) {
                auto x=r.audio.getSample(0,i);
                if(!std::isfinite(x) || (bypass && std::abs(x-(i==expected?.1f:0.f))>1.e-6f)) return 7;
                if(std::abs(x)>std::abs(r.audio.getSample(0,peak))) peak=i;
            }
            // Measured wet maxima include the reactive phase response and
            // varying dry contribution. Bypass always uses exact fixed PDC.
            int wetPeak=16;
            if(layout==RoutingPlan::cascade)
                wetPeak=rate==44100?31:rate==192000?34:33;
            else if(layout==RoutingPlan::serial || (layout==2 && rate!=192000))
                wetPeak=rate==192000?20:rate==96000?18:rate==88200?15:17;
            else if(layout==3 && rate<=48000) wetPeak=17;
            if(peak!=(bypass?expected:wetPeak)) return 8;
        }
    }
    RigXAudioProcessor plugin;
    plugin.prepareToPlay(48000,64);
    auto& graph=plugin.getGraphEngine();
    if(!loaded(graph.selectBuiltIn(0,BuiltInType::powerAmp))) return 11;
    auto* parameter=graph.spatialHost[0][powerAmpStart];
    if(!parameter || parameter->getNumSteps()!=4) return 12;
    parameter->setValueNotifyingHost(1.f);
    if(graph.effects[0].spatial.params[powerAmpStart]!=1.f) return 13;
    juce::MemoryBlock saved;
    plugin.getStateInformation(saved);
    parameter->setValueNotifyingHost(0.f);
    plugin.setStateInformation(saved.getData(),int(saved.getSize()));
    if(parameter->getValue()!=1.f || plugin.getLatencySamples()!=graph.getLatencySamples()) return 14;
    RigXAudioProcessorEditor editor(plugin);
    auto* panel=findWidget<BlockFaceplateView>(editor);
    auto* undo=findWidget<juce::TextButton>(editor,"Undo");
    auto* redo=findWidget<juce::TextButton>(editor,"Redo");
    auto* ab=findWidget<juce::TextButton>(editor,"A/B");
    if(!panel || !undo || !redo || !ab) return 15;
    panel->showSlot(0,"FORGE");
    auto* tube=findWidget<juce::ComboBox>(*panel,"Tube");
    if(!tube || tube->getNumItems()!=4 || !checkEditorImage(*panel)) return 16;
    tube->setSelectedItemIndex(0,juce::sendNotificationSync);
    if(parameter->getValue()!=0.f) return 17;
    undo->onClick();
    if(parameter->getValue()!=1.f) return 18;
    redo->onClick();
    if(parameter->getValue()!=0.f) return 19;
    ab->onClick();
    parameter->setValueNotifyingHost(1.f);
    ab->onClick();
    if(parameter->getValue()!=0.f) return 20;
    ab->onClick();
    if(parameter->getValue()!=1.f) return 21;
    return 0;
}

int routingTest()
{
    using rigx::RoutingPlan;
    for (int layout = RoutingPlan::serial; layout <= RoutingPlan::nested; ++layout)
    {
        Render r;
        r.graph.prepareToPlay(48000, 64);
        if (! loaded(r.graph.setTemplate(layout)))
            return 1;
        const auto& plan = r.graph.routing();
        for (const auto& edge : plan.edges)
            if (plan.positions[edge.from].column >= plan.positions[edge.to].column)
                return 1;
        r.constant(0.625f, -0.375f);
        if (std::abs(r.audio.getSample(0, 63) - 0.625f) > 1.e-6f
            || std::abs(r.audio.getSample(1, 63) + 0.375f) > 1.e-6f)
            return 1;
        if (layout == 8)
        {
            for (int i = 0; i < 7; ++i)
                r.graph.paths[i].level = 0;
            auto& last = r.graph.paths[7];
            last.blend = 1;
            last.mono = true;
            last.invert = true;
            last.pan = -1;
            for (int i = 0; i < 24; ++i)
                r.constant(0.625f, -0.375f);
            if (std::abs(r.audio.getSample(0, 63) + 0.125f) > 1.e-6f
                || std::abs(r.audio.getSample(1, 63)) > 1.e-6f)
                return 1;
        }
        if (layout != RoutingPlan::nested && layout != RoutingPlan::cascade)
            continue;
        const int delays[] { 3, 11, 5, 7, 13, 2, 4 };
        for (std::size_t j = 0; j < plan.sections.size(); ++j)
            if (! r.graph.replaceSlot(plan.sections[j].start, std::make_unique<TestDelay>(delays[j])))
                return 1;
        // Nested: 3 + max(11, 5 + max(7, 13)) + 2. Cascade: 3 + max(11, 5) + 7 + max(13, 2) + 4.
        const int expected = layout == RoutingPlan::nested ? 23 : 38;
        if (r.graph.getLatencySamples() != expected)
            return 1;
        r.constant(0, 0);
        r.audio.clear();
        r.audio.setSample(0, 0, 1);
        r.graph.processBlock(r.audio, r.midi);
        for (int i = 0; i < 64; ++i)
            if (std::abs(r.audio.getSample(0, i) - (i == expected ? 1.f : 0.f)) > 1.e-6f)
                return 1;
    }
    return 0;
}

int routingStateTest()
{
    using rigx::RigSerializer;
    using rigx::RoutingPlan;
    RigXAudioProcessor processor;
    processor.prepareToPlay(48000, 64);
    auto& graph = processor.getGraphEngine();
    auto legacy = RigSerializer::snapshot(graph);
    legacy.getDynamicObject()->setProperty("schemaVersion", 2);
    legacy.getDynamicObject()->removeProperty("template");
    legacy.getDynamicObject()->removeProperty("sections");
    legacy["routing"].getDynamicObject()->removeProperty("A Mono");
    legacy["routing"].getDynamicObject()->removeProperty("B Mono");
    if (! loaded(graph.pluginHost().scan(juce::File(RIGX_FIXTURES), false)))
        return 1;
    for (const auto& d : graph.pluginHost().getKnownPlugins().getTypes())
        if (d.pluginFormatName == "CLAP" && ! loaded(graph.insertPlugin(3, d)))
            return 1;
    auto* fx = graph.hostedEffect(3);
    graph.setSlotBypassed(3, true);
    if (! fx || ! fx->write(0, 0.625f) || ! loaded(graph.resizeSection(0, 1))
        || graph.hostedEffect(4) != fx || ! graph.getSlot(4)->bypassed || graph.getLatencySamples() != 7
        || ! loaded(graph.resizeSection(0, -1)) || graph.hostedEffect(3) != fx)
        return 1;
    if (! loaded(graph.selectBuiltIn(2, BuiltInType::gate)) || graph.resizeSection(0, -1).wasOk())
        return 1;

    RigXAudioProcessorEditor editor(processor);
    auto* menu = findWidget<juce::ComboBox>(editor, "Routing template");
    auto* section = findWidget<juce::ComboBox>(editor, "Section");
    auto* add = findWidget<juce::TextButton>(editor, "+ Slot");
    auto* undo = findWidget<juce::TextButton>(editor, "Undo");
    auto* redo = findWidget<juce::TextButton>(editor, "Redo");
    if (! menu || ! section || ! add || ! undo || ! redo)
        return 1;
    menu->setSelectedId(RoutingPlan::nested, juce::sendNotificationSync);
    section->setSelectedId(4, juce::sendNotificationSync);
    add->onClick();
    if (graph.routing().layout != RoutingPlan::nested || graph.routing().sizes[3] != 3
        || graph.hostedEffect(3) != fx)
        return 1;
    undo->onClick();
    if (graph.routing().count != 12 || graph.routing().sizes[3] != 2)
        return 1;
    redo->onClick();
    auto* inner = findWidget<juce::TextButton>(editor, "SPLIT 2");
    if (! inner || ! inner->isVisible() || graph.routing().count != 13)
        return 1;
    inner->onClick();
    auto* mono = findWidget<juce::TextButton>(editor, "B Mono");
    if (! mono)
        return 1;
    mono->setToggleState(true, juce::dontSendNotification);
    mono->onClick();
    editor.setSize(1450, 940);
    if (! graph.groups[1].paths[1].mono || graph.paths[1].mono || ! checkEditorImage(editor))
        return 1;
    graph.groups[1].paths[0].pan = 0.75f;
    graph.groups[1].split.mode = rigx::SplitMode::crossover;
    juce::TemporaryFile file(".rigx");
    if (! loaded(RigSerializer::save(file.getFile(), graph)) || ! loaded(editor.loadPreset(file.getFile())))
        return 1;
    Render restored;
    restored.graph.prepareToPlay(48000, 64);
    auto& other = restored.graph;
    if (! loaded(other.pluginHost().scan(juce::File(RIGX_FIXTURES), false))
        || ! loaded(RigSerializer::restore(juce::JSON::parse(file.getFile()), other))
        || other.routing().layout != RoutingPlan::nested || other.routing().sizes != graph.routing().sizes
        || ! other.groups[1].paths[1].mono || other.groups[1].paths[0].pan != 0.75f
        || other.groups[1].split.mode != rigx::SplitMode::crossover
        || ! other.hostedEffect(3) || other.hostedEffect(3)->read(0) != 0.625f || ! other.getSlot(3)->bypassed)
        return 1;
    auto bad = RigSerializer::snapshot(other);
    bad.getDynamicObject()->setProperty("template", 99);
    if (RigSerializer::restore(bad, other).wasOk() || other.routing().layout != RoutingPlan::nested)
        return 1;
    if (! loaded(RigSerializer::restore(legacy, other)) || other.routing().layout != RoutingPlan::dual
        || other.routing().count != 12 || other.hostedEffect(3) || other.paths[1].mono)
        return 1;
    if (! loaded(other.setTemplate(8)))
        return 1;
    while (other.routing().count < 64)
        if (! loaded(other.resizeSection(8, 1)))
            return 1;
    if (other.resizeSection(8, 1).wasOk() || ! other.getSlot(63) || other.getSlot(64)
        || ! loaded(other.selectBuiltIn(63, BuiltInType::gate)))
        return 1;
    restored.constant(0.5f, 0.5f);
    return ! other.getSlot(63)->occupied || other.routing().count != 64 ? 1 : 0;
}

int asymmetricLatency()
{
    RigXAudioProcessor processor;
    auto& graph = processor.getGraphEngine();
    constexpr int blockSize = 16;
    processor.prepareToPlay(48000.0, blockSize);
    auto shorter = std::make_unique<TestDelay>(21);
    auto* probe = shorter.get();
    if (! graph.replaceSlot(0, std::make_unique<TestDelay>(5))
        || ! graph.replaceSlot(3, std::make_unique<TestDelay>(37))
        || ! graph.replaceSlot(6, std::move(shorter))
        || ! graph.replaceSlot(9, std::make_unique<TestDelay>(7)))
        return 1;

    constexpr int expectedLatency = 5 + 37 + 7;
    juce::AudioBuffer<float> audio(2, blockSize);
    juce::MidiBuffer midi;
    const auto signal = [](int t, int ch)
    {
        return t < 0 ? 0.0f : static_cast<float>((t * 13 + ch * 7) % 101 - 50) / 64.0f;
    };
    for (int block = 0; block < 24; ++block)
    {
        if (block == 6 || block == 13)
            graph.setSlotBypassed(6, block == 6);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < blockSize; ++i)
                audio.setSample(ch, i, signal(block * blockSize + i, ch));
        const int before = probe->calls;
        processor.processBlock(audio, midi);
        const bool skipped = block > 6 && block < 13;
        if (probe->calls != before + (skipped ? 0 : 1)
            || graph.getLatencySamples() != expectedLatency
            || processor.getLatencySamples() != expectedLatency)
        {
            std::cerr << "Unexpected wet processing or PDC at block " << block << '\n';
            return 1;
        }
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < blockSize; ++i)
            {
                const int t = block * blockSize + i;
                const auto actual = audio.getSample(ch, i);
                if (! std::isfinite(actual) || std::abs(actual - signal(t - expectedLatency, ch)) > 1.0e-6f)
                {
                    std::cerr << "Misaligned output at sample " << t << ", channel " << ch << '\n';
                    return 1;
                }
            }
    }
    if (! graph.replaceSlot(3, nullptr) || processor.getLatencySamples() != 5 + 21 + 7)
        return 1;
    processor.processBlock(audio, midi);
    processor.releaseResources();
    return 0;
}
}

int factoryTest();
int midiTest(std::string_view);
int looperTest(std::string_view);
int jamTest(std::string_view);
int persistenceTest(std::string_view);
int foundryRoutingTests(const char*);
int phaseTests(const char*);
int gainTests(const char*);
int automationTests(const char*);
int aliasingTests(const char*);
int foundryRealtimeTests();
int realtimeTests();
int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialise;
    if(argc==2 && std::string_view(argv[1])=="--faceplates") return faceplateTest();
    if(argc==2 && std::string_view(argv[1])=="--asset-catalog") return assetCatalogTest();
    if(argc==2 && std::string_view(argv[1])=="--factory") return factoryTest();
    if (argc==3 && std::string_view(argv[1])=="--midi") return midiTest(argv[2]);
    if (argc==3 && std::string_view(argv[1])=="--persistence")
        return persistenceTest(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "--looper")
        return looperTest(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "--jam")
        return jamTest(argv[2]);
    if (argc == 2 && std::string_view(argv[1]) == "--calibration") return calibrationTest();
    if (argc == 2 && std::string_view(argv[1]) == "--tuner-pitch") return tunerPitchTest();
    if (argc == 2 && std::string_view(argv[1]) == "--tuner-editor") return tunerEditorTest();
    if (argc == 2 && std::string_view(argv[1]) == "--power-amp") return powerAmpTest();
    if (argc == 2 && std::string_view(argv[1]) == "--timber") return timberTest();
    if (argc == 2 && std::string_view(argv[1]) == "--undertow") return undertowTest();
    if (argc == 2 && std::string_view(argv[1]) == "--hush") return hushTest();
    if (argc == 2 && std::string_view(argv[1]) == "--silence") return silenceRoutingTest();
    if (argc == 2 && std::string_view(argv[1]) == "--pedal-tools") return pedalToolsTest();
    if (argc == 2 && std::string_view(argv[1]) == "--ember") return emberTest();
    if (argc == 2 && std::string_view(argv[1]) == "--sculpt") return sculptTest();
    if (argc == 2 && std::string_view(argv[1]) == "--twin") return twinTest();
    if (argc == 2 && std::string_view(argv[1]) == "--big-squeeze") return bigSqueezeTest();
    if (argc == 2 && std::string_view(argv[1]) == "--fracture") return fractureTest();
    if (argc == 2 && std::string_view(argv[1]) == "--patina") return patinaTest();
    if (argc == 2 && std::string_view(argv[1]) == "--ethereal") return etherealTest();
    if (argc == 2 && std::string_view(argv[1]) == "--transpose") return transposeTest();
    if (argc == 2 && std::string_view(argv[1]) == "--spectral-pdc") return spectralPdcTest();
    if (argc == 2 && std::string_view(argv[1]) == "--performance") return performanceRoutingTest();
    if (argc == 2 && std::string_view(argv[1]) == "--spatial") return spatialRoutingTest();
    if (argc == 2 && std::string_view(argv[1]) == "--routing")
        return routingTest();
    if (argc == 2 && std::string_view(argv[1]) == "--routing-state")
        return routingStateTest();
    if (argc == 3 && std::string_view(argv[1]) == "--native-editor")
    {
        Render r;
        r.graph.prepareToPlay(48000, 480);
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> found;
        format.findAllTypesForFile(found, juce::String::fromUTF8(argv[2]));
        if (found.isEmpty() || ! loaded(r.graph.insertPlugin(0, *found[0])))
            return 1;
        BlockFaceplateView drawer(r.graph);
        drawer.setSize(900, 245);
        drawer.error = [](juce::String msg) { std::cerr << msg << '\n'; };
        drawer.showSlot(0, found[0]->name);
        auto* button = findWidget<juce::TextButton>(drawer, "Open Native UI");
        if (! button || ! button->isVisible())
            return 1;
        const auto count = juce::TopLevelWindow::getNumTopLevelWindows();
        for (int i = 0; i < 2; ++i)
        {
            button->onClick();
            button->onClick();
            auto* editor = r.graph.hostedEffect(0)->createEditor();
            auto* window = editor ? editor->findParentComponentOfClass<juce::DocumentWindow>() : nullptr;
            if (! window || ! window->isOnDesktop() || ! window->isVisible()
                || window->getContentComponent() != editor || juce::TopLevelWindow::getNumTopLevelWindows() != count + 1)
                return 1;
            std::cout << found[0]->name << " window " << editor->getWidth() << "x" << editor->getHeight() << '\n';
            if (i == 0)
                window->closeButtonPressed();
            else
                drawer.detach();
            if (juce::TopLevelWindow::getNumTopLevelWindows() != count)
                return 1;
        }
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--plugin-state")
        return pluginStateTest();
    if (argc == 2 && std::string_view(argv[1]) == "--nam-conversion")
        return conversionTest();
    if (argc == 2 && std::string_view(argv[1]) == "--editor")
        return editorTest();
    if (argc == 2 && std::string_view(argv[1]) == "--templates") return templatesTest();
    if (argc == 3 && std::string_view(argv[1]) == "--foundry-routing") return foundryRoutingTests(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "--phase") return phaseTests(argv[2]);
    if (argc == 2 && std::string_view(argv[1]) == "--gain-integrity") return gainTests(nullptr);
    if (argc == 3 && std::string_view(argv[1]) == "--gain-render") return gainTests(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "--automation") return automationTests(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "--aliasing") return aliasingTests(argv[2]);
    if (argc == 2 && std::string_view(argv[1]) == "--foundry-realtime") return foundryRealtimeTests();
    if (argc == 2 && std::string_view(argv[1]) == "--realtime") return realtimeTests();
    if (argc == 2 && std::string_view(argv[1]) == "--ui-profile") return profileEditor();
    if (argc == 2 && std::string_view(argv[1]) == "--meters") return meterTest();
    if (argc == 2 && std::string_view(argv[1]) == "--new-rig") return newRigTest();
    if (argc == 2 && std::string_view(argv[1]) == "--manifest")
        return manifestTest();
    if (argc == 3 && std::string_view(argv[1]) == "--host")
        return hostTest(juce::String::fromUTF8(argv[2]));
    if (argc == 2 && std::string_view(argv[1]) == "--nam")
        return namTest();
    if(argc==2 && std::string_view(argv[1])=="--foundry-lifecycle") return foundryLifecycleTest();
    if(argc==2 && std::string_view(argv[1])=="--foundry-integrity") return foundryIntegrityTest();
    if(argc==2 && std::string_view(argv[1])=="--foundry-channels") return foundryChannelsTest();
    if (argc == 2 && std::string_view(argv[1]) == "--aida")
        return aidaTest();
    if (argc == 2 && std::string_view(argv[1]) == "--model-swap")
        return swapTest();
    if (argc == 2 && std::string_view(argv[1]) == "--asymmetric-latency")
        return asymmetricLatency();
    if (argc == 2 && std::string_view(argv[1]) == "--squeeze-lift")
        return squeezeLiftTest();
    if (argc == 2 && std::string_view(argv[1]) == "--dirt")
        return dirtTest();
    if (argc == 2 && std::string_view(argv[1]) == "--contour")
        return contourTest();
    if (argc == 2 && std::string_view(argv[1]) == "--native-state")
        return nativeStateTest();
    if (argc == 2 && std::string_view(argv[1]) == "--analog-drive")
        return analogDriveTest();
    if (argc == 2 && std::string_view(argv[1]) == "--modulation")
        return modulationTest();
    if (argc == 2 && std::string_view(argv[1]) == "--bucket-delay")
        return bucketDelayTest();
    if (argc == 2 && std::string_view(argv[1]) == "--analog-state")
        return analogStateTest();
    if (argc == 2 && std::string_view(argv[1]) == "--gate")
        return gateTest();
    if (argc == 2 && std::string_view(argv[1]) == "--profile-reverb") return profileReverb();
    if (argc == 2 && std::string_view(argv[1]) == "--pedal-loaders")
        return pedalLoaderTest();
    if (argc == 2 && std::string_view(argv[1]) == "--dual-ir")
        return cabinetTest();
    if (argc == 2 && std::string_view(argv[1]) == "--crossover")
        return crossoverTest();

    rigx::GraphEngine graph;
    if (graph.getSlots().size() != 12)
        return 1;

    if (! graph.setSlot(3, rigx::SignalPath::pathA)
        || ! graph.setSlot(6, rigx::SignalPath::pathB)
        || ! graph.setSlot(9, rigx::SignalPath::post)
        || graph.setSlot(0, rigx::SignalPath::pathA)
        || graph.setSlot(12, rigx::SignalPath::post))
        return 1;

    graph.setPathGains(0.25f, 0.75f);
    if (! graph.setSlotBypassed(3, true)
        || graph.getSlot(3) == nullptr
        || ! graph.getSlot(3)->bypassed)
        return 1;

    graph.prepareToPlay(48000.0, 64);

    juce::AudioBuffer<float> audio(2, 64);
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
            audio.setSample(channel, sample,
                            0.2f * std::sin(0.13f * static_cast<float>(sample + channel)));

    juce::MidiBuffer midi;
    graph.processBlock(audio, midi);

    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
        {
            const auto expected = 0.2f * std::sin(0.13f * static_cast<float>(sample + channel));
            if (std::abs(audio.getSample(channel, sample) - expected) > 1.0e-5f)
                return 1;
        }

    graph.releaseResources();
    return 0;
}
