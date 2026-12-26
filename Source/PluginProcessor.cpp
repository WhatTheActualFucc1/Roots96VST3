#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>

namespace {
juce::AudioProcessorValueTreeState::ParameterLayout buildParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto add010 = [&](const char* id, const char* name, float defVal) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id, 1}, name,
            juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), defVal));
    };

    add010("input_trim", "INPUT TRIM", 5.0f);
    add010("preamp_gain", "PREAMP GAIN", 5.0f);
    add010("headroom", "HEADROOM", 5.0f);
    add010("grind", "GRIND", 5.0f);
    add010("thump", "THUMP", 5.0f);
    add010("bite", "BITE", 5.0f);
    add010("clank", "CLANK", 5.0f);
    add010("mid_roar", "MID ROAR", 5.0f);
    add010("tight", "TIGHT", 5.0f);
    add010("amp_sag", "AMP SAG", 5.0f);
    add010("air", "AIR", 4.5f);
    add010("output", "OUTPUT", 5.0f);

    add010("bass", "BASS", 5.0f);
    add010("mid", "MID", 5.0f);
    add010("treble", "TREBLE", 5.0f);
    add010("presence", "PRESENCE", 5.0f);
    add010("low_mid_cut", "LOW MID CUT", 5.0f);
    add010("gate_thr", "GATE THR", 3.0f);
    add010("gate_rel", "GATE REL", 2.5f);

    add010("boost_drv", "BOOST DRV", 5.0f);
    add010("boost_lvl", "BOOST LVL", 5.0f);
    add010("boost_tone", "BOOST TONE", 5.0f);
    add010("wah_sens", "WAH SENS", 5.0f);
    add010("wah_peak", "WAH PEAK", 5.0f);
    add010("wah_mix", "WAH MIX", 0.0f);
    add010("ps_sens", "PITCH SENS", 5.0f);
    add010("ps_depth", "PITCH DEPTH", 0.0f);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"channel", 1}, "CHANNEL", juce::StringArray{"JUNGLE", "RAGE"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_en", 1}, "BOOST", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_char", 1}, "BOOST CHAR", juce::StringArray{"GRIT", "TIGHT", "ACID"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"atk_step", 1}, "PRECISION ATTACK",
        juce::StringArray{"1", "2", "3", "4", "5", "6"}, 2));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"power", 1},
        "POWER",
        true,
        juce::AudioParameterBoolAttributes()
            .withStringFromValueFunction(
                [](bool value, int) { return value ? juce::String("ON") : juce::String("BYPASS"); })
            .withValueFromStringFunction(
                [](const juce::String& text) {
                    const auto t = text.trim().toUpperCase();
                    return t == "ON" || t == "1" || t == "TRUE";
                })));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"wah_en", 1}, "WAH ENABLE", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"oct_en", 1}, "OCTAVE", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ps_en", 1}, "PITCH", juce::StringArray{"OFF", "ON"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ir_en", 1}, "IR ENABLE", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_mix", 1}, "IR MIX", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_trim", 1}, "IR TRIM", juce::NormalisableRange<float>(-18.0f, 12.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_hpf", 1}, "IR HPF", juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.45f), 75.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_lpf", 1}, "IR LPF", juce::NormalisableRange<float>(2500.0f, 20000.0f, 10.0f, 0.45f), 11500.0f));

    return { params.begin(), params.end() };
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

    dsp.prepare(currentSampleRate, static_cast<int>(currentBlockSize));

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

    Roots96Params p;
    auto loadF = [&](const char* id) {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : 0.0f;
    };
    auto loadI = [&](const char* id) { return static_cast<int>(std::lround(loadF(id))); };
    auto loadB = [&](const char* id) { return loadF(id) >= 0.5f ? 1 : 0; };

    p.grind = loadF("grind");
    p.thump = loadF("thump");
    p.bite = loadF("bite");
    p.clank = loadF("clank");
    p.midRoar = loadF("mid_roar");
    p.tight = loadF("tight");
    p.preampGain = loadF("preamp_gain");
    p.inputTrim = loadF("input_trim");
    p.headroom = loadF("headroom");
    p.bass = loadF("bass");
    p.mid = loadF("mid");
    p.treble = loadF("treble");
    p.presence = loadF("presence");
    p.lowMidCut = loadF("low_mid_cut");
    p.gateThresh = loadF("gate_thr");
    p.gateRelease = loadF("gate_rel");
    p.output = loadF("output");

    p.channel = loadI("channel");
    p.boostEnable = loadI("boost_en");
    p.boostCharacter = loadI("boost_char");
    p.boostDrive = loadF("boost_drv");
    p.boostLevel = loadF("boost_lvl");
    p.boostTone = loadF("boost_tone");
    p.ampSag = loadF("amp_sag");
    p.air = loadF("air");
    p.precisionAttack = loadI("atk_step");
    p.power = loadB("power");

    p.wahEnable = loadI("wah_en");
    p.wahSens = loadF("wah_sens");
    p.wahPeak = loadF("wah_peak");
    p.wahMix = loadF("wah_mix");
    p.octaveEnable = loadI("oct_en");
    p.pitchEnable = loadI("ps_en");
    p.pitchSens = loadF("ps_sens");
    p.pitchDepth = loadF("ps_depth");

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    dsp.processBlock(L, R, buffer.getNumSamples(), p);

    applyIrStage(buffer);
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
