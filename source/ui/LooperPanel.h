#pragma once
#include "CustomLookAndFeel.h"
#include "PrecisionSlider.h"

class LooperPanel final : public juce::Component
{
public:
    using Engine = rigx::PreAmpLooper;
    LooperPanel(Engine&, std::function<void()>);
    void resized() override;
    void paint(juce::Graphics&) override;
    void sync();
private:
    struct Strip
    {
        PrecisionSlider level;
        juce::TextButton record{"Rec"}, play{"Play"}, dub{"Dub"}, mute{"Mute"}, solo{"Solo"},
                         undo{"Undo"}, redo{"Redo"}, clear{"Clear"};
    };
    std::array<Strip,4> strips;
    std::array<juce::Rectangle<int>,5> cells;
    PrecisionSlider dry, mix;
    juce::ComboBox bars, mode;
    juce::TextButton quantize{"Bar snap"}, clearAll{"Clear all"};
    Engine& loop;
    std::function<void()> remember;
    void level(PrecisionSlider&, std::atomic<float>&, juce::String);
    void toggle(juce::TextButton&, std::atomic<bool>&);
};
