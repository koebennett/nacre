#pragma once
#include <JuceHeader.h>
#include "TuneProcessor.h"
#include "TuneLook.h"
#include "PitchGraph.h"
#include "NoteReadout.h"
#include "ScaleKeyboard.h"

// A labelled rotary control bound to one parameter.
struct Knob : juce::Component {
    Knob(juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& title);
    void resized() override;
    void paint(juce::Graphics&) override;

    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::String title;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class TuneEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit TuneEditor(TuneProcessor&);
    ~TuneEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kWidth = 940, kHeight = 600;

    void timerCallback() override;
    void layout();

    TuneProcessor& processor;
    tunelook::Look look;
    juce::Component content;

    juce::ComboBox presetBox, keyBox, scaleBox;
    juce::ToggleButton midiButton { "MIDI notes" };
    juce::Slider reference { juce::Slider::LinearBar, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttach, scaleAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> referenceAttach;

    PitchGraph graph;
    NoteReadout readout;
    ScaleKeyboard keyboard;
    juce::OwnedArray<Knob> knobs;
};
