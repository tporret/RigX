#pragma once

#include "../PluginProcessor.h"
#include "SignalChainView.h"
#include "BlockFaceplateView.h"
#include "PresetBrowser.h"
#include "CustomLookAndFeel.h"
#include "JamPanel.h"
#include "TunerPanel.h"
#include "StereoMeters.h"

class RigXAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                      public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit RigXAudioProcessorEditor(RigXAudioProcessor&);
    ~RigXAudioProcessorEditor() override;
    void createRig(int mode, juce::File a = {}, juce::File b = {});
    juce::Result loadPreset(const juce::File&);
    void beginHostRecall() { drawer.detach(); }
    void endHostRecall(juce::Result);
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void showJam(bool,bool tune=false);
    void select(std::size_t);
    void changeRouting(int delta);
    void insert(int, std::size_t);
    void insertItem(const PresetBrowser::Item&, std::size_t);
    void remember(juce::var);
    void travel(bool);
    void chooseFile(bool);
    void newRigMenu();
    void pickPair(int kind, juce::File first = {});
    void confirmReplace(std::function<void()>);
    void saveMenu();
    void saveTo(juce::File);
    void markClean(juce::File);
    void storeDocument(juce::var&);
    juce::String fingerprint();
    juce::File currentFile;
    juce::String baseline, activeTitle;
    int checkTicks = 0;
    void finish(juce::Result);
    void message(juce::String);
    RigXAudioProcessor& engine;
    rigx::GraphEngine& graph;
    CustomLookAndFeel style;
    SignalChainView chainView;
    juce::Viewport chainScroll;
    struct PanelDivider final : juce::Component, juce::SettableTooltipClient
    {
        std::function<void(int)> adjust;
        int preferred = -1, startHeight = 0, startY = 0;
        void focusGained(FocusChangeType) override { repaint(); }
        void focusLost(FocusChangeType) override { repaint(); }
        bool keyPressed(const juce::KeyPress& key) override
        {
            if (key==juce::KeyPress::homeKey) adjust(-1);
            else if (key==juce::KeyPress::upKey || key==juce::KeyPress::downKey)
                adjust(std::max(0,getParentComponent()->getHeight()-32-getBottom()+
                                (key==juce::KeyPress::upKey?24:-24)));
            else return false;
            return true;
        }
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;
        void mouseEnter(const juce::MouseEvent&) override { repaint(); }
        void mouseExit(const juce::MouseEvent&) override { repaint(); }
        void mouseUp(const juce::MouseEvent&) override { repaint(); }
        void paint(juce::Graphics&) override;
    } divider;
    juce::ComboBox layoutMenu, sectionMenu;
    juce::TextButton addSlot { "+ Slot" }, removeSlot { "- Slot" };
    juce::Label capacity;
    BlockFaceplateView drawer;
    PresetBrowser library;
    JamPanel jam;
    TunerPanel tuner;
    juce::TextButton tunerTab{"Tuner"};
    juce::TextButton masterLimit{"Master limit off"};
    juce::TextButton rigTab{"Rig"},jamTab{"Jam"};
    struct PresetSelector final : juce::ComboBox
    {
        std::function<void()> browseRigs;
        void showPopup() override
        {
            hidePopup();
            if (isEnabled() && browseRigs) browseRigs();
        }
    } presets;
    std::unique_ptr<class RigBrowser> rigBrowser;
    juce::TextButton newRig { "+ New" };
    juce::TextButton load { "Load" }, save { "Save" }, undo { "Undo" }, redo { "Redo" },
                     ab { "Snap A" }, browse { "Library" };
    juce::Label status, chainNotice;
    juce::TextButton showCheck{"Show slot"},nextCheck{"Next"};
    size_t checkIndex=0;
    void refreshChecks(bool advance=false);
    std::unique_ptr<juce::FileChooser> picker;
    std::vector<juce::var> past, future;
    struct MidiLayer final : juce::Component
    {
        explicit MidiLayer(RigXAudioProcessorEditor& e):editor(e){}
        bool hitTest(int,int) override;
        void mouseDown(const juce::MouseEvent&) override;
        void paint(juce::Graphics&) override;
        juce::String target(juce::Point<int>,juce::Rectangle<int>&);
        RigXAudioProcessorEditor& editor;
        juce::Rectangle<int> highlight;
    } midiLayer{*this};
    juce::TextButton learn{"MIDI Learn"}, inputMute{"Input mute"}, omni{"Omni"}, globalMap{"Global map"};
    juce::String waiting;
    int led=0;
    void arm(juce::String,juce::Rectangle<int> = {});
    void midiMenu(juce::String,juce::Rectangle<int>);
    void midiTick();
    std::array<bool, rigx::GraphEngine::slotCount> pending {};
    StereoMeters meters;
    juce::TextButton settingsButton{"Settings"};
    std::unique_ptr<class StudioSettings> settingsPanel;
    bool setupChecked=false;
    void updateSettings();
    void changeInput(int mode);
    int late = 0;
    bool busy = false;
    juce::TooltipWindow tips { this, 700 };
};
