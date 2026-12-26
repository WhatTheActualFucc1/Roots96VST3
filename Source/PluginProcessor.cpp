#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>

namespace {
juce::AudioProcessorValueTreeState::ParameterLayout buildParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterBool>(
        "power", "Power", true));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "channel", "Channel", juce::StringArray { "JUNGLE", "RAGE" }, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "boost_en", "Boost", juce::StringArray { "OFF", "ON" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "boost_char", "Boost Char", juce::StringArray { "GRIT", "TIGHT", "ACID" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "atk_step", "Attack Step", juce::StringArray { "1", "2", "3", "4", "5" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "wah_en", "Wah", juce::StringArray { "OFF", "ON" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "oct_en", "Octave", juce::StringArray { "OFF", "ON" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "ps_en", "Pitch", juce::StringArray { "OFF", "ON" }, 0));

    auto addTenKnob = [&](const char* id, const char* name, float defVal = 5.0f) {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            id, name, juce::NormalisableRange<float>(0.0f, 10.0f, 0.05f), defVal));
    };

    addTenKnob("input_trim", "Input Trim", 5.0f);
    addTenKnob("preamp_gain", "Preamp Gain", 5.0f);
    addTenKnob("headroom", "Headroom", 5.0f);
    addTenKnob("grind", "Grind", 5.0f);
    addTenKnob("thump", "Thump", 5.0f);
    addTenKnob("bite", "Bite", 5.0f);
    addTenKnob("clank", "Clank", 5.0f);
    addTenKnob("mid_roar", "Mid Roar", 5.0f);
    addTenKnob("tight", "Tight", 5.0f);
    addTenKnob("amp_sag", "Amp Sag", 5.0f);
    addTenKnob("air", "Air", 5.0f);
    addTenKnob("output", "Output", 5.0f);

    addTenKnob("bass", "Bass", 5.0f);
    addTenKnob("mid", "Mid", 5.0f);
    addTenKnob("treble", "Treble", 5.0f);
    addTenKnob("presence", "Presence", 5.0f);
    addTenKnob("low_mid_cut", "Low Mid Cut", 5.0f);
    addTenKnob("gate_thr", "Gate Thr", 3.0f);
    addTenKnob("gate_rel", "Gate Rel", 2.5f);

    addTenKnob("boost_drv", "Boost Drive", 5.0f);
    addTenKnob("boost_lvl", "Boost Level", 5.0f);
    addTenKnob("boost_tone", "Boost Tone", 5.0f);
    addTenKnob("wah_sens", "Wah Sens", 5.0f);
    addTenKnob("wah_peak", "Wah Peak", 5.0f);
    addTenKnob("wah_mix", "Wah Mix", 0.0f);
    addTenKnob("ps_sens", "Pitch Sens", 5.0f);
    addTenKnob("ps_depth", "Pitch Depth", 0.0f);

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "ir_en", "IR Enable", juce::StringArray { "OFF", "ON" }, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ir_mix", "IR Mix", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ir_trim", "IR Trim", juce::NormalisableRange<float>(-18.0f, 12.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ir_hpf", "IR HPF", juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.45f), 75.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ir_lpf", "IR LPF", juce::NormalisableRange<float>(2500.0f, 20000.0f, 10.0f, 0.45f), 11500.0f));

    return layout;
}
} // namespace

Roots96AudioProcessor::Roots96AudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ROOTS96_STATE", createParameterLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout Roots96AudioProcessor::createParameterLayout() {
    return buildParameterLayout();
}

bool Roots96AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& mainIn = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    return mainIn == mainOut;
}

void Roots96AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    currentBlockSize = static_cast<juce::uint32>(juce::jmax(1, samplesPerBlock));

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = currentBlockSize;
    spec.numChannels = static_cast<juce::uint32>(juce::jmax(1, getTotalNumOutputChannels()));

    irConvolution.reset();
    irConvolution.prepare(spec);

    irHpf.reset();
    irHpf.prepare(spec);

    irLpf.reset();
    irLpf.prepare(spec);

    updateIrFilters();

    irDryBuffer.setSize(static_cast<int>(spec.numChannels), static_cast<int>(currentBlockSize),
                        false, false, true);

    juce::File savedIr;
    {
        const juce::ScopedLock sl(irLock);
        savedIr = currentIrFile;
    }
    if (savedIr.existsAsFile())
        loadImpulseResponse(savedIr);
}

void Roots96AudioProcessor::updateIrFilters() {
    const float hpfHz = apvts.getRawParameterValue("ir_hpf") != nullptr
                            ? apvts.getRawParameterValue("ir_hpf")->load()
                            : 75.0f;
    const float lpfHz = apvts.getRawParameterValue("ir_lpf") != nullptr
                            ? apvts.getRawParameterValue("ir_lpf")->load()
                            : 11500.0f;

    *irHpf.state = *juce::dsp::IIR::Coefficients<float>::makeHighPass(
        currentSampleRate, juce::jlimit(20.0f, 2000.0f, hpfHz));
    *irLpf.state = *juce::dsp::IIR::Coefficients<float>::makeLowPass(
        currentSampleRate, juce::jlimit(1000.0f, 22000.0f, lpfHz));
}

bool Roots96AudioProcessor::loadImpulseResponse(const juce::File& file) {
    if (!file.existsAsFile())
        return false;

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const int maxSamples = static_cast<int>(juce::jmin<juce::int64>(
        reader->lengthInSamples, static_cast<juce::int64>(currentSampleRate * 4.0)));

    juce::AudioBuffer<float> temp(static_cast<int>(reader->numChannels), maxSamples);
    reader->read(&temp, 0, maxSamples, 0, true, true);

    float peak = 0.0f;
    for (int ch = 0; ch < temp.getNumChannels(); ++ch)
        peak = juce::jmax(peak, temp.getMagnitude(ch, 0, temp.getNumSamples()));
    if (peak > 1.0e-5f)
        temp.applyGain(1.0f / peak);

    irConvolution.loadImpulseResponse(
        std::move(temp),
        reader->sampleRate,
        juce::dsp::Convolution::Stereo::yes,
        juce::dsp::Convolution::Trim::yes,
        juce::dsp::Convolution::Normalise::yes);

    {
        const juce::ScopedLock sl(irLock);
        currentIrFile = file;
        currentIrName = file.getFileNameWithoutExtension();
    }
    irLoaded.store(true);
    return true;
}

void Roots96AudioProcessor::clearImpulseResponse() {
    irConvolution.reset();
    {
        const juce::ScopedLock sl(irLock);
        currentIrFile = {};
        currentIrName = "No IR loaded";
    }
    irLoaded.store(false);
}

juce::String Roots96AudioProcessor::getCurrentIrName() const {
    const juce::ScopedLock sl(irLock);
    return currentIrName;
}

juce::File Roots96AudioProcessor::getCurrentIrFile() const {
    const juce::ScopedLock sl(irLock);
    return currentIrFile;
}

void Roots96AudioProcessor::applyIrStage(juce::AudioBuffer<float>& buffer) {
    const bool irEnabled = apvts.getRawParameterValue("ir_en") != nullptr
                           && apvts.getRawParameterValue("ir_en")->load() > 0.5f;
    if (!irEnabled || !irLoaded.load() || buffer.getNumSamples() <= 0)
        return;

    updateIrFilters();

    const float mix = juce::jlimit(0.0f, 1.0f,
        (apvts.getRawParameterValue("ir_mix") != nullptr
             ? apvts.getRawParameterValue("ir_mix")->load()
             : 100.0f) * 0.01f);
    const float trimGain = juce::Decibels::decibelsToGain(
        apvts.getRawParameterValue("ir_trim") != nullptr
            ? apvts.getRawParameterValue("ir_trim")->load()
            : 0.0f);

    irDryBuffer.makeCopyOf(buffer, true);

    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> ctx(block);
    irConvolution.process(ctx);
    irHpf.process(ctx);
    irLpf.process(ctx);
    buffer.applyGain(trimGain);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        auto* wet = buffer.getWritePointer(ch);
        const auto* dry = irDryBuffer.getReadPointer(juce::jmin(ch, irDryBuffer.getNumChannels() - 1));
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            wet[i] = dry[i] * (1.0f - mix) + wet[i] * mix;
    }
}

void Roots96AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    const bool powerOn = apvts.getRawParameterValue("power") == nullptr
                         || apvts.getRawParameterValue("power")->load() > 0.5f;
    if (!powerOn)
        return;

    const float inputTrim = apvts.getRawParameterValue("input_trim") != nullptr
                                ? apvts.getRawParameterValue("input_trim")->load() / 5.0f
                                : 1.0f;
    const float gain = apvts.getRawParameterValue("preamp_gain") != nullptr
                           ? 1.0f + apvts.getRawParameterValue("preamp_gain")->load() * 0.6f
                           : 1.0f;
    const float outputGain = apvts.getRawParameterValue("output") != nullptr
                                 ? apvts.getRawParameterValue("output")->load() / 5.0f
                                 : 1.0f;

    buffer.applyGain(inputTrim);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        auto* data = buffer.getWritePointer(ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            data[i] = std::tanh(data[i] * gain);
    }

    applyIrStage(buffer);
    buffer.applyGain(outputGain);
}

juce::AudioProcessorEditor* Roots96AudioProcessor::createEditor() {
    return new Roots96AudioProcessorEditor(*this);
}

void Roots96AudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("ir_file_path", getCurrentIrFile().getFullPathName(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void Roots96AudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        auto vt = juce::ValueTree::fromXml(*xml);
        apvts.replaceState(vt);
        const juce::String irPath = vt.getProperty("ir_file_path", "").toString();
        if (irPath.isNotEmpty()) {
            const juce::File f(irPath);
            if (f.existsAsFile())
                loadImpulseResponse(f);
            else
                clearImpulseResponse();
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Roots96AudioProcessor();
}
