// One octave of keys showing which notes the voice can be tuned to; clicking a key turns it on or off.
#pragma once
#include <JuceHeader.h>
#include "TuneLook.h"
#include "TuneParams.h"

class ScaleKeyboard : public juce::Component {
public:
    std::function<void(int pitchClass, bool on)> onToggle;

    void setState(tune::NoteMask allowed, int sounding) {
        if (allowed == mask && sounding == current) return;
        mask = allowed;
        current = sounding;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        using namespace tunelook;
        for (const bool black : { false, true })
            for (int pc = 0; pc < 12; ++pc) {
                if (isBlack(pc) != black) continue;
                auto r = keyBounds(pc);
                const bool on = (mask >> pc) & 1u;
                g.setColour(black ? (on ? colour::lane.brighter(0.25f) : colour::base) : (on ? colour::pearl : colour::panel));
                g.fillRoundedRectangle(r, 5.0f);
                if (pc == current) { g.setGradientFill(iridescent(r.getX(), r.getRight())); g.fillRoundedRectangle(r.removeFromBottom(6.0f).reduced(4.0f, 0.0f), 3.0f); }
                if (!black) {
                    g.setColour(on ? colour::base : colour::faint);
                    g.setFont(font(12.0f, Weight::Medium));
                    g.drawText(tuneparams::kNoteNames[pc], r.withTrimmedBottom(10.0f), juce::Justification::centredBottom);
                }
            }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        for (const bool black : { true, false })
            for (int pc = 0; pc < 12; ++pc)
                if (isBlack(pc) == black && keyBounds(pc).contains(e.position)) {
                    if (onToggle) onToggle(pc, !((mask >> pc) & 1u));
                    return;
                }
    }

private:
    static bool isBlack(int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }

    juce::Rectangle<float> keyBounds(int pc) const {
        static const int whiteIndex[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
        const float w = (float) getWidth() / 7.0f, h = (float) getHeight();
        if (!isBlack(pc)) return { whiteIndex[pc] * w + 1.5f, 0.0f, w - 3.0f, h };
        return { (whiteIndex[pc] + 1) * w - w * 0.3f, 0.0f, w * 0.6f, h * 0.58f };
    }

    tune::NoteMask mask = 0;
    int current = -1;
};
