// Scrolling piano-roll view of the last few seconds: what was sung, and where it was moved to.
#pragma once
#include <JuceHeader.h>
#include "TuneLook.h"
#include "TuneParams.h"

class PitchGraph : public juce::Component {
public:
    void setAllowed(tune::NoteMask m) { if (m != allowed) { allowed = m; repaint(); } }

    void add(const tune::PitchPoint& p) {
        points[(size_t) (head++ % kPoints)] = p;
        if (p.detected >= 0.0f) centre += (p.detected - centre) * 0.02f;   // the view drifts to follow the singer
    }

    void paint(juce::Graphics& g) override {
        using namespace tunelook;
        const auto r = getLocalBounds().toFloat();
        g.setColour(colour::base.darker(0.25f));
        g.fillRoundedRectangle(r, 12.0f);

        const float lo = std::round(centre) - kSpan * 0.5f, hi = lo + kSpan;
        const float laneH = r.getHeight() / kSpan;
        auto yFor = [&](float midi) { return r.getBottom() - (midi - lo + 0.5f) * laneH; };

        g.saveState();
        g.reduceClipRegion(juce::Rectangle<int>(getLocalBounds()));
        for (int n = (int) lo; n <= (int) hi; ++n) {
            const float y = yFor((float) n) - laneH * 0.5f;
            if (tune::allows(allowed, n)) { g.setColour(colour::lane.withAlpha(0.55f)); g.fillRect(r.getX() + 44.0f, y + 1.0f, r.getWidth() - 50.0f, laneH - 2.0f); }
            const bool c = tune::pitchClass(n) == 0;
            g.setColour(tune::allows(allowed, n) ? colour::muted : colour::faint);
            g.setFont(font(11.0f, c ? Weight::Bold : Weight::Regular));
            g.drawText(tuneparams::noteName(n), juce::Rectangle<float>(r.getX() + 8.0f, y, 34.0f, laneH), juce::Justification::centredLeft);
        }

        const float left = r.getX() + 48.0f, width = r.getWidth() - 56.0f;
        juce::Path sung, sent;
        bool sungOpen = false, sentOpen = false;
        const auto count = std::min<uint64_t>(head, kPoints);
        for (uint64_t i = 0; i < count; ++i) {
            const auto& p = points[(size_t) ((head - count + i) % kPoints)];
            const float x = left + width * (float) (kPoints - count + i) / (float) (kPoints - 1);
            if (p.detected < 0.0f) { sungOpen = sentOpen = false; continue; }
            const float ys = yFor(p.detected), yc = yFor(p.corrected);
            if (sungOpen) sung.lineTo(x, ys); else { sung.startNewSubPath(x, ys); sungOpen = true; }
            if (sentOpen) sent.lineTo(x, yc); else { sent.startNewSubPath(x, yc); sentOpen = true; }
        }
        g.setColour(colour::amber.withAlpha(0.55f));
        g.strokePath(sung, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill(iridescent(left, left + width));
        g.strokePath(sent, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.restoreState();
    }

private:
    static constexpr uint64_t kPoints = 800;   // 4 seconds at one point per 5 ms
    static constexpr float kSpan = 15.0f;      // semitones shown
    std::array<tune::PitchPoint, kPoints> points {};
    uint64_t head = 0;
    float centre = 62.0f;
    tune::NoteMask allowed = tune::kAllNotes;
};
