#include "CustomLookAndFeel.h"

#if JUCE_WINDOWS
extern "C" __declspec(dllimport) int __stdcall SystemParametersInfoW(unsigned int, unsigned int, void*, unsigned int);
#endif

using namespace palette;

namespace
{
ui::Look lookOf(const juce::Button& b)
{
    return ui::Look(int(b.getProperties().getWithDefault("look", 0)));
}

const juce::PathStrokeType rounded(float thickness)
{
    return juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
}
}

namespace ui
{
void setLook(juce::Button& b, Look look) { b.getProperties().set("look", int(look)); }

juce::Font font(float height, bool bold, float tracking)
{
    static const juce::String family = []
    {
        const auto installed = juce::Font::findAllTypefaceNames();
        for (const char* name : { "Inter", "Segoe UI", "Helvetica Neue" })
            if (installed.contains(name))
                return juce::String(name);
        return juce::Font::getDefaultSansSerifFontName();
    }();
    return juce::FontOptions(family, height, bold ? juce::Font::bold : juce::Font::plain)
        .withKerningFactor(tracking);
}

int width(const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidthInt(f, s); }

void led(juce::Graphics& g, juce::Point<float> centre, juce::Colour colour, float amount)
{
    g.setColour(colour.withAlpha(0.22f * amount));
    g.fillEllipse(juce::Rectangle<float>(13, 13).withCentre(centre));
    const auto dot = juce::Rectangle<float>(6, 6).withCentre(centre);
    g.setColour(faint.interpolatedWith(colour, amount));
    g.drawEllipse(dot, 1);
    g.setColour(colour.withAlpha(amount));
    g.fillEllipse(dot);
}

bool motion()
{
   #if JUCE_WINDOWS
    int enabled = 1;
    return ! SystemParametersInfoW(0x1042 /* SPI_GETCLIENTAREAANIMATION */, 0, &enabled, 0) || enabled;
   #else
    return true;
   #endif
}

juce::Colour tint(rigx::SignalPath path)
{
    using P = rigx::SignalPath;
    switch (path)
    {
        case P::pathA: return mint;
        case P::pathB: return blue;
        case P::pathC: return juce::Colour(0xffb696ff);
        case P::pathD: return juce::Colour(0xffff8fa8);
        case P::pathE: return juce::Colour(0xffb9d86b);
        case P::pathF: return juce::Colour(0xffff9e6b);
        case P::pathG: return juce::Colour(0xff6fd3f2);
        case P::pathH: return juce::Colour(0xffe58fe0);
        default:       return gold;
    }
}

int group(const juce::String& tag, rigx::BuiltInType type)
{
    using T = rigx::BuiltInType;
    if (type == T::riot || type == T::velvet || type == T::chainsaw)
        return distortion;
    static const std::pair<const char*, Group> tags[] {
        { "Dynamics", dynamics }, { "Drive", drive }, { "Amp", amp }, { "Cab", cab }, { "IR", cab },
        { "NAM", nam }, { "AIDA-X", aidax }, { "EQ", eq }, { "Mod", mod }, { "Delay", delay },
        { "Reverb", reverb }, { "Rigs", rigs } };
    for (const auto& [name, id] : tags)
        if (tag == name)
            return id;
    return utility;
}

int group(const rigx::GraphEngine& graph, std::size_t slot)
{
    using T = rigx::BuiltInType;
    const auto type = graph.getSlot(slot)->type;
    if (const auto* fx = graph.hostedEffect(slot))
        return group(fx->descriptor().category);
    if (const auto* effect = rigx::nativeEffect(type))
        return group(effect->category, type);
    return group(type==T::namPedal ? "Drive" : type==T::irReverb ? "Reverb" : type == T::gate ? "Dynamics" : type == T::dualIR ? "IR" : type == T::nam ? "NAM"
                 : type == T::aidax ? "AIDA-X" : "");
}
}

CustomLookAndFeel::CustomLookAndFeel()
{
    const std::pair<int, juce::Colour> scheme[] {
        { juce::ResizableWindow::backgroundColourId, base },
        { juce::TextButton::buttonColourId, control }, { juce::TextButton::buttonOnColourId, gold },
        { juce::TextButton::textColourOffId, text }, { juce::TextButton::textColourOnId, gold },
        { juce::ComboBox::backgroundColourId, control }, { juce::ComboBox::textColourId, text },
        { juce::ComboBox::outlineColourId, rule }, { juce::ComboBox::arrowColourId, muted },
        { juce::PopupMenu::backgroundColourId, raised }, { juce::PopupMenu::textColourId, text },
        { juce::PopupMenu::highlightedBackgroundColourId, control.brighter(0.12f) },
        { juce::PopupMenu::highlightedTextColourId, text },
        { juce::TextEditor::backgroundColourId, base }, { juce::TextEditor::textColourId, text },
        { juce::TextEditor::highlightColourId, gold.withAlpha(0.3f) },
        { juce::CaretComponent::caretColourId, gold },
        { juce::ListBox::backgroundColourId, panel }, { juce::Label::textColourId, text },
        { juce::Slider::rotarySliderFillColourId, gold }, { juce::Slider::trackColourId, gold },
        { juce::TooltipWindow::backgroundColourId, raised }, { juce::TooltipWindow::textColourId, text },
        { juce::TooltipWindow::outlineColourId, rule } };
    for (const auto& [id, colour] : scheme)
        setColour(id, colour);
}

void CustomLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                        float v, float start, float end, juce::Slider& slider)
{
    const auto centre = juce::Rectangle<int>(x, y, w, h).toFloat().getCentre();
    const float r = float(juce::jmin(w, h)) * 0.5f - 1;
    const float angle = start + (end - start) * v;
    const float dim = slider.isEnabled() ? 1.f : 0.35f;
    const bool hot = slider.isEnabled() && slider.isMouseOverOrDragging();
    const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId).withMultipliedAlpha(dim);
    const auto at = [centre](float radius, float a) { return centre.getPointOnCircumference(radius, a); };

    for (int tick = 0; tick <= 10; ++tick)
    {
        const float a = start + (end - start) * float(tick) / 10;
        const bool major = tick % 5 == 0;
        g.setColour((major ? muted : faint).withMultipliedAlpha(dim));
        g.drawLine({ at(r - (major ? 3.5f : 2.5f), a), at(r, a) }, 1);
    }

    const float ring = r - 5.5f;
    juce::Path track, value;
    track.addCentredArc(centre.x, centre.y, ring, ring, 0, start, end, true);
    value.addCentredArc(centre.x, centre.y, ring, ring, 0, start, angle, true);
    g.setColour(rule);
    g.strokePath(track, rounded(2.5f));
    g.setColour(hot ? accent.brighter(0.2f) : accent);
    g.strokePath(value, rounded(2.5f));

    // Graphite cap: soft contact shadow, machined bevel, flat face.
    const float body = ring - 4.5f;
    const auto cap = juce::Rectangle<float>(body * 2, body * 2).withCentre(centre);
    g.setColour(juce::Colours::black.withAlpha(0.3f * dim));
    g.fillEllipse(cap.expanded(1).translated(0, 2));
    g.setGradientFill(juce::ColourGradient(juce::Colour(hot ? 0xff525c6b : 0xff454e5c), centre.x, cap.getY(),
                                           juce::Colour(0xff1a1f26), centre.x, cap.getBottom(), false));
    g.fillEllipse(cap);
    g.setColour(base);
    g.drawEllipse(cap, 1);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.2f), centre.x, cap.getY(),
                                           juce::Colours::transparentWhite, centre.x, centre.y, false));
    g.drawEllipse(cap.reduced(1), 1);
    g.setColour(base);
    g.fillEllipse(cap.reduced(3));
    const auto face = cap.reduced(body * 0.39f);
    const auto metal = juce::Colour(0xffdedbd1).interpolatedWith(accent, 0.32f);
    juce::ColourGradient bevel(metal.darker(0.55f), face.getX(), face.getY(),
                               metal, face.getRight(), face.getBottom(), false);
    bevel.addColour(0.34, metal.brighter(0.48f));
    bevel.addColour(0.65, metal.darker(0.38f));
    g.setGradientFill(bevel);
    g.fillEllipse(face);
    g.setColour(juce::Colours::white.withAlpha(0.4f));
    g.drawEllipse(face, 0.8f);

    juce::Path pointer;
    pointer.startNewSubPath(at(body * 0.68f, angle));
    pointer.lineTo(at(body - 1, angle));
    g.setColour(hot ? accent : text.withMultipliedAlpha(dim));
    g.strokePath(pointer, rounded(2));
}

void CustomLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float lo,
                                        float hi, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
        return LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, lo, hi, style, slider);
    const float dim = slider.isEnabled() ? 1.f : 0.35f, cy = float(y) + float(h) * 0.5f;
    const auto accent = slider.findColour(juce::Slider::trackColourId).withMultipliedAlpha(dim);
    g.setColour(rule);
    g.fillRoundedRectangle(float(x), cy - 2, float(w), 4, 2);
    g.setColour(accent);
    g.fillRoundedRectangle(float(x), cy - 2, pos - float(x), 4, 2);
    const auto thumb = juce::Rectangle<float>(10, 18).withCentre({ pos, cy });
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4a5361), 0, thumb.getY(),
                                           juce::Colour(0xff232932), 0, thumb.getBottom(), false));
    g.fillRoundedRectangle(thumb, 2);
    g.setColour(base);
    g.drawRoundedRectangle(thumb, 2, 1);
    g.setColour(slider.isMouseOverOrDragging() ? accent : text.withMultipliedAlpha(dim));
    g.fillRect(pos - 0.5f, thumb.getY() + 4, 1.f, thumb.getHeight() - 8);
}

void CustomLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                            bool over, bool down)
{
    const auto look = lookOf(b);
    const auto accent = b.findColour(juce::TextButton::buttonOnColourId);
    const bool on = b.getToggleState();
    const float dim = b.isEnabled() ? 1.f : 0.4f;
    const auto r = b.getLocalBounds().toFloat().reduced(0.5f);

    if (look == ui::Look::toggle)
    {
        const auto track = r.withSizeKeepingCentre(34, 18);
        g.setColour((on ? accent.withAlpha(0.2f) : base).withMultipliedAlpha(dim));
        g.fillRoundedRectangle(track, 9);
        g.setColour((on ? accent : over ? muted : rule).withMultipliedAlpha(dim));
        g.drawRoundedRectangle(track, 9, 1);
        g.setColour((on ? accent : over ? text : muted).withMultipliedAlpha(dim));
        g.fillEllipse(juce::Rectangle<float>(10, 10)
                          .withCentre({ on ? track.getRight() - 9 : track.getX() + 9, track.getCentreY() }));
        return;
    }

    const float corner = look == ui::Look::node ? r.getHeight() * 0.5f : ui::radius;
    const bool left = b.isConnectedOnLeft(), right = b.isConnectedOnRight();
    juce::Path shape;
    shape.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner,
                              ! left, ! right, ! left, ! right);
    const bool quiet = look == ui::Look::ghost || look == ui::Look::power;
    const auto fill = quiet ? control.withAlpha(down ? 1.f : over ? 0.6f : 0.f)
                            : down ? raised : over ? control.brighter(0.1f) : control;
    g.setColour(fill.withMultipliedAlpha(dim));
    g.fillPath(shape);
    const bool lit = on && look != ui::Look::power;
    if (lit)
    {
        g.setColour(accent.withAlpha(0.16f * dim));
        g.fillPath(shape);
    }
    g.setColour((lit ? accent.withAlpha(0.75f) : rule).withMultipliedAlpha(dim));
    g.strokePath(shape, juce::PathStrokeType(1));
}

juce::Font CustomLookAndFeel::getTextButtonFont(juce::TextButton& b, int)
{
    return ui::caps(lookOf(b) == ui::Look::node ? 9.f : 10.5f);
}

void CustomLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const auto look = lookOf(b);
    if (look == ui::Look::toggle)
        return;
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat();
    const auto ink = (look == ui::Look::power ? (on ? text : muted)
                      : on ? b.findColour(juce::TextButton::buttonOnColourId)
                      : over ? text : text.withAlpha(0.82f))
                         .withMultipliedAlpha(b.isEnabled() ? 1.f : 0.4f);
    if (look == ui::Look::power)
    {
        ui::led(g, { r.getX() + 14, r.getCentreY() }, live, on ? 1.f : 0.f);
        r.removeFromLeft(16);
    }
    if (look == ui::Look::node)
    {
        // One line forking into two; mirrored for mixers.
        const bool merge = b.getButtonText().startsWith("MIX");
        const auto box = r.removeFromLeft(24).withSizeKeepingCentre(9, 9).translated(3, 0);
        const float stem = merge ? box.getRight() : box.getX(), tips = merge ? box.getX() : box.getRight();
        juce::Path fork;
        fork.startNewSubPath(stem, box.getCentreY());
        fork.lineTo(box.getCentreX(), box.getCentreY());
        fork.startNewSubPath(tips, box.getY());
        fork.lineTo(box.getCentreX(), box.getCentreY());
        fork.lineTo(tips, box.getBottom());
        g.setColour(ink);
        g.strokePath(fork, rounded(1.4f));
        r.removeFromRight(7);
    }
    g.setColour(ink);
    g.setFont(getTextButtonFont(b, b.getHeight()));
    g.drawText(b.getButtonText().toUpperCase(), r, juce::Justification::centred, false);
}

void CustomLookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int>(w, h).toFloat().reduced(0.5f);
    const float dim = box.isEnabled() ? 1.f : 0.45f;
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId).withMultipliedAlpha(dim));
    g.fillRoundedRectangle(r, ui::radius);
    g.setColour((box.isPopupActive() ? gold.withAlpha(0.8f) : rule).withMultipliedAlpha(dim));
    g.drawRoundedRectangle(r, ui::radius, 1);
    const float cx = float(w) - 13, cy = float(h) * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath(cx - 3.5f, cy - 1.5f);
    arrow.lineTo(cx, cy + 2);
    arrow.lineTo(cx + 3.5f, cy - 1.5f);
    g.setColour(muted.withMultipliedAlpha(dim));
    g.strokePath(arrow, rounded(1.4f));
}

void CustomLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(9, 0, box.getWidth() - 32, box.getHeight());
    label.setFont(getComboBoxFont(box));
}

void CustomLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int w, int h)
{
    g.fillAll(raised);
    g.setColour(rule);
    g.drawRect(0, 0, w, h);
}

void CustomLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h,
                                     bool vertical, int start, int size, bool over, bool down)
{
    if (size <= 0)
        return;
    const auto thumb = vertical ? juce::Rectangle<int>(x, start, w, size) : juce::Rectangle<int>(start, y, size, h);
    g.setColour(over || down ? muted : rule.brighter(0.15f));
    g.fillRoundedRectangle(thumb.toFloat().reduced(2), 2.5f);
}

void CustomLookAndFeel::fillTextEditorBackground(juce::Graphics& g, int w, int h, juce::TextEditor& editor)
{
    g.fillAll(panel);
    g.setColour(editor.findColour(juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle(0, 0, float(w), float(h), ui::radius);
}

void CustomLookAndFeel::drawTextEditorOutline(juce::Graphics& g, int w, int h, juce::TextEditor& editor)
{
    g.setColour(editor.hasKeyboardFocus(true) ? gold.withAlpha(0.8f) : rule);
    g.drawRoundedRectangle(0.5f, 0.5f, float(w) - 1, float(h) - 1, ui::radius, 1);
}
