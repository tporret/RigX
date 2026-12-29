#pragma once
#include "CustomLookAndFeel.h"
#include "PrecisionSlider.h"
#include "JamChords.h"

class JamPanel final : public juce::Component, private juce::Timer
{
public:
    explicit JamPanel(rigx::GraphEngine&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void tick();
    std::function<void()> beforeEdit,insert;
private:
    using J=rigx::JamEngine;
    using Rect=juce::Rectangle<int>;
    struct Neck final : juce::Component
    {
        int key=0,scale=0,tuning=0,position=0;
        bool intervals=false;
        int root=0,mask=0;
        void paint(juce::Graphics&) override;
    } neck;
    struct Cards final : juce::Component
    {
        int key=0,song=0,voice=0,tuning=0,current=-1;
        bool minorKey=false;
        jamchords::Song chart{};
        struct Entry { int bar; jamchords::Token id; jamchords::Shape diagram; Rect bounds; };
        std::vector<Entry> entries;
        std::function<void(int)> select;
        void mouseDown(const juce::MouseEvent& e) override
        {
            for (int i=0;i<int(entries.size());++i)
                if (entries[i].bounds.contains(e.getPosition())) select(i);
        }
        void paint(juce::Graphics&) override;
    } cards;
    juce::TextButton scales{"SCALES"}, chords{"CHORDS"};
    juce::ComboBox progression,voicing;
    juce::TextButton targets{"Targets"},swap{"Insert after"},resetChart{"Reset"};
    std::array<juce::TextButton,4> options;
    std::array<jamchords::Token,4> choices{};
    int lastLive=-1;
    void focusCard(int);
    void editChart(int);
    double lastPhase=-1;
    int barIndex=0;
    struct Track
    {
        Rect box;
        juce::TextButton rec{"Rec"},play{"Play"},dub{"Dub"},mute{"M"},clear{"Clr"};
    };
    std::array<Track,4> tracks;
    rigx::GraphEngine& graph;
    J& jam;
    rigx::PreAmpLooper& loop;
    juce::ComboBox meter,key,scale,tuning,genre,position,syncMode;
    PrecisionSlider bpm,energy,fills,volume,room;
    juce::TextButton tap{"Tap"},play{"Play"},count{"Count-in"},expand{"Pattern +"},
                     labels{"Notes"},add{"Quick insert"},snap{"Bar snap"};
    std::array<juce::TextButton,64> pads;
    Rect header,drums,pattern,book,mirror,clock;
    bool expanded=false,active=false,installed=false,dragging=false;
    double lastTap=0,average=0;
    int lastStep=-1;
    void change(J::Setting,int);
    void mirrorState();
    void updateBar();
    void timerCallback() override { if (!isVisible()) updateBar(); }
};
