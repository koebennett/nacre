// Monophonic pitch detector: YIN on a decimated copy of the input, refined at full rate.
#pragma once
#include "Biquad.h"
#include <vector>

namespace tune {

class PitchDetector {
public:
    static constexpr float kMinHz = 70.0f, kMaxHz = 1100.0f;

    void prepare(double sampleRate);
    void reset();

    // Feeds one sample. Returns true when a new estimate is ready.
    bool push(float x);

    float frequency() const { return freq; }          // Hz, 0 when nothing pitched is heard
    int delaySamples() const { return delay; }        // an estimate describes the input this long ago
    int hopSamples() const { return hop * dec; }      // full-rate samples between estimates

private:
    void analyse();
    float yinLag();                                    // decimated lag, or 0 when unvoiced
    float refineLag(float decimatedLag);               // full-rate lag

    double sr = 48000.0;
    int dec = 4, minLag = 10, maxLag = 172, win = 240, hop = 48, delay = 0;
    Biquad highPass, lowPass1, lowPass2;
    std::vector<float> full, low, frame, diff;
    int fullMask = 0, lowMask = 0, fullPos = 0, lowPos = 0, decCount = 0, hopCount = 0;
    float history[3] {};
    float freq = 0.0f;
};

} // namespace tune
