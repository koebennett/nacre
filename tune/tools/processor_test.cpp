// Processor-level checks for Nacre Tune that need JUCE: dry path, bypass timing, stereo, presets, state.
#include <JuceHeader.h>
#include "TuneProcessor.h"
#include "TuneParams.h"
#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char* what, double got) {
    std::printf("%s  %-62s %.6g\n", ok ? "PASS" : "FAIL", what, got);
    if (!ok) ++failures;
}

void set(TuneProcessor& p, const char* id, float v) {
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(v));
}

// Runs 1 s of distinct left/right tones through the processor; returns the worst error against the input
// delayed by the reported latency.
double dryError(TuneProcessor& p, bool bypassed) {
    const double sr = 48000.0; const int block = 300, total = 48000;
    p.setPlayConfigDetails(2, 2, sr, block);
    p.prepareToPlay(sr, block);
    const int lat = p.getLatencySamples();
    std::vector<float> inL(total), inR(total);
    for (int i = 0; i < total; ++i) { inL[(size_t) i] = 0.3f * std::sin(0.02f * i); inR[(size_t) i] = 0.3f * std::sin(0.031f * i + 1.0f); }
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    double err = 0.0;
    for (int s = 0; s < total; s += block) {
        buf.copyFrom(0, 0, inL.data() + s, block);
        buf.copyFrom(1, 0, inR.data() + s, block);
        if (bypassed) p.processBlockBypassed(buf, midi); else p.processBlock(buf, midi);
        for (int i = 0; i < block; ++i) {
            const int src = s + i - lat;
            if (src < 0 || s < 4800) continue;   // skip the parameter-smoothing ramp
            err = std::max({ err, (double) std::abs(buf.getSample(0, i) - inL[(size_t) src]), (double) std::abs(buf.getSample(1, i) - inR[(size_t) src]) });
        }
    }
    return err;
}
}

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    {
        TuneProcessor p; set(p, tuneparams::kMix, 0.0f);
        check(dryError(p, false) < 1e-6, "mix 0 keeps stereo, delayed by latency (max error)", dryError(p, false));
    }
    {
        TuneProcessor p;
        check(dryError(p, true) < 1e-6, "bypass = input delayed by latency, stereo kept (max error)", dryError(p, true));
    }
    {
        TuneProcessor p; p.setCurrentProgram(1);
        check(std::abs(p.apvts.getRawParameterValue(tuneparams::kRetune)->load()) < 1e-3f, "Hard Tune preset sets retune 0 ms", p.apvts.getRawParameterValue(tuneparams::kRetune)->load());
        p.setCustomNote(1, true);
        juce::MemoryBlock state; p.getStateInformation(state);
        TuneProcessor q; q.setStateInformation(state.getData(), (int) state.getSize());
        check(q.scaleMask() == p.scaleMask() && q.getCurrentProgram() == 1, "state round-trip (custom notes, program)", q.scaleMask());
        check(p.scaleMask() == (tune::notesInKey(0, tune::kScales[0].intervals)), "clicking a key switches to Custom keeping the notes", p.scaleMask());
    }
    std::printf("\n%s (%d failed)\n", failures ? "FAILED" : "ALL PASSED", failures);
    return failures ? 1 : 0;
}
