#include "TuneEditor.h"
#include "TuneParams.h"

using namespace tunelook;
using namespace tuneparams;

Knob::Knob(juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& t)
    : title(t), attachment(state, id, slider) {
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 90, 20);
    slider.setTitle(t);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxTextColourId, colour::pearl);
    addAndMakeVisible(slider);
}

void Knob::resized() { slider.setBounds(getLocalBounds().withTrimmedTop(20)); }

void Knob::paint(juce::Graphics& g) {
    g.setColour(colour::muted);
    g.setFont(font(13.0f, Weight::Medium));
    g.drawText(title, getLocalBounds().removeFromTop(18), juce::Justification::centred);
}

TuneEditor::TuneEditor(TuneProcessor& p) : AudioProcessorEditor(p), processor(p) {
    setLookAndFeel(&look);
    addAndMakeVisible(content);

    for (int i = 0; i < kNumPresets; ++i) presetBox.addItem(kPresets[i].name, i + 1);
    presetBox.setSelectedId(processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { processor.setCurrentProgram(presetBox.getSelectedId() - 1); };
    presetBox.setTitle("Preset");

    keyBox.addItemList(kNoteNames, 1);
    keyBox.setTitle("Key");
    for (int i = 0; i < tune::kNumScales; ++i) scaleBox.addItem(tune::kScales[i].name, i + 1);
    scaleBox.setTitle("Scale");
    keyAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, kKey, keyBox);
    scaleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, kScale, scaleBox);
    midiAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, kMidi, midiButton);
    midiButton.setTooltip("Tune to the notes you play on the MIDI input instead of the scale");

    reference.setTitle("A4 reference");
    reference.setColour(juce::Slider::trackColourId, colour::lane);
    reference.setColour(juce::Slider::backgroundColourId, colour::panel);
    referenceAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, kReference, reference);

    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &keyBox, &scaleBox, &midiButton, &reference, &graph, &readout, &keyboard })
        content.addAndMakeVisible(c);

    const std::pair<const char*, const char*> knobDefs[] = {
        { kRetune, "Retune Speed" }, { kHumanize, "Humanize" }, { kFlex, "Flex-Tune" },
        { kTranspose, "Transpose" }, { kMix, "Mix" }, { kOutput, "Output" } };
    for (const auto& [id, name] : knobDefs) content.addAndMakeVisible(knobs.add(new Knob(processor.apvts, id, name)));

    keyboard.onToggle = [this](int pc, bool on) { processor.setCustomNote(pc, on); };

    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    getConstrainer()->setFixedAspectRatio((double) kWidth / kHeight);
    setSize(kWidth, kHeight);
    startTimerHz(60);
}

TuneEditor::~TuneEditor() { setLookAndFeel(nullptr); }

void TuneEditor::paint(juce::Graphics& g) {
    g.fillAll(colour::base);
    const float s = (float) getWidth() / kWidth;
    g.addTransform(juce::AffineTransform::scale(s));
    g.setColour(colour::pearl);
    g.setFont(font(22.0f, Weight::Bold));
    g.drawText("Nacre Tune", 24, 18, 160, 32, juce::Justification::centredLeft);
    g.setColour(colour::muted);
    g.setFont(font(12.0f, Weight::Medium));
    g.drawText("Key", 392, 2, 80, 16, juce::Justification::centredLeft);
    g.drawText("Scale", 478, 2, 160, 16, juce::Justification::centredLeft);
    g.drawText("Preset", 196, 2, 180, 16, juce::Justification::centredLeft);
    g.drawText("A4 reference", 768, 2, 150, 16, juce::Justification::centredLeft);
    g.drawText("Notes it can tune to", 24, 448, 300, 16, juce::Justification::centredLeft);
}

void TuneEditor::resized() {
    content.setBounds(0, 0, kWidth, kHeight);
    content.setTransform(juce::AffineTransform::scale((float) getWidth() / kWidth));
    layout();
}

void TuneEditor::layout() {
    presetBox.setBounds(196, 18, 186, 32);
    keyBox.setBounds(392, 18, 76, 32);
    scaleBox.setBounds(478, 18, 160, 32);
    midiButton.setBounds(648, 18, 110, 32);
    reference.setBounds(768, 18, 148, 32);

    graph.setBounds(24, 66, 620, 370);
    readout.setBounds(656, 66, 260, 370);
    keyboard.setBounds(24, 468, 300, 112);

    const int knobW = 96, x0 = 340;
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds(x0 + i * knobW, 452, knobW, 128);
}

void TuneEditor::timerCallback() {
    auto& engine = processor.getEngine();
    tune::PitchPoint p {};
    while (engine.trace.pop(p)) graph.add(p);
    graph.repaint();

    const auto allowed = processor.activeMask();
    graph.setAllowed(allowed);
    const int target = engine.targetNote.load(std::memory_order_relaxed);
    readout.show(engine.detectedMidi.load(std::memory_order_relaxed), target);
    keyboard.setState(allowed, target >= 0 ? tune::pitchClass(target) : -1);

    if (presetBox.getSelectedId() != processor.getCurrentProgram() + 1)
        presetBox.setSelectedId(processor.getCurrentProgram() + 1, juce::dontSendNotification);
}
