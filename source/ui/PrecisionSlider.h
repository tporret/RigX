#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdlib>
#include <optional>

// RigX controls share one drag gesture, including fine moves on linear faders.
class PrecisionSlider final : public juce::Slider {
public:
    std::function<void()> resetValue, enterNumber;
    std::function<void(double)> directEdit;
    double initial=0;
    PrecisionSlider() {
        setWantsKeyboardFocus(true);
        setMouseClickGrabsKeyboardFocus(false);
        setHelpText("Arrows adjust. Enter edits the value. Control Home restores the default.");
        addChildComponent(number);
        number.setJustification(juce::Justification::centred);
        number.setInputRestrictions(16,"0123456789+.-");
        number.onEscapeKey=[this]{ number.setVisible(false); };
        number.onFocusLost=[this]{ if(number.isVisible()) commit(); };
        number.onReturnKey=[this]{ commit(); };
    }
    ~PrecisionSlider() override { number.onFocusLost=nullptr; }
    void mouseDown(const juce::MouseEvent& e) override {
        if(e.mods.isCtrlDown() && e.mods.isLeftButtonDown()) {
            if(resetValue) resetValue(); else apply(initial);
            return;
        }
        if(e.getNumberOfClicks()>1) return;
        fine=e.mods.isShiftDown();
        active=true;
        if(fine) {
            start=getValue();
            if(onDragStart) onDragStart();
        } else juce::Slider::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if(!active) return;
        if(!fine) { juce::Slider::mouseDrag(e); return; }
        const auto delta=e.getDistanceFromDragStartX()-e.getDistanceFromDragStartY();
        setValue(start+delta*(getMaximum()-getMinimum())/1600.,juce::sendNotificationSync);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if(!active) return;
        if(fine) { if(onDragEnd) onDragEnd(); }
        else juce::Slider::mouseUp(e);
        active=false;
    }
    void focusGained(FocusChangeType cause) override {
        juce::Slider::focusGained(cause);
        repaint();
        if (auto* view=findParentComponentOfClass<juce::Viewport>())
        {
            auto area=view->getLocalArea(this,getLocalBounds()).expanded(6,20);
            auto offset=view->getViewPosition();
            if (area.getX()<0) offset.x+=area.getX();
            else if (area.getRight()>view->getViewWidth()) offset.x+=area.getRight()-view->getViewWidth();
            if (area.getY()<0) offset.y+=area.getY();
            else if (area.getBottom()>view->getViewHeight()) offset.y+=area.getBottom()-view->getViewHeight();
            view->setViewPosition(offset);
        }
    }
    void focusLost(FocusChangeType cause) override { juce::Slider::focusLost(cause); repaint(); }
    bool keyPressed(const juce::KeyPress& key) override {
        if (!isEnabled() || active || number.isVisible()) return false;
        if (key==juce::KeyPress::returnKey) { beginEntry(); return true; }
        if (key.getKeyCode()==juce::KeyPress::homeKey && key.getModifiers().isCtrlDown()) {
            if (resetValue) resetValue(); else apply(initial);
            return true;
        }
        return juce::Slider::keyPressed(key);
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if(e.mods.isCtrlDown()) return;
        beginEntry();
    }
    void beginEntry() {
        if(enterNumber) { enterNumber(); return; }
        if(getTextBoxPosition()!=NoTextBox) { showTextBox(); return; }
        number.setBounds(getLocalBounds().withSizeKeepingCentre(getWidth(),24));
        number.setText(juce::String(getValue(),3),false);
        number.setVisible(true);
        number.toFront(true);
        number.grabKeyboardFocus();
        number.selectAll();
    }
    static std::optional<float> parse(const juce::String& text) {
        auto input=text.trim();
        const char* utf=input.toRawUTF8();
        char* end=nullptr;
        const float x=std::strtof(utf,&end);
        if(end==utf || *end || !std::isfinite(x)) return {};
        return x;
    }
private:
    juce::TextEditor number;
    bool active=false, fine=false;
    double start=0;
    void apply(double x) {
        if(directEdit) directEdit(x); else setValue(x,juce::sendNotificationSync);
    }
    void commit() {
        number.setVisible(false);
        if(auto v=parse(number.getText())) apply(*v);
    }
};
