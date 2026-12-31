#pragma once

#include <array>
#include "ForgeNotice.h"
#include "../core/GraphEngine.h"
#include <juce_gui_basics/juce_gui_basics.h>

class SignalChainView final : public juce::Component, public juce::DragAndDropTarget,
                              public juce::TooltipClient, private juce::Timer
{
public:
    explicit SignalChainView(rigx::GraphEngine&);
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override;
    void focusLost(FocusChangeType) override { repaint(); }
    void describeSlot();
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragMove(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;
    juce::String getTooltip() override;
    std::function<void()> searchLibrary;
    std::function<void(std::size_t)> select, bypass;
    std::function<void(int, std::size_t)> drop;
    std::vector<ui::ChainCheck> checks;
    std::size_t selected = 0;
    juce::String title(std::size_t) const;
    void highlight(std::size_t);
    void fit(juce::Viewport&);
    void reveal(juce::Viewport&, std::size_t) const;
    // Brings the cards in line with the graph, easing the change when motion is allowed.
    void refresh();
    int midiFooter(juce::Point<int>,juce::Rectangle<int>&) const;

private:
    void timerCallback() override;
    bool step(bool snap);
    juce::Colour tint(std::size_t) const;
    rigx::GraphEngine& graph;
    std::array<juce::TextButton, 4> buttons;
    int hit(juce::Point<int>) const;
    std::array<juce::Rectangle<int>, rigx::RoutingPlan::output + 1> cards;
    struct Glow { float power = 0, focus = 0, pulse = 0; };
    std::array<Glow, rigx::RoutingPlan::limit> glow {};
    std::array<juce::String, rigx::RoutingPlan::limit> shown;
    float sweep = 1;
    int dragging = -1, target = -1, hover = -1, lifted = -1;
    bool hoverFoot = false, primed = false;
};
