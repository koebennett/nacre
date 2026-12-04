// Nacre Tune's palette, fonts and control drawing.
#pragma once
#include <JuceHeader.h>
#include "BinaryData.h"

namespace tunelook {

namespace colour {
inline const juce::Colour base   { 0xff1e2140 };   // deep indigo
inline const juce::Colour panel  { 0xff2a2f57 };
inline const juce::Colour lane   { 0xff323867 };   // allowed-note lane in the graph
inline const juce::Colour pearl  { 0xffece7f4 };   // primary text
inline const juce::Colour muted  { 0xff9a9cc4 };   // secondary text, input pitch
inline const juce::Colour faint  { 0xff5b5f8f };
inline const juce::Colour cyan   { 0xff7fe3d8 };   // corrected pitch, start of the iridescent sweep
inline const juce::Colour lilac  { 0xffb79cf2 };   // corrected pitch, end of the sweep
inline const juce::Colour amber  { 0xfff2b66d };   // off-pitch input
}

inline juce::ColourGradient iridescent(float x0, float x1) {
    return juce::ColourGradient(colour::cyan, x0, 0.0f, colour::lilac, x1, 0.0f, false);
}

enum class Weight { Regular, Medium, Bold };

inline juce::Font font(float height, Weight w = Weight::Regular) {
    static const juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor(BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize);
    static const juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor(BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize);
    static const juce::Typeface::Ptr bold = juce::Typeface::createSystemTypefaceFor(BinaryData::InterBold_otf, BinaryData::InterBold_otfSize);
    const auto tf = w == Weight::Bold ? bold : w == Weight::Medium ? medium : regular;
    if (tf == nullptr) return juce::Font(juce::FontOptions(height, w == Weight::Bold ? juce::Font::bold : juce::Font::plain));
    return juce::Font(juce::FontOptions().withTypeface(tf).withHeight(height));
}

class Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        using namespace colour;
        setColour(juce::ComboBox::backgroundColourId, panel);
        setColour(juce::ComboBox::textColourId, pearl);
        setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ComboBox::arrowColourId, muted);
        setColour(juce::ComboBox::focusedOutlineColourId, cyan);
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, pearl);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, lane);
        setColour(juce::PopupMenu::highlightedTextColourId, pearl);
        setColour(juce::Slider::textBoxTextColourId, pearl);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxHighlightColourId, lane);
        setColour(juce::TextEditor::focusedOutlineColourId, cyan);
        setColour(juce::CaretComponent::caretColourId, cyan);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(14.0f, Weight::Medium); }
    juce::Font getPopupMenuFont() override { return font(14.0f); }
    juce::Font getLabelFont(juce::Label&) override { return font(13.0f, Weight::Medium); }

    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override {
        const auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(r, 8.0f);
        if (box.hasKeyboardFocus(false)) { g.setColour(colour::cyan); g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f); }
        juce::Path arrow;
        const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
        arrow.startNewSubPath(cx - 4.0f, cy - 2.0f); arrow.lineTo(cx, cy + 2.0f); arrow.lineTo(cx + 4.0f, cy - 2.0f);
        g.setColour(colour::muted);
        g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override {
        label.setBounds(10, 0, box.getWidth() - 30, box.getHeight());
        label.setFont(getComboBoxFont(box));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) override {
        const auto r = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(6.0f);
        const float radius = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        const float angle = start + pos * (end - start);
        const float stroke = 5.0f;

        juce::Path track;
        track.addCentredArc(c.x, c.y, radius - stroke, radius - stroke, 0.0f, start, end, true);
        g.setColour(colour::panel.brighter(0.15f));
        g.strokePath(track, juce::PathStrokeType(stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Bipolar controls (transpose) fill from the centre.
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? start + (float) s.valueToProportionOfLength(0.0) * (end - start) : start;
        if (std::abs(angle - from) > 0.01f) {
            juce::Path fill;
            fill.addCentredArc(c.x, c.y, radius - stroke, radius - stroke, 0.0f, juce::jmin(from, angle), juce::jmax(from, angle), true);
            g.setGradientFill(iridescent(r.getX(), r.getRight()));
            g.strokePath(fill, juce::PathStrokeType(stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float inner = radius - stroke * 2.6f;
        g.setColour(colour::panel);
        g.fillEllipse(c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f);
        const auto tip = c.getPointOnCircumference(inner * 0.72f, angle);
        g.setColour(colour::pearl);
        g.drawLine({ c.getPointOnCircumference(inner * 0.25f, angle), tip }, 2.2f);
        if (s.hasKeyboardFocus(true)) {
            g.setColour(colour::cyan.withAlpha(0.8f));
            g.drawEllipse(c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f, 1.0f);
        }
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override {
        const auto r = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();
        g.setColour(on ? colour::lane : colour::panel);
        g.fillRoundedRectangle(r, 8.0f);
        if (on) { g.setGradientFill(iridescent(r.getX(), r.getRight())); g.drawRoundedRectangle(r.reduced(0.75f), 8.0f, 1.5f); }
        else if (over || b.hasKeyboardFocus(false)) { g.setColour(colour::faint); g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f); }
        g.setColour(on ? colour::pearl : colour::muted);
        g.setFont(font(14.0f, Weight::Medium));
        g.drawText(b.getButtonText(), r, juce::Justification::centred);
    }
};

} // namespace tunelook
