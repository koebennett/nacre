// Parameter IDs, ranges and factory presets for Nacre Tune.
#pragma once
#include <JuceHeader.h>
#include "Scales.h"

namespace tuneparams {

inline const char* const kKey = "key";
inline const char* const kScale = "scale";
inline const char* const kRetune = "retune";
inline const char* const kHumanize = "humanize";
inline const char* const kFlex = "flex";
inline const char* const kTranspose = "transpose";
inline const char* const kMix = "mix";
inline const char* const kOutput = "output";
inline const char* const kReference = "reference";
inline const char* const kMidi = "midiNotes";
inline juce::String noteId(int pc) { return "note" + juce::String(pc); }

inline const juce::StringArray kNoteNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

inline juce::String noteName(int midi) { return kNoteNames[tune::pitchClass(midi)] + juce::String(midi / 12 - 1); }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return String(juce::roundToInt(v)) + "%"; });

    StringArray scales;
    for (const auto& s : tune::kScales) scales.add(s.name);

    l.add(std::make_unique<AudioParameterChoice>(ParameterID { kKey, 1 }, "Key", kNoteNames, 0));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { kScale, 1 }, "Scale", scales, 0));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { kRetune, 1 }, "Retune Speed", NormalisableRange<float>(0.0f, 400.0f, 0.1f, 0.4f), 20.0f,
        AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction([](float v, int) { return String(v, v < 10.0f ? 1 : 0) + " ms"; })));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { kHumanize, 1 }, "Humanize", NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, pct));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { kFlex, 1 }, "Flex-Tune", NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, pct));
    l.add(std::make_unique<AudioParameterInt>(ParameterID { kTranspose, 1 }, "Transpose", -12, 12, 0,
        AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return (v > 0 ? "+" : "") + String(v) + " st"; })));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { kMix, 1 }, "Mix", NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, pct));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { kOutput, 1 }, "Output", NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction([](float v, int) { return (v > 0.05f ? "+" : "") + String(v, 1) + " dB"; })));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { kReference, 1 }, "A4 Reference", NormalisableRange<float>(415.0f, 466.0f, 0.1f), 440.0f,
        AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction([](float v, int) { return String(v, 1) + " Hz"; })));
    l.add(std::make_unique<AudioParameterBool>(ParameterID { kMidi, 1 }, "MIDI Target Notes", false));
    const auto cMajor = tune::kScales[1].intervals;
    for (int pc = 0; pc < 12; ++pc)
        l.add(std::make_unique<AudioParameterBool>(ParameterID { noteId(pc), 1 }, "Custom " + kNoteNames[pc], ((cMajor >> pc) & 1u) != 0));
    return l;
}

struct FactoryPreset { const char* name; float retune, humanize, flex; int transpose; float mix; };

// Presets set the character of the correction; key and scale stay as they are.
inline const FactoryPreset kPresets[] = {
    { "Default",             20.0f,  0.0f,  0.0f,   0, 100.0f },
    { "Hard Tune",            0.0f,  0.0f,  0.0f,   0, 100.0f },
    { "Modern Pop",          10.0f, 25.0f,  0.0f,   0, 100.0f },
    { "Natural Vocal",       60.0f, 50.0f, 35.0f,   0, 100.0f },
    { "Gentle Polish",      150.0f, 70.0f, 60.0f,   0, 100.0f },
    { "Octave Down",         15.0f,  0.0f,  0.0f, -12, 100.0f },
    { "Fifth Above (Blend)", 15.0f, 20.0f,  0.0f,   7,  50.0f },
};
constexpr int kNumPresets = (int) (sizeof(kPresets) / sizeof(kPresets[0]));

} // namespace tuneparams
