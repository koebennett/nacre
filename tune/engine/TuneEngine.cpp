#include "TuneEngine.h"
#include <algorithm>
#include <cmath>

namespace tune {

void TuneEngine::prepare(double sampleRate) {
    sr = sampleRate;
    detector.prepare(sr);
    maxPeriod = (int) std::ceil(sr / PitchDetector::kMinHz);
    // A grain centred at time s reads input up to 1.5 periods after s, and needs the pitch estimate for s.
    grainLead = std::max((int) std::ceil(1.5 * maxPeriod), detector.delaySamples() + detector.hopSamples()) + 2;
    // Output at time t is final once every grain reaching back to t has been added.
    latency = grainLead + maxPeriod + 2;

    int size = 1;
    while (size < latency + 4 * maxPeriod + 64) size <<= 1;
    input.assign((size_t) size, 0.0f);
    output.assign((size_t) size, 0.0f);
    track.assign((size_t) size, 0.0f);
    mask = size - 1;
    reset();
}

void TuneEngine::reset() {
    std::fill(input.begin(), input.end(), 0.0f);
    std::fill(output.begin(), output.end(), 0.0f);
    std::fill(track.begin(), track.end(), 0.0f);
    detector.reset();
    corrector.reset();
    now = 0;
    trackFilled = -1;
    lastEstimate = 0.0f;
    nextGrain = analysisMark = lastGrain = lastTrace = 0.0;
    wasVoiced = false;
    detectedMidi = correctedMidi = -1.0f;
    targetNote = -1;
}

void TuneEngine::process(float* samples, int numSamples) {
    const float wet = std::clamp(settings.mix, 0.0f, 1.0f);
    for (int i = 0; i < numSamples; ++i) {
        const float x = std::isfinite(samples[i]) ? samples[i] : 0.0f;
        input[(size_t) (now & mask)] = x;
        if (detector.push(x)) storeEstimate(detector.frequency());
        while (nextGrain <= (double) (now + 1 - grainLead)) makeGrain();

        const auto t = (size_t) ((now - latency) & mask);
        const float y = output[t];
        output[t] = 0.0f;
        samples[i] = input[t] * (1.0f - wet) + y * wet;
        ++now;
    }
}

// Writes an estimate into the per-sample pitch track at the time it describes. A change of note steps
// halfway between estimates; movement within a semitone (vibrato, slides) is interpolated.
void TuneEngine::storeEstimate(float hz) {
    const int64_t at = now + 1 - detector.delaySamples();
    const int64_t from = std::max(trackFilled + 1, at - (int64_t) (mask / 2));
    const bool glide = hz > 0.0f && lastEstimate > 0.0f && std::abs(std::log2(hz / lastEstimate)) < 1.0 / 12.0;
    for (int64_t p = from; p <= at; ++p) {
        const float k = at == from ? 1.0f : (float) (p - from) / (float) (at - from);
        const float v = glide ? lastEstimate * std::pow(hz / lastEstimate, k) : (k < 0.5f ? lastEstimate : hz);
        track[(size_t) (p & mask)] = v;
    }
    trackFilled = at;
    lastEstimate = hz;
}

void TuneEngine::makeGrain() {
    const double s = nextGrain;
    const auto si = (int64_t) std::floor(s);
    const double frac = s - (double) si;
    const float hz = track[(size_t) (si & mask)];
    const bool voiced = hz > 0.0f;
    const double period = voiced ? sr / hz : sr / kUnvoicedPeriodHz;
    const double dt = (s - lastGrain) / sr;
    lastGrain = s;

    float semis = settings.transpose;
    if (voiced) {
        const float midi = 69.0f + 12.0f * std::log2(hz / settings.referenceHz);
        semis += corrector.process(midi, true, dt, settings.allowed, settings.correction);
        if (s - lastTrace >= kTraceSeconds * sr) { publish(midi, midi + semis, corrector.target()); lastTrace = s; }
    } else {
        corrector.process(0.0f, false, dt, settings.allowed, settings.correction);
        if (s - lastTrace >= kTraceSeconds * sr) { publish(-1.0f, -1.0f, -1); lastTrace = s; }
    }
    const double ratio = std::clamp(std::exp2((double) semis / 12.0), 0.5, 2.0);

    // Grains are cut one period apart in the input (analysis marks) and laid down one shifted period
    // apart in the output; each grain uses the analysis mark nearest its output position.
    if (!voiced || !wasVoiced) analysisMark = s;
    else {
        while (analysisMark + period <= s) analysisMark += period;
        if (s - analysisMark > 0.5 * period) analysisMark += period;
    }
    wasVoiced = voiced;

    const float gain = (float) (1.0 / ratio);   // Hann grains overlap `ratio` times on average
    const int reach = (int) std::ceil(period);
    for (int k = -reach; k <= reach; ++k) {
        const double tau = k - frac;
        if (std::abs(tau) >= period) continue;
        const float w = 0.5f * (1.0f + (float) std::cos(kPi * tau / period));
        const double pos = analysisMark + tau;
        const auto i0 = (int64_t) std::floor(pos);
        const float f = (float) (pos - (double) i0);
        const float x = input[(size_t) (i0 & mask)] * (1.0f - f) + input[(size_t) ((i0 + 1) & mask)] * f;
        output[(size_t) ((si + k) & mask)] += w * x * gain;
    }
    nextGrain += period / ratio;
}

void TuneEngine::publish(float detected, float corrected, int target) {
    trace.push({ detected, corrected, target });
    detectedMidi.store(detected, std::memory_order_relaxed);
    correctedMidi.store(corrected, std::memory_order_relaxed);
    targetNote.store(target, std::memory_order_relaxed);
}

} // namespace tune
