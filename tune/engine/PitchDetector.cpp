#include "PitchDetector.h"
#include <algorithm>
#include <cmath>

namespace tune {

namespace {
int nextPow2(int n) { int p = 1; while (p < n) p <<= 1; return p; }

constexpr float kYinThreshold = 0.12f;   // first dip below this is the period
constexpr float kYinUnvoiced = 0.35f;    // best dip above this means no clear pitch
constexpr float kSilence = 1e-3f;        // about -60 dBFS RMS

// Minimum of a parabola through three equally spaced points, as an offset from the middle one.
float parabolicOffset(float a, float b, float c) {
    const float den = a - 2.0f * b + c;
    return std::abs(den) < 1e-12f ? 0.0f : std::clamp(0.5f * (a - c) / den, -0.5f, 0.5f);
}
}

void PitchDetector::prepare(double sampleRate) {
    sr = sampleRate;
    dec = std::max(1, (int) std::lround(sr / 12000.0));
    const double fs = sr / dec;
    minLag = std::max(2, (int) std::floor(fs / kMaxHz));
    maxLag = (int) std::ceil(fs / kMinHz);
    win = std::max(maxLag, (int) std::lround(fs * 0.02));
    hop = std::max(1, (int) std::lround(fs * 0.004));
    delay = (win + maxLag) * dec / 2 + hop * dec;   // window centre, plus one hop for the median filter

    highPass.setHighPass(sr, 50.0);
    lowPass1.setLowPass(sr, std::min(4000.0, 0.4 * fs));
    lowPass2 = lowPass1;

    low.assign((size_t) nextPow2(win + maxLag + 1), 0.0f);
    full.assign((size_t) nextPow2((win + maxLag + 4) * dec), 0.0f);
    lowMask = (int) low.size() - 1;
    fullMask = (int) full.size() - 1;
    frame.assign((size_t) ((win + maxLag + 4) * dec), 0.0f);
    diff.assign((size_t) maxLag + 2, 0.0f);
    reset();
}

void PitchDetector::reset() {
    std::fill(low.begin(), low.end(), 0.0f);
    std::fill(full.begin(), full.end(), 0.0f);
    highPass.reset(); lowPass1.reset(); lowPass2.reset();
    fullPos = lowPos = decCount = hopCount = 0;
    history[0] = history[1] = history[2] = 0.0f;
    freq = 0.0f;
}

bool PitchDetector::push(float x) {
    const float h = highPass.process(x);
    full[(size_t) (fullPos++ & fullMask)] = h;
    const float l = lowPass2.process(lowPass1.process(h));
    if (++decCount < dec) return false;
    decCount = 0;
    low[(size_t) (lowPos++ & lowMask)] = l;
    if (++hopCount < hop) return false;
    hopCount = 0;
    analyse();
    return true;
}

void PitchDetector::analyse() {
    const float lag = yinLag();
    history[0] = history[1];
    history[1] = history[2];
    history[2] = lag > 0.0f ? (float) (sr / refineLag(lag)) : 0.0f;
    // Median of the last three estimates removes single-frame octave jumps and dropouts.
    const float a = history[0], b = history[1], c = history[2];
    freq = std::max(std::min(a, b), std::min(std::max(a, b), c));
}

float PitchDetector::yinLag() {
    const int n = win + maxLag;
    double energy = 0.0;
    for (int j = 0; j < n; ++j) {
        frame[(size_t) j] = low[(size_t) ((lowPos - n + j) & lowMask)];
        energy += (double) frame[(size_t) j] * frame[(size_t) j];
    }
    if (std::sqrt(energy / n) < kSilence) return 0.0f;

    // Cumulative-mean-normalised difference function.
    double running = 0.0;
    diff[0] = 1.0f;
    for (int tau = 1; tau <= maxLag; ++tau) {
        double d = 0.0;
        for (int j = 0; j < win; ++j) {
            const float e = frame[(size_t) j] - frame[(size_t) (j + tau)];
            d += (double) e * e;
        }
        running += d;
        diff[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;
    }

    int best = -1;
    for (int tau = minLag; tau <= maxLag; ++tau)
        if (diff[(size_t) tau] < kYinThreshold) {
            while (tau + 1 <= maxLag && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    if (best < 0) {
        best = minLag;
        for (int tau = minLag + 1; tau <= maxLag; ++tau)
            if (diff[(size_t) tau] < diff[(size_t) best]) best = tau;
        if (diff[(size_t) best] > kYinUnvoiced) return 0.0f;
    }
    if (best <= minLag || best >= maxLag) return (float) best;
    return (float) best + parabolicOffset(diff[(size_t) best - 1], diff[(size_t) best], diff[(size_t) best + 1]);
}

float PitchDetector::refineLag(float decimatedLag) {
    if (dec == 1) return decimatedLag;
    const int centre = (int) std::lround(decimatedLag * dec);
    const int lo = std::max(2, centre - dec - 1), hi = centre + dec + 1;
    const int w = win * dec / 2;
    const int n = w + hi + 1;
    for (int j = 0; j < n; ++j) frame[(size_t) j] = full[(size_t) ((fullPos - n + j) & fullMask)];

    auto sqDiff = [&](int tau) {
        double d = 0.0;
        for (int j = 0; j < w; ++j) { const float e = frame[(size_t) j] - frame[(size_t) (j + tau)]; d += (double) e * e; }
        return (float) d;
    };
    int best = lo;
    float bestD = sqDiff(lo), prev = 0.0f, next = 0.0f;
    for (int tau = lo + 1; tau <= hi; ++tau) {
        const float d = sqDiff(tau);
        if (d < bestD) { bestD = d; best = tau; }
    }
    if (best == lo || best == hi) return (float) best;
    prev = sqDiff(best - 1);
    next = sqDiff(best + 1);
    return (float) best + parabolicOffset(prev, bestD, next);
}

} // namespace tune
