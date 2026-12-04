// Decides how far to move each detected pitch: target note choice, Retune Speed, Humanize and Flex-Tune.
#pragma once
#include "Scales.h"
#include <algorithm>
#include <cmath>

namespace tune {

struct CorrectionSettings {
    float retuneMs = 20.0f;   // time for the correction to reach the target; 0 = instant ("hard tune")
    float humanize = 0.0f;    // 0..1: lets sustained notes keep more of their natural movement
    float flex = 0.0f;        // 0..1: only correct notes sung close to the target, leave bends and scoops alone
};

class Corrector {
public:
    void reset() { targetNote = -1; shift = 0.0f; heldSeconds = 0.0; }

    // midi: detected pitch on the reference grid. Returns the shift in semitones to apply.
    float process(float midi, bool voiced, double dtSeconds, NoteMask allowed, const CorrectionSettings& s) {
        if (!voiced || allowed == 0) { reset(); return 0.0f; }

        chooseTarget(midi, allowed);
        heldSeconds += dtSeconds;

        const float deviation = midi - (float) targetNote;
        const float wanted = -deviation * flexWeight(std::abs(deviation), s.flex);
        const double tau = s.retuneMs * 0.001 + s.humanize * kHumanizeSeconds * smoothstep(0.15, 0.6, heldSeconds);
        const float step = tau <= 1e-4 ? 1.0f : (float) (1.0 - std::exp(-dtSeconds / tau));
        shift += (wanted - shift) * step;
        return shift;
    }

    int target() const { return targetNote; }

private:
    static constexpr float kHysteresis = 0.2f;        // semitones a new note must win by, so targets don't flicker
    static constexpr double kHumanizeSeconds = 0.25;  // extra retune time on long notes at full Humanize

    void chooseTarget(float midi, NoteMask allowed) {
        const int nearest = nearestAllowed(midi, allowed);
        const bool keep = targetNote >= 0 && allows(allowed, targetNote)
                          && std::abs(midi - (float) targetNote) <= std::abs(midi - (float) nearest) + kHysteresis;
        if (keep || nearest == targetNote) return;
        targetNote = nearest;
        heldSeconds = 0.0;
    }

    static float flexWeight(float absDeviation, float flex) {
        if (flex <= 0.0f) return 1.0f;
        const float threshold = 0.5f * (1.0f - flex);
        return 1.0f - (float) smoothstep(threshold, threshold + 0.2, absDeviation);
    }

    static double smoothstep(double lo, double hi, double x) {
        const double t = std::clamp((x - lo) / (hi - lo), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }

    int targetNote = -1;
    float shift = 0.0f;
    double heldSeconds = 0.0;
};

} // namespace tune
