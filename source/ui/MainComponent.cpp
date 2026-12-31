#include "RigTemplates.h"
#include "../core/RigAssets.h"
#include "MainComponent.h"
#include "ForgeNotice.h"
#include "StudioSettings.h"
#include "RigBrowser.h"
#ifdef JucePlugin_Name
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using rigx::RigSerializer;
using rigx::BuiltInType;
using rigx::RoutingPlan;
using namespace palette;

namespace
{
constexpr int statusHeight = 32, libraryWidth = 256;
}

void RigXAudioProcessorEditor::PanelDivider::mouseDown(const juce::MouseEvent& e)
{
    startY = e.getScreenY();
    startHeight = getParentComponent()->getHeight() - statusHeight - getBottom();
}

void RigXAudioProcessorEditor::PanelDivider::mouseDrag(const juce::MouseEvent& e)
{
    if (e.getNumberOfClicks() == 1)
        adjust(std::max(0, startHeight + startY - e.getScreenY()));
}

void RigXAudioProcessorEditor::PanelDivider::mouseDoubleClick(const juce::MouseEvent&)
{
    adjust(-1);
}

void RigXAudioProcessorEditor::PanelDivider::paint(juce::Graphics& g)
{
    const bool hot = isMouseOverOrDragging();
    g.fillAll(base);
    g.setColour(hot ? gold.withAlpha(.55f) : rule);
    g.drawHorizontalLine(getHeight()/2, 0.f, float(getWidth()));
    g.setColour(hot || hasKeyboardFocus(false) ? gold : muted);
    g.fillRoundedRectangle(getLocalBounds().withSizeKeepingCentre(46, 3).toFloat(), 1.5f);
}

RigXAudioProcessorEditor::RigXAudioProcessorEditor(RigXAudioProcessor& p)
    : AudioProcessorEditor(p), engine(p), graph(p.getGraphEngine()),
      chainView(graph), drawer(graph), library(graph), jam(graph), tuner(p.tuner)
{
    setLookAndFeel(&style);
    addAndMakeVisible(meters);
    for (auto& peak:engine.peaks) peak.take();
    for (juce::Component* c : std::initializer_list<juce::Component*>{
             &chainScroll, &layoutMenu, &sectionMenu, &addSlot, &removeSlot, &capacity,
             &drawer, &library, &presets, &newRig, &load, &save, &undo, &redo, &ab, &browse, &status })
        addAndMakeVisible(c);
    addAndMakeVisible(divider);
    divider.setName("Resize slot editor");
    divider.setWantsKeyboardFocus(true);
    divider.setHelpText("Up and Down adjust the panel height. Home restores the automatic height.");
    divider.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    divider.setTooltip("Drag to resize the signal chain and slot editor. Double-click to reset.");
    divider.adjust = [this](int height)
    {
        divider.preferred = height == -1 ? -1 : std::max(0, height);
        resized();
    };
    chainScroll.setViewedComponent(&chainView, false);
    addChildComponent(jam);
    addChildComponent(tuner);
    addAndMakeVisible(tunerTab);
    tunerTab.onClick=[this]{showJam(false,true);};
    addAndMakeVisible(rigTab);
    addAndMakeVisible(jamTab);
    addAndMakeVisible(masterLimit);
    masterLimit.setName("Master Ceiling");
    ab.getProperties().set("midiTarget","snap");
    masterLimit.getProperties().set("midiTarget","master");
    tunerTab.getProperties().set("midiTarget","tuner");
    inputMute.getProperties().set("midiTarget","mute");
    for(auto* b:{&learn,&inputMute,&omni,&globalMap}) {
        addAndMakeVisible(b);
        b->setName(b->getButtonText());
        b->setColour(juce::TextButton::buttonOnColourId,gold);
    }
    learn.setTooltip("Standalone: Options > Audio/MIDI Settings > MIDI Inputs. Select a control, then move your pedal.");
    omni.setClickingTogglesState(true);
    omni.setTooltip("Learn the next control on all MIDI channels");
    globalMap.setClickingTogglesState(true);
    globalMap.setTooltip("Keep this pedalboard map when opening rig files in this editor");
    learn.onClick=[this] { arm(learn.getToggleState()?"":"*"); };
    inputMute.onClick=[this] { graph.midiLearn.muted=!graph.midiLearn.muted.load(); };
    graph.midiLearn.onSnap=[this] { if(!busy) ab.onClick(); };
    graph.midiLearn.onTuner=[this](int v){showJam(false,v==1?!tuner.isVisible():v==3);};
    addAndMakeVisible(midiLayer);
    midiLayer.setAlwaysOnTop(true);
    masterLimit.setTooltip("Limit guitar and Jam output at -1 dBTP. Adds 128 samples of latency.");
    masterLimit.onClick=[this] {
        remember(RigSerializer::snapshot(graph));
        graph.setMasterEnabled(!graph.masterEnabled());
        message(graph.masterEnabled()?"Master Ceiling on   /   -1 dBTP   /   128 samples":"Master Ceiling off");
    };
    for (auto* tab : { &rigTab, &jamTab, &tunerTab })
    {
        ui::setLook(*tab, ui::Look::workspace);
        tab->setColour(juce::TextButton::buttonOnColourId, ui::studio::champagne);
    }
    for (auto* button : { &newRig, &load, &save, &undo, &redo, &ab, &browse,
                          &addSlot, &removeSlot, &learn, &omni, &globalMap, &inputMute, &masterLimit })
        ui::setLook(*button, ui::Look::ghost);
    presets.getProperties().set("studioPreset", true);
    presets.setColour(juce::ComboBox::backgroundColourId, ui::studio::well);
    presets.setColour(juce::ComboBox::textColourId, ui::studio::champagne);
    presets.setTooltip("Choose a factory or personal rig");
    undo.setTooltip("Undo the last rig edit");
    redo.setTooltip("Redo the last undone rig edit");
    rigTab.setToggleState(true,juce::dontSendNotification);
    rigTab.onClick=[this] { showJam(false); };
    jamTab.onClick=[this] { showJam(true); };
    jam.beforeEdit=[this] { remember(RigSerializer::snapshot(graph)); };
    jam.insert=[this]
    {
        size_t freeSlot=graph.slotCount;
        size_t index=0;
        for (auto& slot:graph.getSlots())
        {
            if (slot.type==BuiltInType::looper)
            {
                jam.beforeEdit();
                graph.setSlotBypassed(index,false);
                jam.refresh();
                return;
            }
            if (slot.path==rigx::SignalPath::pre && !slot.occupied && freeSlot==graph.slotCount)
                freeSlot=index;
            ++index;
        }
        if (freeSlot==graph.slotCount)
            return message("No empty PRE slot. Add a PRE slot on the Rig tab first.");
        auto before=RigSerializer::snapshot(graph);
        auto result=graph.selectBuiltIn(freeSlot,BuiltInType::looper);
        if (result.wasOk())
        {
            remember(before);
            chainView.selected=freeSlot;
            graph.setSlotBypassed(freeSlot,false);
            message("Pre-Amp Looper added to PRE.");
        }
        finish(result);
    };
    chainScroll.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::never);
    layoutMenu.setName("Routing template");
    sectionMenu.setName("Section");
    layoutMenu.setTitle("Routing template");
    sectionMenu.setTitle("Section");
    presets.setTitle("Browse rig presets");
    presets.setHelpText("Open the preset browser to search factory, personal and favorite rigs.");
    status.setTitle("Rig status");
    for (int id = RoutingPlan::serial; id <= RoutingPlan::nested; ++id)
        layoutMenu.addItem(RoutingPlan::name(id), id);
    layoutMenu.onChange = [this] { changeRouting(0); };
    sectionMenu.onChange = [this]
    {
        const auto index = sectionMenu.getSelectedItemIndex();
        if (index >= 0)
            select(graph.routing().sections.at(std::size_t(index)).start);
    };
    addSlot.onClick = [this] { changeRouting(1); };
    removeSlot.onClick = [this] { changeRouting(-1); };
    for (auto* button : { &newRig, &undo, &removeSlot })
        button->setConnectedEdges(juce::Button::ConnectedOnRight);
    for (auto* button : { &save, &redo, &addSlot })
        button->setConnectedEdges(juce::Button::ConnectedOnLeft);
    load.setConnectedEdges(juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
    newRig.setName("Create New Rig");
    newRig.setTooltip("New rig, routing templates or input selection");
    newRig.onClick = [this] { newRigMenu(); };
    load.setTooltip("Load a rig file");
    save.setTooltip("Save or Save As. An asterisk means unsaved changes.");
    ab.setTooltip("Swap between snapshots A and B");
    browse.setTooltip("Show or hide the library");
    addSlot.setTooltip("Add a slot to the selected section");
    removeSlot.setTooltip("Remove the last slot of the selected section");
    addChildComponent(chainNotice);
    addChildComponent(showCheck);
    addChildComponent(nextCheck);
    showCheck.setTooltip("Select the affected slot");
    nextCheck.setTooltip("Review the next signal chain check");
    showCheck.onClick=[this] {
        if (busy) return;
        refreshChecks();
        if (checkIndex<chainView.checks.size()) select(chainView.checks[checkIndex].slot);
    };
    nextCheck.onClick=[this] {if (!busy) refreshChecks(true);};
    chainNotice.setFont(ui::font(13));
    chainNotice.setColour(juce::Label::textColourId, gold);
    chainNotice.setColour(juce::Label::backgroundColourId, juce::Colour(0xff34291c));
    capacity.setFont(ui::caps(9.5f));
    capacity.setColour(juce::Label::textColourId, muted);
    status.setFont(ui::font(13));
    status.setColour(juce::Label::textColourId, ui::studio::label);
    message("Select a slot, then double-click a block in Library.");
    presets.setTextWhenNothingSelected("Current rig");
    library.status = drawer.error = [this](juce::String note) { message(note); };
    library.changed = [this]
    {
        presets.clear(juce::dontSendNotification);
        for (const auto& f : library.presets)
            presets.addItem(f.getFileNameWithoutExtension(), presets.getNumItems() + 1);
        presets.setText(activeTitle,juce::dontSendNotification);
    };
    library.refresh();
    if (graph.pluginHost().notice.isNotEmpty()) message(graph.pluginHost().notice);
    if (engine.recallNotice.isNotEmpty()) message(engine.recallNotice);
    library.scanned=[this]
    {
        for (const auto& slot:graph.getSlots())
            if (slot.unavailable.isObject())
            {
                const auto state=RigSerializer::snapshot(graph);
                drawer.detach();
                finish(RigSerializer::restore(state,graph));
                break;
            }
    };
    rigBrowser=std::make_unique<RigBrowser>(library);
    addChildComponent(*rigBrowser);
    presets.setScrollWheelEnabled(false);
    presets.browseRigs=[this] {
        if (!busy && !rigBrowser->isVisible()) rigBrowser->open(currentFile);
    };
    rigBrowser->dismiss=[this] {
        rigBrowser->setVisible(false);
        if (isShowing()) presets.grabKeyboardFocus();
    };
    rigBrowser->recall=[this](juce::File file) {
        if (!busy) confirmReplace([this,file]{loadPreset(file);});
    };
    presets.onChange = [this]
    {
        if (presets.getSelectedId() > 0)
        {
            auto file=library.presets[presets.getSelectedItemIndex()];
            presets.setText(activeTitle,juce::dontSendNotification);
            confirmReplace([this,file]{ loadPreset(file); });
        }
    };
    load.onClick = [this] { chooseFile(false); };
    save.onClick = [this] { saveMenu(); };
    undo.onClick = [this] { travel(false); };
    redo.onClick = [this] { travel(true); };
    ab.setName("A/B");
    ab.onClick = [this]
    {
        drawer.detach();
        auto result = graph.midiLearn.swapSnapshot();
        if (result.wasOk())
        {
            
            engine.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
            
            ab.setButtonText(graph.midiLearn.sideB ? "Snap B" : "Snap A");
            future.clear();
        }
        finish(result);
    };
    browse.setClickingTogglesState(true);
    browse.setToggleState(true, juce::dontSendNotification);
    browse.onClick = [this]
    {
        const bool show = browse.getToggleState(), smooth = isShowing() && ui::motion();
        auto& animator = juce::Desktop::getInstance().getAnimator();
        if (smooth && ! show)
            animator.fadeOut(&library, 140);
        library.setVisible(show);
        resized();
        repaint();
        if (smooth && show)
        {
            library.setAlpha(0);
            animator.animateComponent(&library, library.getBounds(), 1, 140, false, 1, 1);
        }
    };
    chainView.searchLibrary = drawer.findBlock.onClick = [this]
    {
        if (!library.isVisible())
        {
            browse.setToggleState(true, juce::dontSendNotification);
            browse.onClick();
        }
        library.focusSearch();
    };
    chainView.select = [this](auto i) { select(i); };
    chainView.bypass = [this](auto i)
    {
        remember(RigSerializer::snapshot(graph));
        graph.setSlotBypassed(i, ! graph.getSlot(i)->bypassed);
        refreshChecks();
        chainView.refresh();
    };
    drawer.loadAsset=[this](size_t i,BuiltInType type,juce::File file)
    {
        const bool pedal=type==BuiltInType::namPedal;
        PresetBrowser::Item item{pedal?"NAM Pedal":"IR Reverb",pedal?"Drive":"Reverb",file,{},type};
        if (file.existsAsFile()) return insertItem(item,i);
        picker=std::make_unique<juce::FileChooser>(item.name,graph.getSlot(i)->fileA.existsAsFile()?graph.getSlot(i)->fileA.getParentDirectory():library.folder,
                                                  pedal?"*.nam":"*.wav");
        picker->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this,item,i](const juce::FileChooser& chooser) mutable
            {
                item.file=chooser.getResult();
                if (item.file.existsAsFile()) insertItem(item,i);
            });
    };
    drawer.toggleBypass = [this] { chainView.bypass(chainView.selected); };
    drawer.beforeEdit = [this] { remember(RigSerializer::snapshot(graph)); };
    drawer.clearSlot = [this]
    {
        auto before = RigSerializer::snapshot(graph);
        drawer.detach();
        auto result = graph.selectBuiltIn(chainView.selected, BuiltInType::empty);
        if (result.wasOk())
        {
            graph.setSlotBypassed(chainView.selected, false);
            remember(before);
        }
        finish(result);
    };
    library.activate = [this](int row) { insert(row, chainView.selected); };
    chainView.drop = [this](int from, std::size_t to)
    {
        if (from < 0)
            return insert(-(from + 1), to);
        if (std::size_t(from) != to)
        {
            auto before = RigSerializer::snapshot(graph);
            drawer.detach();
            auto result = graph.swapSlots(std::size_t(from), to);
            if (result.wasOk())
            {
                remember(before);
                chainView.selected = to;
            }
            finish(result);
        }
    };
    addAndMakeVisible(settingsButton);
    ui::setLook(settingsButton,ui::Look::ghost);
    settingsPanel=std::make_unique<StudioSettings>();
    auto& studio=*settingsPanel;
    addChildComponent(studio);
    settingsButton.onClick=[this] {
        setupChecked=true;
        updateSettings();
        settingsPanel->open(false);
        updateSettings();
    };
    studio.dismissed=[this] {
#ifdef JucePlugin_Name
        if (auto* holder=juce::StandalonePluginHolder::getInstance())
            if (holder->settings != nullptr) holder->settings->setValue("rigxSetupSeen",true);
#endif
        settingsPanel->setVisible(false);
        if (isShowing()) settingsButton.grabKeyboardFocus();
    };
    studio.devices.onClick=[] {
#ifdef JucePlugin_Name
        if (auto* holder=juce::StandalonePluginHolder::getInstance()) holder->showAudioSettingsDialog();
#endif
    };
    studio.omni.onClick=[this]{omni.setToggleState(!omni.getToggleState(),juce::sendNotificationSync); updateSettings();};
    studio.mapping.onClick=[this]{globalMap.setToggleState(!globalMap.getToggleState(),juce::sendNotificationSync); updateSettings();};
    studio.input.onChange=[this]{changeInput(settingsPanel->input.getSelectedItemIndex());};
    studio.folder.onClick=[this]{library.chooseFolder();};
    studio.paths.onClick=[this]{library.pluginMenu(&settingsPanel->paths);};
    studio.scan.onClick=[this]{library.scanChanges(); settingsPanel->scanStatus=status.getText(); settingsPanel->repaint();};
    setResizable(true, true);
    setResizeLimits(1000, 600, 2400, 1400);
    setSize(1280, 720);
    finish(juce::Result::ok());
    markClean({});
    startTimerHz(24);
}

RigXAudioProcessorEditor::~RigXAudioProcessorEditor()
{
    stopTimer();
    graph.midiLearn.listen(false);
    graph.midiLearn.onSnap={};
    graph.midiLearn.onTuner={};
    engine.tuner.open(false);
    drawer.detach();
    setLookAndFeel(nullptr);
}

void RigXAudioProcessorEditor::visibilityChanged()
{
    // A DAW may hide the editor without destroying it. Never leave a hidden mute.
    if(!isVisible() && tuner.isVisible()) showJam(false);
}

void RigXAudioProcessorEditor::showJam(bool show,bool tune)
{
    engine.tuner.open(tune);
    tunerTab.setToggleState(tune,juce::dontSendNotification);
    chainNotice.setVisible(!tune && !show && !chainView.checks.empty());
    showCheck.setVisible(chainNotice.isVisible());
    nextCheck.setVisible(chainNotice.isVisible() && chainView.checks.size()>1);
    tuner.setVisible(tune);
    rigTab.setToggleState(!show && !tune,juce::dontSendNotification);
    jamTab.setToggleState(show,juce::dontSendNotification);
    for (auto* c:std::initializer_list<juce::Component*>{&chainScroll,&drawer,&divider,&layoutMenu,&sectionMenu,
             &addSlot,&removeSlot,&capacity,&browse})
        c->setVisible(!show && !tune);
    library.setVisible(!show && !tune && browse.getToggleState());
    jam.setVisible(show);
    if(tune) { tuner.tick(); message("Tuner  /  Dry input before effects. Mute silences the entire output while tuning."); }
    else
    if (show)
    {
        jam.refresh();
        message("Jam  /  Drums mix directly into the master output.");
    }
    else
    {
        drawer.sync();
        message(graph.jam.playing ? "Jam is playing. Return to Jam to stop." : "Rig");
    }
    resized();
    repaint();
}

void RigXAudioProcessorEditor::message(juce::String note)
{
    status.setTooltip(note);
    status.setText(note.replaceCharacter('\n', ' '), juce::dontSendNotification);
}

void RigXAudioProcessorEditor::select(std::size_t i)
{
    const auto& plan = graph.routing();
    if (i >= plan.count && (i < RoutingPlan::split || i >= RoutingPlan::input
                            || ! plan.branches[(i - RoutingPlan::split) / 2]))
        i = 0;
    for (std::size_t j = 0; j < plan.sections.size(); ++j)
    {
        const auto& s = plan.sections[j];
        if (i >= s.start && i < s.start + s.size)
            sectionMenu.setSelectedId(int(j + 1), juce::dontSendNotification);
    }
    const int section = sectionMenu.getSelectedItemIndex();
    addSlot.setEnabled(! busy && plan.count < RoutingPlan::limit);
    removeSlot.setEnabled(! busy && section >= 0 && plan.sections.at(std::size_t(section)).size > 1);
    chainView.highlight(i);
    resized();
    chainView.reveal(chainScroll, i);
    drawer.showSlot(i, chainView.title(i));
}

void RigXAudioProcessorEditor::changeRouting(int delta)
{
    const auto section = std::size_t(sectionMenu.getSelectedItemIndex());
    auto before = RigSerializer::snapshot(graph);
    drawer.detach();
    const auto result = delta ? graph.resizeSection(section, delta)
                              : graph.setTemplate(layoutMenu.getSelectedId());
    if (result.wasOk())
    {
        remember(before);
        const auto& plan = graph.routing();
        if (delta)
        {
            const auto& s = plan.sections.at(section);
            chainView.selected = s.start + s.size - 1;
        }
        else
            chainView.selected = 0;
        message(RoutingPlan::name(plan.layout) + "  /  " + juce::String(int(plan.count)) + " effect slots");
    }
    finish(result);
}

void RigXAudioProcessorEditor::remember(juce::var before)
{
    engine.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    if (past.size() >= 64)
        past.erase(past.begin());
    past.push_back(std::move(before));
    future.clear();
    undo.setEnabled(true);
    redo.setEnabled(false);
}

void RigXAudioProcessorEditor::endHostRecall(juce::Result result)
{
    if (result.wasOk())
    {
        past.clear();
        future.clear();
        arm("");
        
        ab.setButtonText(graph.midiLearn.sideB?"Snap B":"Snap A");
        presets.setText("Host session",juce::dontSendNotification);
        markClean({});
        message("Session restored.");
    }
    finish(result);
}

void RigXAudioProcessorEditor::finish(juce::Result result)
{
    busy = false;
    for (std::size_t i = 0; i < pending.size(); ++i)
        busy |= pending[i] = graph.loading(i);
    if (result.failed())
        message(result.getErrorMessage());
    else if (busy)
        message("Preparing captures...");
    else
        for (auto& s:graph.getSlots())
            if (s.unavailable.isObject())
            {
                auto id=s.unavailable["plugin"].toString();
                message("Missing: "+(id.isEmpty() ? s.unavailable["a"].toString() : id)
                        +". Settings retained. Restore the file and use Scan FX.");
                break;
            }
    for (juce::Component* c : std::initializer_list<juce::Component*>{
             &chainView, &layoutMenu, &sectionMenu, &drawer, &library, &presets, &newRig, &load, &save, &ab })
        c->setEnabled(! busy);
    undo.setEnabled(! busy && ! past.empty());
    redo.setEnabled(! busy && ! future.empty());
    jam.setEnabled(!busy);
    if (jam.isVisible()) jam.refresh();
    const auto& plan = graph.routing();
    layoutMenu.setSelectedId(plan.layout, juce::dontSendNotification);
    sectionMenu.clear(juce::dontSendNotification);
    for (const auto& s : plan.sections)
        sectionMenu.addItem(s.name + "  (" + juce::String(int(s.size)) + ")", sectionMenu.getNumItems() + 1);
    sectionMenu.setSelectedId(1, juce::dontSendNotification);
    if (!busy && !jam.isVisible() && !tuner.isVisible()) refreshChecks();
    capacity.setText(juce::String(int(plan.count)) + " / 64 SLOTS", juce::dontSendNotification);
    resized();
    repaint();
    select(chainView.selected);
}

void RigXAudioProcessorEditor::travel(bool forward)
{
    auto& source = forward ? future : past;
    auto& dest = forward ? past : future;
    if (source.empty())
        return;
    auto current = RigSerializer::snapshot(graph);
    if (source.back().hasProperty("editorTitle"))
    {
        if (auto r = RigSerializer::capture(graph,current); r.failed()) { message(r.getErrorMessage()); return; }
        storeDocument(current);
    }
    drawer.detach();
    auto result = RigSerializer::restore(source.back(), graph);
    if (result.wasOk())
    {
        if (source.back().hasProperty("editorTitle"))
        {
            currentFile = juce::File(source.back()["editorFile"].toString());
            baseline = source.back()["editorBaseline"].toString();
            presets.setText(source.back()["editorTitle"].toString(),juce::dontSendNotification);
            activeTitle=presets.getText();
            ab.setButtonText(graph.midiLearn.sideB ? "Snap B" : "Snap A");
        }
        dest.push_back(current);
        source.pop_back();
        engine.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    }
    finish(result);
}

juce::Result RigXAudioProcessorEditor::loadPreset(const juce::File& file)
{
    juce::var before;
    if (auto r=RigSerializer::capture(graph,before); r.failed()) return r;
    storeDocument(before);
    drawer.detach();
    auto data=juce::JSON::parse(file);
    rigx::AssetCatalog(library.folder).resolveReferences(data,file);
    if(auto* o=data.getDynamicObject()) {
        if(globalMap.getToggleState()) o->setProperty("midi",graph.midiLearn.snapshot());
        if(!data.hasProperty("sideB")) o->setProperty("sideB",false);
    }
    auto result = RigSerializer::restore(data,graph);
    ab.setButtonText(graph.midiLearn.sideB?"Snap B":"Snap A");
    if (result.wasOk())
    {
        remember(before);
        presets.setText(file.getFileNameWithoutExtension(), juce::dontSendNotification);
        markClean(file);
        message("Loaded " + file.getFileName());
    }
    finish(result);
    return result;
}

void RigXAudioProcessorEditor::changeInput(int mode)
{
    if (busy || mode<0 || mode>2 || graph.inputMode.load()==mode) return;
    remember(RigSerializer::snapshot(graph));
    graph.inputMode=mode;
    message(rigx::templates::names[mode]);
}

void RigXAudioProcessorEditor::newRigMenu()
{
    juce::PopupMenu menu, inputs;
    namespace t = rigx::templates;
    menu.addSectionHeader("New rig / Serial");
    menu.addItem(1+t::empty, t::names[t::empty]);
    for (int i=0; i<3; ++i)
    {
        menu.addItem(i+1,t::names[i]);
        inputs.addItem(i+101,t::names[i],true,graph.inputMode.load()==i);
    }
    menu.addSectionHeader("Routing templates");
    for (int i=t::wide; i<=t::timber; ++i)
    {
        if (i==t::wide || i==t::centre || i==t::twin)
        {
            juce::PopupMenu amps;
            amps.addItem(i+1,"Empty amp paths");
            amps.addItem(i+51,"Choose two NAM captures...");
            menu.addSubMenu(t::names[i],amps);
        }
        else menu.addItem(i+1,t::names[i]);
    }
    menu.addSeparator();
    menu.addSubMenu("Change input only", inputs);
    juce::Component::SafePointer<RigXAudioProcessorEditor> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&newRig),
        [safe](int id)
        {
            if (!safe || !id || !safe->newRig.isEnabled()) return;
            if (id >= 101)
            {
                safe->changeInput(id-101);
                return;
            }
            if (id>50 || id==1+t::acoustic || id==1+t::timber) safe->pickPair(id>50 ? id-51 : id-1);
            else safe->confirmReplace([safe,id] { if (safe) safe->createRig(id-1); });
        });
}

void RigXAudioProcessorEditor::pickPair(int kind, juce::File first)
{
    const bool ir = kind==rigx::templates::acoustic || kind==rigx::templates::timber;
    const bool second = first!=juce::File();
    picker=std::make_unique<juce::FileChooser>(juce::String(ir?"Choose WAV impulse ":"Choose NAM amp ")+(second?"B":"A"),
        second?first.getParentDirectory():library.folder,ir?"*.wav":"*.nam");
    juce::Component::SafePointer<RigXAudioProcessorEditor> safe(this);
    picker->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe,kind,first,second](const auto& chooser)
        {
            const auto file=chooser.getResult();
            if (!safe || !file.existsAsFile()) return;
            juce::MessageManager::callAsync([safe,kind,first,second,file]
            {
                if (!safe || !safe->newRig.isEnabled()) return;
                if (!second) safe->pickPair(kind,file);
                else safe->confirmReplace([safe,kind,first,file] { if (safe) safe->createRig(kind,first,file); });
            });
        });
}

void RigXAudioProcessorEditor::confirmReplace(std::function<void()> action)
{
    juce::String warning;
    if (fingerprint()!=baseline) warning="You have unsaved changes. Cancel to save your rig first. ";
    for (auto& channel:graph.looper.channels)
        if (channel.state.load()!=rigx::PreAmpLooper::State::Empty)
        {
            warning+="Recorded loops may be lost. Undo cannot restore audio.";
            break;
        }
    if (warning.isEmpty()) { action(); return; }
    juce::Component::SafePointer<RigXAudioProcessorEditor> safe(this);
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon,
        "Replace current rig?",warning,"Continue","Cancel",this,
        juce::ModalCallbackFunction::create([safe,action](int ok)
        {
            if (ok && safe && safe->newRig.isEnabled()) action();
        }));
}

void RigXAudioProcessorEditor::createRig(int mode, juce::File a, juce::File b)
{
    juce::var before;
    if (auto r = RigSerializer::capture(graph,before); r.failed()) { message(r.getErrorMessage()); return; }
    storeDocument(before);
    juce::var data;
    if (auto r=rigx::templates::make(mode,graph.inputMode.load(),data,a,b); r.failed())
        return message(r.getErrorMessage());
    auto& root = *data.getDynamicObject();
    root.setProperty("sideB",false);
    root.setProperty("masterCeiling",graph.masterEnabled());
    if (globalMap.getToggleState()) root.setProperty("midi",graph.midiLearn.snapshot());
    drawer.detach();
    auto result = RigSerializer::restore(data,graph);
    if (result.wasOk())
    {
        graph.jam.playing = false;
        remember(before);
        chainView.selected = 0;
        showJam(false);
        ab.setButtonText("Snap A");
        presets.setText(mode>=rigx::templates::wide ? rigx::templates::names[mode] : "Untitled",juce::dontSendNotification);
        markClean({});
        if (mode>=rigx::templates::wide)
        {
            baseline.clear();
            save.setButtonText("Save *");
        }
        message(juce::String("New rig / ")+rigx::templates::names[mode]);
    }
    finish(result);
}

juce::String RigXAudioProcessorEditor::fingerprint()
{
    auto state=RigSerializer::snapshot(graph);
    state.getDynamicObject()->setProperty("sideB",graph.midiLearn.sideB);
    state.getDynamicObject()->setProperty("alternate",graph.midiLearn.alternate);
    return juce::String::toHexString(juce::JSON::toString(state,true).hashCode64());
}

void RigXAudioProcessorEditor::storeDocument(juce::var& state)
{
    auto& o=*state.getDynamicObject();
    o.setProperty("editorTitle",presets.getText());
    o.setProperty("editorFile",currentFile.getFullPathName());
    o.setProperty("editorBaseline",baseline);
}

void RigXAudioProcessorEditor::markClean(juce::File file)
{
    activeTitle=presets.getText();
    currentFile=file;
    baseline=fingerprint();
    save.setButtonText("Save");
}

void RigXAudioProcessorEditor::saveMenu()
{
    juce::PopupMenu menu;
    const bool writable=currentFile.existsAsFile() && currentFile.hasWriteAccess()
        && !currentFile.isAChildOf(rigx::rigAssets().getChildFile("starter_pack/Factory"));
    menu.addItem(1,writable ? "Save "+currentFile.getFileName() : juce::String("Save..."));
    menu.addItem(2,"Save As...");
    juce::Component::SafePointer<RigXAudioProcessorEditor> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&save),
        [safe,writable](int id)
        {
            if (!safe || !id || safe->busy) return;
            if (id==1 && writable) safe->saveTo(safe->currentFile);
            else safe->chooseFile(true);
        });
}

void RigXAudioProcessorEditor::saveTo(juce::File file)
{
    if (file.isAChildOf(rigx::rigAssets().getChildFile("starter_pack/Factory")))
        return message("Choose a personal folder for your copy of this factory rig.");
    if (auto result=RigSerializer::save(file,graph); result.failed()) return message(result.getErrorMessage());
    library.refresh();
    presets.setText(file.getFileNameWithoutExtension(),juce::dontSendNotification);
    markClean(file);
    message("Saved "+file.getFullPathName());
}

void RigXAudioProcessorEditor::chooseFile(bool writing)
{
    using F = juce::FileBrowserComponent;
    auto start = library.folder;
    if (writing && start.isAChildOf(rigx::rigAssets()))
        start = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("RigX");
    if (writing && ! start.isDirectory())
    {
        if (auto r = start.createDirectory(); r.failed())
            return message(r.getErrorMessage());
    }
    picker = std::make_unique<juce::FileChooser>(writing ? "Save rig as" : "Load rig", start, "*.rigx");
    picker->launchAsync(F::canSelectFiles | (writing ? F::saveMode | F::warnAboutOverwriting : F::openMode),
        [this, writing](const auto& chooser)
        {
            auto file = chooser.getResult();
            if (file == juce::File())
                return;
            if (! writing)
            {
                confirmReplace([this,file]{ loadPreset(file); });
                return;
            }
            const auto target=file.withFileExtension("rigx");
            if (target!=file && target.existsAsFile())
            {
                juce::Component::SafePointer<RigXAudioProcessorEditor> safe(this);
                juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon,
                    "Replace rig?",target.getFullPathName(),"Replace","Cancel",this,
                    juce::ModalCallbackFunction::create([safe,target](int ok)
                    {
                        if (ok && safe && !safe->busy) safe->saveTo(target);
                    }));
                return;
            }
            saveTo(target);
        });
}

void RigXAudioProcessorEditor::insert(int row, std::size_t i)
{
    if (row < 0 || std::size_t(row) >= library.items.size())
        return;
    auto item = library.items[std::size_t(row)];
    if (item.tag == "Rigs")
    {
        confirmReplace([this,file=item.file]{ loadPreset(file); });
        return;
    }
    if (! graph.getSlot(i))
        return message("Select an effect slot or drag the block onto one.");
    if (item.type==BuiltInType::namPedal || item.type==BuiltInType::irReverb)
        return drawer.loadAsset(i,item.type,{});
    if (item.file == juce::File() && item.plugin.pluginFormatName.isEmpty() && item.type == BuiltInType::empty)
    {
        const auto pattern = item.tag == "IR" ? "*.wav" : item.tag == "NAM" ? "*.nam" : "*.aidax;*.json";
        picker = std::make_unique<juce::FileChooser>(item.name, library.folder, pattern);
        picker->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this, item, i](const juce::FileChooser& chooser) mutable
            {
                item.file = chooser.getResult();
                if (item.file.existsAsFile())
                    insertItem(item, i);
            });
        return;
    }
    insertItem(item, i);
}

void RigXAudioProcessorEditor::insertItem(const PresetBrowser::Item& item, std::size_t i)
{
    auto before = RigSerializer::snapshot(graph);
    drawer.detach();
    chainView.selected = i;
    auto result = juce::Result::ok();
    if (item.plugin.pluginFormatName.isNotEmpty())
        result = graph.insertPlugin(i, item.plugin);
    else if (item.tag == "IR")
    {
        const auto& slot = *graph.getSlot(i);
        const auto first = slot.type == BuiltInType::dualIR ? slot.fileA : item.file;
        result = graph.selectBuiltIn(i, BuiltInType::dualIR, first, item.file);
        message("IR A: " + first.getFileName() + "    IR B: " + item.file.getFileName()
                + "    Drop another IR to replace B.");
    }
    else
        result = graph.selectBuiltIn(i, item.tag == "NAM" ? BuiltInType::nam
                                        : item.tag == "AIDA-X" ? BuiltInType::aidax : item.type, item.file);
    if (result.wasOk())
        remember(before);
    finish(result);
}

void RigXAudioProcessorEditor::updateSettings()
{
    auto& studio=*settingsPanel;
#ifdef JucePlugin_Name
    auto* holder=juce::StandalonePluginHolder::getInstance();
    studio.standalone=holder!=nullptr;
    if (!setupChecked && holder && isShowing() && !busy)
    {
        setupChecked=true;
        if (holder->settings != nullptr && !holder->settings->getBoolValue("rigxSetupSeen"))
            studio.open(true);
    }
#endif
    if (!studio.isVisible()) return;
    studio.devices.setEnabled(!busy);
    studio.input.setEnabled(!busy);
    studio.scan.setEnabled(!busy);
    studio.paths.setEnabled(!busy);
    studio.input.setSelectedItemIndex(graph.inputMode.load(),juce::dontSendNotification);
    const float oldLeft=studio.left,oldRight=studio.right;
    const bool wasMuted=studio.muted;
    const auto oldDevice=studio.deviceName,oldRate=studio.rate,oldFolder=studio.location;
    studio.left=meters.inputPeak(0);
    studio.right=meters.inputPeak(1);
    studio.muted=graph.midiLearn.muted.load();
    studio.omni.setToggleState(omni.getToggleState(),juce::dontSendNotification);
    studio.mapping.setToggleState(globalMap.getToggleState(),juce::dontSendNotification);
    studio.location=library.folder==juce::File() ? "No folder selected" : library.folder.getFullPathName();
    studio.deviceName="DAW audio";
    double hz=engine.getSampleRate();
    int samples=engine.getBlockSize();
#ifdef JucePlugin_Name
    if (holder)
    {
        studio.muted |= bool(holder->getMuteInputValue().getValue());
        studio.deviceName="No device selected";
        hz=0;
        if (auto* device=holder->deviceManager.getCurrentAudioDevice())
        {
            studio.deviceName=device->getName();
            hz=device->getCurrentSampleRate();
            samples=device->getCurrentBufferSizeSamples();
        }
    }
#endif
    studio.rate=hz>0 ? juce::String(hz,0)+" Hz    /    "+juce::String(samples)+" samples" : juce::String("Audio inactive");
    studio.refreshDisplay(oldLeft!=studio.left || oldRight!=studio.right || wasMuted!=studio.muted,
                          oldRate!=studio.rate || oldDevice!=studio.deviceName,oldFolder!=studio.location);
}

void RigXAudioProcessorEditor::refreshChecks(bool advance)
{
    auto checks=ui::chainChecks(graph.routing(),graph.getSlots());
    if (checks!=chainView.checks)
    {
        chainView.checks=std::move(checks);
        chainView.describeSlot();
        checkIndex=0;
        chainView.repaint();
    }
    else if (!advance) return;
    auto count=chainView.checks.size();
    if (count && advance) checkIndex=(checkIndex+1)%count;
    chainNotice.setVisible(count>0);
    showCheck.setVisible(count>0);
    nextCheck.setVisible(count>1);
    if (count)
    {
        const auto& current=chainView.checks[checkIndex];
        chainNotice.setText(current.message,juce::dontSendNotification);
        chainNotice.setTooltip(current.message);
        chainNotice.setColour(juce::Label::textColourId,current.missing?alert:gold);
        showCheck.setButtonText("Show "+juce::String(int(current.slot+1)).paddedLeft('0',2));
        nextCheck.setButtonText("Next "+juce::String(int(checkIndex+1))+"/"+juce::String(int(count)));
    }
    resized();
}

void RigXAudioProcessorEditor::timerCallback()
{
    midiTick();
    // Explicit edits refresh immediately. Poll for external changes at 4 Hz.
    if (!busy && checkTicks%6==0 && !jam.isVisible() && !tuner.isVisible()) refreshChecks();
    if (!busy && ++checkTicks>=24)
    {
        checkTicks=0;
        save.setButtonText(fingerprint()==baseline ? "Save" : "Save *");
    }
    late = engine.lateBlock.exchange(false) ? 48 : std::max(0,late-1);
    masterLimit.setEnabled(!busy);
    masterLimit.setToggleState(graph.masterEnabled(),juce::dontSendNotification);
    masterLimit.setButtonText(graph.masterEnabled()?"Limit   GR "+juce::String(graph.masterReduction(),1)+" dB":juce::String("Master limit off"));
    meters.update(engine,late!=0);
    updateSettings();
    chainView.refresh();
    if (busy)
    {
        auto result = juce::Result::ok();
        for (std::size_t i = 0; i < pending.size(); ++i)
            if (pending[i])
            {
                auto r = graph.modelLoadResult(i);
                if (! r)
                    return;
                if (r->failed())
                    result = *r;
            }
        if (result.wasOk())
            message("Captures ready.");
        finish(result);
    }
    if (tuner.isVisible()) tuner.tick();
    else if (jam.isVisible()) jam.tick();
    else drawer.sync();
}

void RigXAudioProcessorEditor::paint(juce::Graphics& g)
{
    using namespace ui::studio;
    g.fillAll(well);
    auto r = getLocalBounds();
    const auto top = r.removeFromTop(ui::toolbar), foot = r.removeFromBottom(statusHeight);
    if (library.isVisible()) r.removeFromRight(libraryWidth);
    const auto routing = r.removeFromTop(ui::strip);
    g.setGradientFill(juce::ColourGradient(rail, 0, 0, deck, 0, float(ui::toolbar), false));
    g.fillRect(top);
    g.setColour(deck);
    g.fillRect(foot);
    g.setColour(bevel);
    g.fillRect(0, top.getBottom()-1, getWidth(), 1);
    g.fillRect(0, foot.getY(), getWidth(), 1);
    g.fillRect(rigTab.getX()-6, 13, 1, ui::toolbar-26);
    g.fillRect(inputMute.getX()-5, foot.getY()+6, 1, statusHeight-12);
    if (rigTab.getToggleState())
    {
        g.setColour(deck);
        g.fillRect(routing);
        g.setColour(bevel);
        g.fillRect(0, routing.getBottom()-1, routing.getWidth(), 1);
        g.setColour(label);
        g.setFont(ui::caps(10.5f));
        g.drawText("SIGNAL CHAIN", routing.withTrimmedLeft(ui::margin), juce::Justification::centredLeft);
    }
    const auto recess = meters.getBounds().expanded(5, 0).toFloat();
    g.setColour(well);
    g.fillRoundedRectangle(recess, 5);
    g.setColour(bevel);
    g.drawRoundedRectangle(recess, 5, 1);
    const auto mark = juce::Rectangle<float>(float(ui::margin), 16, 22, 22);
    const auto arms = mark.reduced(6.5f);
    juce::Path cross;
    cross.startNewSubPath(arms.getTopLeft());
    cross.lineTo(arms.getBottomRight());
    cross.startNewSubPath(arms.getTopRight());
    cross.lineTo(arms.getBottomLeft());
    g.setColour(champagne);
    g.fillRoundedRectangle(mark, 5);
    g.setColour(base);
    g.strokePath(cross, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::AttributedString brand;
    brand.setJustification(juce::Justification::centredLeft);
    brand.append("RIG", ui::font(17, true, 0.12f), text);
    brand.append("X", ui::font(17, true, 0.12f), champagne);
    brand.draw(g, juce::Rectangle<float>(46, 0, 64, float(ui::toolbar)));

    g.setColour(busy ? gold : live);
    g.fillEllipse(juce::Rectangle<float>(6, 6).withCentre({ float(ui::margin) + 3, float(foot.getCentreY()) + 0.5f }));

}

void RigXAudioProcessorEditor::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop(ui::toolbar).reduced(ui::margin, 10);
    const auto place = [](juce::Rectangle<int>& row, std::initializer_list<juce::Component*> group, int width)
    {
        // Joined buttons share a border.
        int n = 0;
        for (auto* c : group)
            c->setBounds(row.removeFromLeft(width).withTrimmedLeft(n++ ? -1 : 0));
        row.removeFromLeft(8);
    };
    const bool compact = getWidth() < 1180;
    bar.removeFromLeft(94);
    auto tabs = bar.expanded(0, 6);
    rigTab.setBounds(tabs.removeFromLeft(compact ? 46 : 56));
    jamTab.setBounds(tabs.removeFromLeft(compact ? 46 : 56));
    tunerTab.setBounds(tabs.removeFromLeft(compact ? 62 : 74));
    bar.setLeft(tunerTab.getRight() + 12);

    // Reserve a readable preset field and let the meters stack at laptop widths.
    const int fileWidth = compact ? 49 : 60, historyWidth = compact ? 45 : 54;
    const int actions = fileWidth*3 + historyWidth*2 + 76 + 4*8;
    const int flexible = bar.getWidth() - actions - 10;
    const int field = juce::jlimit(180, 420, flexible * 45 / 100);
    presets.setBounds(bar.removeFromLeft(field));
    bar.removeFromLeft(8);
    place(bar, { &newRig, &load, &save }, fileWidth);
    place(bar, { &undo, &redo }, historyWidth);
    place(bar, { &ab }, 76);
    meters.setBounds(bar.withTrimmedLeft(10).withY(4).withHeight(46));

    auto footer=r.removeFromBottom(statusHeight).withTrimmedLeft(ui::margin + 10).withTrimmedRight(ui::margin);
    masterLimit.setBounds(footer.removeFromRight(154).reduced(0,2));
    midiLayer.setBounds(getLocalBounds());
    inputMute.setBounds(footer.removeFromRight(96).reduced(2,2));
    footer.removeFromRight(10);
    globalMap.setBounds(footer.removeFromRight(94).reduced(2,2));
    omni.setBounds(footer.removeFromRight(60).reduced(2,2));
    learn.setBounds(footer.removeFromRight(108).reduced(2,2));
    footer.removeFromRight(18); // Reserve the MIDI activity lamp.
    settingsButton.setBounds(footer.removeFromRight(96).reduced(2,2));
    // Scale only the two overlays. Leave the host's editor transform intact.
    const float scale=juce::jlimit(1.f,1.75f,std::min(getWidth()/1280.f,getHeight()/720.f));
    for (juce::Component* overlay:std::initializer_list<juce::Component*>{settingsPanel.get(),rigBrowser.get()})
        if (overlay)
        {
            overlay->setTransform(juce::AffineTransform::scale(scale));
            overlay->setBounds(0,0,int(std::ceil(getWidth()/scale)),int(std::ceil(getHeight()/scale)));
        }
    status.setBounds(footer.withTrimmedRight(12));
    tuner.setBounds(r);
    jam.setBounds(r);
    if (library.isVisible())
        library.setBounds(r.removeFromRight(libraryWidth));
    auto routing = r.removeFromTop(ui::strip).reduced(ui::margin, 7);
    browse.setBounds(routing.removeFromRight(88));
    routing.removeFromLeft(104);
    layoutMenu.setBounds(routing.removeFromLeft(getWidth() < 1100 ? 150 : 168));
    routing.removeFromLeft(8);
    sectionMenu.setBounds(routing.removeFromLeft(getWidth() < 1100 ? 128 : 148));
    routing.removeFromLeft(8);
    place(routing, { &removeSlot, &addSlot }, 62);
    capacity.setBounds(routing.removeFromLeft(110));
    if (chainNotice.isVisible())
    {
        auto strip=r.removeFromTop(30).reduced(10,2);
        if (nextCheck.isVisible()) nextCheck.setBounds(strip.removeFromRight(90).withTrimmedLeft(4));
        showCheck.setBounds(strip.removeFromRight(82).withTrimmedLeft(4));
        chainNotice.setBounds(strip);
    }

    // Room for every chain row plus a horizontal scrollbar before the inspector takes the rest.
    const int chain = graph.routing().rows * 118 + 24 + chainScroll.getScrollBarThickness();
    const auto* selected = graph.getSlot(chainView.selected);
    const int minimum = selected && selected->type == BuiltInType::looper ? 282 :
                        selected && selected->type == BuiltInType::nam ? 266 : 200;
    constexpr int grip = 9;
    const int available = r.getHeight() - grip;
    const int maximum = std::max(minimum, available - 142 - chainScroll.getScrollBarThickness());
    const int preferred = selected && selected->type == BuiltInType::ember ? 586 :
                          selected && selected->type == BuiltInType::sculpt ? 398 : 320;
    const int requested = divider.preferred < 0 ? std::min(preferred, available - chain) : divider.preferred;
    drawer.setBounds(r.removeFromBottom(juce::jlimit(minimum, maximum, requested)));
    divider.setBounds(r.removeFromBottom(grip));
    chainScroll.setBounds(r);
    chainView.fit(chainScroll);
}
