#include "TuneProcessor.h"
#include "TuneEditor.h"
#include "TuneParams.h"

using namespace tuneparams;

TuneProcessor::TuneProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "NacreTune", createLayout()) {
    engine.prepare(44100.0);
    setLatencySamples(engine.latencySamples());
}

bool TuneProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void TuneProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine.prepare(sampleRate);
    setLatencySamples(engine.latencySamples());
    mono.assign((size_t) juce::jmax(512, samplesPerBlock), 0.0f);
    outputGain.reset(sampleRate, 0.03);
    outputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(value(kOutput)));
    held.fill(0);
    heldMask = 0;
}

tune::NoteMask TuneProcessor::scaleMask() const {
    const int scale = juce::roundToInt(value(kScale));
    if (scale != tune::kCustomScale) return tune::notesInKey(juce::roundToInt(value(kKey)), tune::kScales[scale].intervals);
    tune::NoteMask m = 0;
    for (int pc = 0; pc < 12; ++pc)
        if (apvts.getRawParameterValue(noteId(pc))->load() > 0.5f) m = (tune::NoteMask) (m | (1u << pc));
    return m;
}

tune::NoteMask TuneProcessor::activeMask() const {
    const auto midi = heldMask.load();
    return value(kMidi) > 0.5f && midi != 0 ? midi : scaleMask();
}

tune::TuneSettings TuneProcessor::readSettings() const {
    tune::TuneSettings s;
    s.correction.retuneMs = value(kRetune);
    s.correction.humanize = value(kHumanize) * 0.01f;
    s.correction.flex = value(kFlex) * 0.01f;
    s.transpose = value(kTranspose);
    s.mix = value(kMix) * 0.01f;
    s.referenceHz = value(kReference);
    s.allowed = activeMask();
    return s;
}

void TuneProcessor::handleMidi(const juce::MidiBuffer& midi) {
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) held[(size_t) m.getNoteNumber()] = 1;
        else if (m.isNoteOff()) held[(size_t) m.getNoteNumber()] = 0;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) held.fill(0);
    }
    tune::NoteMask mask = 0;
    for (int n = 0; n < 128; ++n)
        if (held[(size_t) n]) mask = (tune::NoteMask) (mask | (1u << tune::pitchClass(n)));
    heldMask = mask;
}

void TuneProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    handleMidi(midi);
    engine.setSettings(readSettings());
    outputGain.setTargetValue(juce::Decibels::decibelsToGain(value(kOutput)));

    const int channels = juce::jmin(getTotalNumInputChannels(), buffer.getNumChannels());
    const int outChannels = buffer.getNumChannels();
    if (channels == 0) { buffer.clear(); return; }

    // The voice is processed as one mono signal; hosts may send blocks larger than announced, so work in chunks.
    for (int start = 0; start < buffer.getNumSamples(); start += (int) mono.size()) {
        const int n = juce::jmin((int) mono.size(), buffer.getNumSamples() - start);
        const float scale = 1.0f / (float) channels;
        for (int i = 0; i < n; ++i) {
            float sum = 0.0f;
            for (int c = 0; c < channels; ++c) sum += buffer.getReadPointer(c)[start + i];
            mono[(size_t) i] = sum * scale;
        }
        engine.process(mono.data(), n);
        for (int i = 0; i < n; ++i) mono[(size_t) i] *= outputGain.getNextValue();
        for (int c = 0; c < outChannels; ++c) buffer.copyFrom(c, start, mono.data(), n);
    }
}

void TuneProcessor::setParam(const juce::String& id, float plainValue) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(plainValue));
        p->endChangeGesture();
    }
}

void TuneProcessor::setCustomNote(int pitchClass, bool on) {
    if (juce::roundToInt(value(kScale)) != tune::kCustomScale) {
        const auto current = scaleMask();
        for (int pc = 0; pc < 12; ++pc) setParam(noteId(pc), ((current >> pc) & 1u) ? 1.0f : 0.0f);
        setParam(kScale, (float) tune::kCustomScale);
    }
    setParam(noteId(pitchClass), on ? 1.0f : 0.0f);
}

int TuneProcessor::getNumPrograms() { return kNumPresets; }

const juce::String TuneProcessor::getProgramName(int index) {
    return juce::isPositiveAndBelow(index, kNumPresets) ? kPresets[index].name : "";
}

void TuneProcessor::setCurrentProgram(int index) {
    if (!juce::isPositiveAndBelow(index, kNumPresets)) return;
    currentProgram = index;
    const auto& p = kPresets[index];
    setParam(kRetune, p.retune);
    setParam(kHumanize, p.humanize);
    setParam(kFlex, p.flex);
    setParam(kTranspose, (float) p.transpose);
    setParam(kMix, p.mix);
}

void TuneProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("program", currentProgram, nullptr);
    state.setProperty("version", 1, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void TuneProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    currentProgram = juce::jlimit(0, kNumPresets - 1, (int) state.getProperty("program", 0));
    apvts.replaceState(state);
}

juce::AudioProcessorEditor* TuneProcessor::createEditor() { return new TuneEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TuneProcessor(); }
