#pragma once

#include "../core/GraphEngine.h"
#include <juce_gui_basics/juce_gui_basics.h>

// RigX design system: every colour, font, metric and control style used by the editor.
namespace palette
{
inline const juce::Colour base(0xff101216), panel(0xff181c23), raised(0xff202630), control(0xff292f3a),
    rule(0xff343b47), text(0xffe9ecf1), muted(0xff8e98a8), faint(0xff596373),
    gold(0xfff2ae55), mint(0xff48d6b5), blue(0xff78a9ff), live(0xff55d6a5), alert(0xffff6257);
}

namespace ui
{
// Workstation surfaces are independent of the pedal and amplifier finishes.
namespace studio
{
inline const juce::Colour deck(0xff17191c), bevel(0xff393d42), well(0xff101214),
    champagne(0xffe5c38b), label(0xffb5bcc4), rail(0xff202327);
}
inline juce::Colour finish(const juce::String& name, const juce::String& theme, juce::Colour paint)
{
    if (! paint.isTransparent()) return paint;
    if (theme == "pedal_green") return juce::Colour(0xff2f9c7b);
    if (theme == "amp_tolex") return juce::Colour(0xffae7950);
    if (theme == "reverb_slate") return juce::Colour(0xff6c86bd);
    return juce::Colour::fromHSV(float(unsigned(name.hashCode()) % 360u) / 360.f, 0.54f, 0.78f, 1.f);
}
inline constexpr float radius = 4, cardRadius = 6;
inline constexpr int toolbar = 54, strip = 44, margin = 14;

// Button variants, drawn by CustomLookAndFeel.
enum class Look { solid, ghost, toggle, power, node, workspace };
void setLook(juce::Button&, Look);

// Inter when installed, otherwise the platform's UI sans-serif.
juce::Font font(float height, bool bold = false, float tracking = 0);
inline juce::Font caps(float height = 10) { return font(height, true, 0.09f); }
int width(const juce::Font&, const juce::String&);
void led(juce::Graphics&, juce::Point<float> centre, juce::Colour, float amount);
// False when the OS asks for reduced motion (queried on Windows).
bool motion();
// Amber for the main chain, teal and blue for paths A and B.
juce::Colour tint(rigx::SignalPath);

// Display categories. Engine tags are unchanged; this is how the browser and module cards present them.
struct Category { const char* name; const char* code; };
enum Group { dynamics, drive, distortion, amp, cab, nam, aidax, eq, mod, delay, reverb, utility, rigs };
inline constexpr Category categories[] {
    { "Dynamics", "DYN" }, { "Drive", "DRIVE" }, { "Distortion", "DIST" }, { "Amplification", "AMP" },
    { "Cabinet / IR", "CAB" }, { "NAM", "NAM" }, { "AIDA-X", "AIDA-X" }, { "Equalization", "EQ" },
    { "Modulation", "MOD" }, { "Delay", "DELAY" }, { "Reverb", "REVERB" }, { "Utility", "UTIL" },
    { "Rigs", "RIG" } };
int group(const juce::String& tag, rigx::BuiltInType type = rigx::BuiltInType::empty);
int group(const rigx::GraphEngine&, std::size_t slot);
}

class CustomLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    CustomLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return ui::font(13); }
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return ui::font(13); }
    void drawPopupMenuBackground(juce::Graphics&, int, int) override;
    int getDefaultScrollbarWidth() override { return 9; }
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    void fillTextEditorBackground(juce::Graphics&, int, int, juce::TextEditor&) override;
    void drawTextEditorOutline(juce::Graphics&, int, int, juce::TextEditor&) override;
};
