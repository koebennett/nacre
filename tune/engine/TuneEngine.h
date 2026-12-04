// Real-time pitch correction: detects the sung pitch, picks a target note and re-pitches the voice
// with time-domain PSOLA, which keeps the singer's formants. Mono in, mono out, fixed latency.
#pragma once
#include "Corrector.h"
#include "PitchDetector.h"
#include "PitchTrace.h"
#include <atomic>
#include <cstdint>
#include <vector>

namespace tune {

struct TuneSettings {
    CorrectionSettings correction;
    NoteMask allowed = kAllNotes;
    float transpose = 0.0f;    // semitones added after correction
    float referenceHz = 440.0f;
    float mix = 1.0f;          // 0 = dry (delayed to stay aligned), 1 = fully corrected
};

class TuneEngine {
public:
    void prepare(double sampleRate);
    void reset();
    int latencySamples() const { return latency; }

    // Settings are read by the audio thread only; set them before processing each block.
    void setSettings(const TuneSettings& s) { settings = s; }
    void process(float* samples, int numSamples);

    // Read by the editor.
    PitchTrace trace;
    std::atomic<float> detectedMidi { -1.0f }, correctedMidi { -1.0f };
    std::atomic<int> targetNote { -1 };

private:
    void storeEstimate(float hz);
    void makeGrain();
    void publish(float detected, float corrected, int target);

    static constexpr double kUnvoicedPeriodHz = 150.0;   // grain rate used where nothing is pitched
    static constexpr double kTraceSeconds = 0.005;

    double sr = 48000.0;
    int maxPeriod = 0, grainLead = 0, latency = 0;
    TuneSettings settings;
    PitchDetector detector;
    Corrector corrector;

    std::vector<float> input, output, track;
    int64_t mask = 0, now = 0, trackFilled = -1;
    float lastEstimate = 0.0f;
    double nextGrain = 0.0, analysisMark = 0.0, lastGrain = 0.0, lastTrace = 0.0;
    bool wasVoiced = false;
};

} // namespace tune
