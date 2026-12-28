#pragma once
#include "CustomLookAndFeel.h"
#include "../core/Tuner.h"

class TunerPanel final : public juce::Component {
public:
    explicit TunerPanel(rigx::Tuner&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void tick();
private:
    rigx::Tuner& tuner;
    rigx::Tuner::Reading pitch;
    float needle=0;
    juce::ComboBox tuning,reference;
    juce::TextButton mute{"Mute output"}, automatic{"Auto"};
    std::array<juce::TextButton,6> strings;
    juce::Rectangle<int> plate,screen;
    void refresh();
    juce::String note(int midi) const;
};
