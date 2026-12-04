#pragma once
#include <JuceHeader.h>
#include "TuneEngine.h"

class TuneProcessor : public juce::AudioProcessor {
public:
    TuneProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Nacre Tune"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- used by the editor
    juce::AudioProcessorValueTreeState apvts;
    tune::TuneEngine& getEngine() { return engine; }
    tune::NoteMask scaleMask() const;                 // notes allowed by key/scale (or the custom switches)
    tune::NoteMask activeMask() const;                // what is actually being used, MIDI notes included
    void setCustomNote(int pitchClass, bool on);      // switches the scale to Custom first if needed

private:
    float value(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    void setParam(const juce::String& id, float plainValue);
    void handleMidi(const juce::MidiBuffer& midi);
    void render(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed);
    tune::TuneSettings readSettings() const;

    tune::TuneEngine engine;
    std::vector<float> mono;
    // Each input channel delayed by the engine's latency: the dry share of Mix keeps its stereo image,
    // and bypass stays in time with the rest of the mix.
    std::array<std::vector<float>, 2> dryLine, dry;
    int dryMask = 0, dryPos = 0;
    juce::LinearSmoothedValue<float> outputGain, wetMix;
    std::array<std::atomic<float>*, 12> customNotes {};   // cached so the audio thread never builds parameter IDs
    std::array<uint8_t, 128> held {};
    std::atomic<tune::NoteMask> heldMask { 0 };
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TuneProcessor)
};
