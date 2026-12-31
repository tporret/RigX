#pragma once

#include "../core/RigSerializer.h"
class LooperPanel;
class CalibrationPanel;

class BlockFaceplateView final : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    explicit BlockFaceplateView(rigx::GraphEngine&);
    ~BlockFaceplateView() override;
    void showSlot(std::size_t, const juce::String&);
    void resized() override;
    void sync();
    void detach();
    juce::TextButton findBlock { "Search library" };
    std::function<void()> beforeEdit, clearSlot, toggleBypass;
    std::function<void(juce::String)> error;
    std::function<void(size_t,rigx::BuiltInType,juce::File)> loadAsset;
private:
    struct Tools;
    std::unique_ptr<Tools> tools;
    struct Dial;
    struct Group;
    struct Strip;
    struct NativeWindow;
    void closeNative();
    std::unique_ptr<NativeWindow> window;
    rigx::GraphEngine& graph;
    std::size_t index = 0;
    rigx::HostedEffect* bound = nullptr;
    juce::String badge, title, category, lane, shown;
    juce::Colour accent, swatch;
    rigx::BuiltInType panelType=rigx::BuiltInType::empty;
    std::unique_ptr<Strip> strip;
    std::unique_ptr<LooperPanel> loopPanel;
    std::unique_ptr<CalibrationPanel> calibration;
    juce::Viewport viewport;
    juce::ComboBox captures;
    juce::TextButton previous{"<"},next{">"},browse{"Browse"};
    juce::Array<juce::File> files;
    juce::TextButton power { "Bypass" }, native { "Open Native UI" }, clear { "Remove" };
    std::vector<std::unique_ptr<Dial>> controls;
    std::vector<Group> groups;
};
