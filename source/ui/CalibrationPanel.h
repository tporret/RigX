#pragma once
#include "../core/GraphEngine.h"

class CalibrationPanel final : public juce::Component {
public:
    explicit CalibrationPanel(rigx::GraphEngine&);
    void attach(size_t slot);
    void detach();
    void sync();
    void resized() override;
    void paint(juce::Graphics&) override;
    std::function<void()> beforeEdit;
private:
    void updateResult();
    struct Entry { juce::String id,name; float dbu; };
    std::vector<Entry> choices;
    rigx::GraphEngine& graph;
    size_t index=0;
    juce::ComboBox profile;
    juce::TextButton check{"Check 10 s"};
    juce::Label info,peak,outputPeak;
    float heldPeak=0;
    bool measuring=false,finished=false;
    float progress=0;
};
