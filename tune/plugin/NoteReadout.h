// The note being sung and how far it is from its target, in cents.
#pragma once
#include <JuceHeader.h>
#include "TuneLook.h"
#include "TuneParams.h"

class NoteReadout : public juce::Component {
public:
    void show(float detectedMidi, int target) {
        const bool voiced = detectedMidi >= 0.0f && target >= 0;
        const float c = voiced ? 100.0f * (detectedMidi - (float) target) : 0.0f;
        if (voiced == lastVoiced && target == lastTarget && std::abs(c - cents) < 0.5f) return;
        cents = voiced ? cents + (c - cents) * 0.35f : 0.0f;
        lastVoiced = voiced;
        lastTarget = target;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        using namespace tunelook;
        auto r = getLocalBounds().toFloat();
        g.setColour(colour::panel);
        g.fillRoundedRectangle(r, 12.0f);
        r.reduce(18.0f, 16.0f);

        g.setColour(colour::muted);
        g.setFont(font(13.0f, Weight::Medium));
        g.drawText("Target note", r.removeFromTop(18.0f), juce::Justification::centredLeft);

        auto noteArea = r.removeFromTop(r.getHeight() - 58.0f);
        g.setColour(lastVoiced ? colour::pearl : colour::faint);
        g.setFont(font(76.0f, Weight::Bold));
        g.drawText(lastVoiced ? tuneparams::noteName(lastTarget) : juce::String::fromUTF8("\xe2\x80\x93"), noteArea, juce::Justification::centred);

        g.setColour(colour::muted);
        g.setFont(font(13.0f));
        const juce::String text = !lastVoiced ? "Waiting for a pitched voice"
                                : std::abs(cents) < 1.0f ? "In tune"
                                : juce::String(std::abs(juce::roundToInt(cents))) + (cents > 0.0f ? " cents sharp" : " cents flat");
        g.drawText(text, r.removeFromTop(22.0f), juce::Justification::centred);

        // Cents meter, -50 to +50, with the in-tune zone marked.
        auto meter = r.removeFromTop(26.0f).reduced(0.0f, 9.0f);
        g.setColour(colour::base);
        g.fillRoundedRectangle(meter, 4.0f);
        g.setColour(colour::lane);
        g.fillRoundedRectangle(meter.withSizeKeepingCentre(meter.getWidth() * 0.1f, meter.getHeight()), 4.0f);
        if (lastVoiced) {
            const float x = meter.getCentreX() + juce::jlimit(-50.0f, 50.0f, cents) / 50.0f * meter.getWidth() * 0.5f;
            g.setColour(std::abs(cents) < 5.0f ? colour::cyan : colour::amber);
            g.fillRoundedRectangle(juce::Rectangle<float>(x - 3.0f, meter.getY() - 5.0f, 6.0f, meter.getHeight() + 10.0f), 3.0f);
        }
    }

private:
    float cents = 0.0f;
    int lastTarget = -1;
    bool lastVoiced = false;
};
