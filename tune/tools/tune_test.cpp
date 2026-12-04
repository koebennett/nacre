// Engine tests for Nacre Tune; no JUCE needed. Run: nacre_tune_test
#include "TuneEngine.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

using namespace tune;

namespace {
int failures = 0;
void check(bool ok, const char* what, double got) {
    std::printf("%s  %-58s %.3f\n", ok ? "PASS" : "FAIL", what, got);
    if (!ok) ++failures;
}

// A voice-like tone: 12 harmonics shaped by two formant bumps, so PSOLA has a real spectrum to keep.
std::vector<float> voice(double sr, double seconds, const std::function<double(double)>& hzAt) {
    std::vector<float> x((size_t) (seconds * sr));
    double phase = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
        const double f = hzAt((double) i / sr);
        phase += f / sr;
        double v = 0.0;
        for (int h = 1; h <= 12; ++h) {
            const double fh = f * h;
            const double amp = (std::exp(-std::pow((fh - 700) / 300, 2)) + 0.6 * std::exp(-std::pow((fh - 1200) / 400, 2)) + 0.05) / h;
            v += amp * std::sin(2 * kPi * phase * h);
        }
        x[i] = (float) (0.3 * v);
    }
    return x;
}

std::vector<float> run(std::vector<float> x, double sr, const TuneSettings& s, int block = 256, int* latency = nullptr) {
    TuneEngine e;
    e.prepare(sr);
    e.setSettings(s);
    if (latency) *latency = e.latencySamples();
    for (size_t i = 0; i < x.size(); i += (size_t) block)
        e.process(x.data() + i, (int) std::min<size_t>((size_t) block, x.size() - i));
    return x;
}

// Independent pitch measurement: normalised autocorrelation peak near the expected period.
double measureHz(const std::vector<float>& x, double sr, double startSec, double expectHz, double lenSec = 0.08) {
    const size_t a = (size_t) (startSec * sr), n = (size_t) (lenSec * sr);
    const int lo = (int) (sr / (expectHz * 1.2)), hi = (int) (sr / (expectHz / 1.2));
    std::vector<double> r((size_t) hi + 2, 0.0);
    for (int tau = lo - 1; tau <= hi + 1; ++tau) {
        double num = 0, e0 = 0, e1 = 0;
        for (size_t j = 0; j < n; ++j) { const double p = x[a + j], q = x[a + j + (size_t) tau]; num += p * q; e0 += p * p; e1 += q * q; }
        r[(size_t) tau] = num / std::sqrt(e0 * e1 + 1e-20);
    }
    int best = lo;
    for (int tau = lo; tau <= hi; ++tau) if (r[(size_t) tau] > r[(size_t) best]) best = tau;
    const double y0 = r[(size_t) best - 1], y1 = r[(size_t) best], y2 = r[(size_t) best + 1];
    const double den = y0 - 2 * y1 + y2;
    const double off = std::abs(den) < 1e-12 ? 0.0 : 0.5 * (y0 - y2) / den;
    return sr / (best + off);
}

double cents(double hz, double ref) { return 1200.0 * std::log2(hz / ref); }
double rms(const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return std::sqrt(s / (double) (b - a)); }
double noteHz(double midi) { return 440.0 * std::pow(2.0, (midi - 69.0) / 12.0); }

TuneSettings hardTune() { TuneSettings s; s.correction.retuneMs = 0.0f; return s; }
}

int main() {
    // 1. Hard tune at several sample rates: a note 30 cents sharp lands on A4.
    for (double sr : { 22050.0, 44100.0, 48000.0, 96000.0 }) {
        auto y = run(voice(sr, 1.2, [](double) { return noteHz(69.3); }), sr, hardTune());
        char name[96]; std::snprintf(name, sizeof name, "hard tune A4+30c -> A4 @ %.0f Hz (cents off)", sr);
        const double c = cents(measureHz(y, sr, 0.8, 440.0), 440.0);
        check(std::abs(c) < 3.0, name, c);
    }
    const double sr = 48000.0;

    // 2. Scale: F#4+20c in C major goes to the nearer allowed note, G4.
    { auto s = hardTune(); s.allowed = notesInKey(0, kScales[1].intervals);
      auto y = run(voice(sr, 1.2, [](double) { return noteHz(66.2); }), sr, s);
      const double c = cents(measureHz(y, sr, 0.8, noteHz(67)), noteHz(67));
      check(std::abs(c) < 3.0, "C major: F#4+20c -> G4 (cents off)", c); }

    // 3. Low and high voices.
    for (double m : { 40.3, 81.3 }) {
        auto y = run(voice(sr, 1.5, [m](double) { return noteHz(m); }), sr, hardTune());
        const double target = noteHz(std::round(m));
        char name[96]; std::snprintf(name, sizeof name, "hard tune %.0f Hz -> %.1f Hz (cents off)", noteHz(m), target);
        const double c = cents(measureHz(y, sr, 1.0, target, 0.15), target);
        check(std::abs(c) < 3.0, name, c);
    }

    // 4. Transpose +7 on A3.
    { auto s = hardTune(); s.transpose = 7.0f;
      auto y = run(voice(sr, 1.2, [](double) { return 220.0; }), sr, s);
      const double c = cents(measureHz(y, sr, 0.8, noteHz(64)), noteHz(64));
      check(std::abs(c) < 3.0, "transpose +7: A3 -> E4 (cents off)", c); }

    // 5. Retune speed: slow correction is still on its way after 30 ms and done after a second.
    { TuneSettings s; s.correction.retuneMs = 200.0f;
      int lat = 0;
      auto x = std::vector<float>((size_t) (0.3 * sr), 0.0f);
      auto v = voice(sr, 1.6, [](double) { return noteHz(69.4); });
      x.insert(x.end(), v.begin(), v.end());
      auto y = run(x, sr, s, 256, &lat);
      const double onset = 0.3 + lat / sr + 0.12;   // detector needs ~100 ms of voice before it locks
      const double early = cents(measureHz(y, sr, onset, 440.0, 0.03), 440.0);
      const double late = cents(measureHz(y, sr, 1.6, 440.0), 440.0);
      check(early > 10.0, "retune 200 ms: still sharp just after onset (cents)", early);
      check(std::abs(late) < 3.0, "retune 200 ms: settled after 1 s (cents off)", late); }

    // 6. Flex-Tune at 100% leaves the note alone.
    { auto s = hardTune(); s.correction.flex = 1.0f;
      auto y = run(voice(sr, 1.2, [](double) { return noteHz(69.3); }), sr, s);
      const double c = cents(measureHz(y, sr, 0.8, 440.0), 440.0);
      check(std::abs(c - 30.0) < 3.0, "flex 100%: A4+30c stays at +30c (cents)", c); }

    // 7. Pitch sweep on chromatic, hard tune: output stays on semitones.
    { auto y = run(voice(sr, 2.6, [](double t) { return 200.0 * std::pow(1.5, std::min(t, 2.5) / 2.5); }), sr, hardTune());
      int on = 0, total = 0;
      for (double t = 0.5; t < 2.5; t += 0.05) {
          const double expect = 200.0 * std::pow(1.5, (t - 0.04) / 2.5);
          const double m = 69 + 12 * std::log2(measureHz(y, sr, t, expect, 0.03) / 440.0);
          on += std::abs(m - std::round(m)) < 0.15; ++total;
      }
      check(on >= total * 85 / 100, "sweep 200-300 Hz: frames within 15c of a note (%)", 100.0 * on / total); }

    // 8. Level is kept through correction.
    { auto x = voice(sr, 1.2, [](double) { return noteHz(69.45); });
      auto y = run(x, sr, hardTune());
      const double db = 20 * std::log10(rms(y, (size_t) (0.6 * sr), (size_t) (1.1 * sr)) / rms(x, (size_t) (0.6 * sr), (size_t) (1.1 * sr)));
      check(std::abs(db) < 1.5, "level change through correction (dB)", db); }

    // 9. Mix 0 is the input delayed by exactly the reported latency.
    { TuneSettings s; s.mix = 0.0f; int lat = 0;
      auto x = voice(sr, 0.5, [](double) { return 300.0; });
      auto y = run(x, sr, s, 256, &lat);
      double err = 0; for (size_t i = (size_t) lat; i < x.size(); ++i) err = std::max(err, (double) std::abs(y[i] - x[i - (size_t) lat]));
      check(err < 1e-7, "mix 0 = input delayed by latency (max error)", err);
      check(lat / sr < 0.045, "latency (ms)", 1000.0 * lat / sr); }

    // 10. Block size makes no difference.
    { auto x = voice(sr, 0.8, [](double t) { return 220.0 + 30 * std::sin(6.0 * t); });
      auto a = run(x, sr, hardTune(), 1), b = run(x, sr, hardTune(), 37), c = run(x, sr, hardTune(), 4096);
      double d = 0; for (size_t i = 0; i < x.size(); ++i) d = std::max({ d, (double) std::abs(a[i] - b[i]), (double) std::abs(a[i] - c[i]) });
      check(d == 0.0, "block sizes 1 / 37 / 4096 give identical output (max diff)", d); }

    // 11. Silence stays silent; noise and garbage stay finite and bounded.
    { auto y = run(std::vector<float>((size_t) sr, 0.0f), sr, hardTune());
      double peak = 0; for (float v : y) peak = std::max(peak, (double) std::abs(v));
      check(peak == 0.0, "silence in -> silence out (peak)", peak);
      std::mt19937 rng(1); std::normal_distribution<float> n(0.0f, 0.2f);
      std::vector<float> x((size_t) sr * 2); for (auto& v : x) v = n(rng);
      x[1000] = NAN; x[2000] = INFINITY;
      auto s = hardTune(); s.transpose = -12.0f;
      auto z = run(x, sr, s);
      bool finite = true; for (float v : z) finite = finite && std::isfinite(v);
      const double ratio = rms(z, (size_t) sr / 2, z.size()) / rms(x, (size_t) sr / 2, x.size());
      check(finite && ratio < 2.0, "noise/NaN/inf input: finite, bounded (rms ratio)", ratio); }

    // 12. CPU.
    { auto x = voice(sr, 10.0, [](double t) { return 180.0 + 60 * std::sin(t); });
      const auto t0 = std::chrono::steady_clock::now();
      run(x, sr, hardTune(), 512);
      const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      check(secs < 1.0, "CPU: % of one core at 48 kHz", 100.0 * secs / 10.0); }

    std::printf("\n%s (%d failed)\n", failures ? "FAILED" : "ALL PASSED", failures);
    return failures ? 1 : 0;
}
