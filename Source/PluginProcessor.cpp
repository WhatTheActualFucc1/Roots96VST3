#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr float kPi = 3.14159265358979323846f;

inline float db2lin(float db) noexcept {
    return std::exp(db * 0.11512925465f);
}

inline float softSat(float x) noexcept {
    return x / (1.0f + std::abs(x) * 0.55f);
}

inline float rootsSat(float x) noexcept {
    const float a = softSat(x * 1.65f);
    float b = softSat(a * 1.45f);
    b += 0.025f * a * a / (1.0f + a * a);
    return b;
}

inline float rageSat(float x) noexcept {
    const float a = softSat(x * 2.0f);
    float b = softSat(a * 1.8f);
    b += 0.045f * a * a / (1.0f + a * a);
    return b;
}

inline float boostSat(float x, int mode, float drive, float tone) noexcept {
    float a = x * drive;
    float b = 0.0f;
    if (mode == 0) {
        a = softSat(a * 1.35f);
        b = softSat(a * (1.1f + tone * 0.3f));
    } else if (mode == 1) {
        a = softSat(a * 1.75f);
        b = softSat(a * (1.3f + tone * 0.4f));
    } else if (mode == 2) {
        a = softSat(a * 2.4f);
        b = softSat(a * (1.5f + tone * 0.5f));
    } else {
        a = softSat(a * 1.55f);
        b = softSat(a * (1.25f + tone * 0.55f));
        b += 0.015f * a * a / (1.0f + a * a);
    }
    return b;
}

template <size_t N>
inline float readInterp(const std::array<float, N>& buf, float pos) noexcept {
    float p = pos;
    while (p < 0.0f) p += static_cast<float>(N);
    while (p >= static_cast<float>(N)) p -= static_cast<float>(N);
    const int idx = static_cast<int>(p);
    const float frac = p - static_cast<float>(idx);
    const float s0 = buf[static_cast<size_t>(idx % static_cast<int>(N))];
    const float s1 = buf[static_cast<size_t>((idx + 1) % static_cast<int>(N))];
    return s0 + (s1 - s0) * frac;
}

juce::AudioProcessorValueTreeState::ParameterLayout buildParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto add010 = [&](const char* id, const char* name, float defVal) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id, 1}, name,
            juce::NormalisableRange<float>(0.0f, 10.0f, 0.1f), defVal));
    };

    add010("grind", "GRIND", 6.5f);
    add010("thump", "THUMP", 6.0f);
    add010("bite", "BITE", 5.5f);
    add010("clank", "CLANK", 5.0f);
    add010("mid_roar", "MID ROAR", 4.5f);
    add010("tight", "TIGHT", 5.5f);
    add010("preamp_gain", "PREAMP GAIN", 6.5f);
    add010("input_trim", "INPUT TRIM", 5.0f);
    add010("headroom", "HEADROOM", 4.5f);
    add010("bass", "BASS", 6.0f);
    add010("mid", "MID", 4.0f);
    add010("treble", "TREBLE", 6.0f);
    add010("presence", "PRESENCE", 6.0f);
    add010("low_mid_cut", "LOW MID CUT", 5.5f);
    add010("gate_thr", "GATE THRESHOLD", 3.5f);
    add010("gate_rel", "GATE RELEASE", 2.5f);
    add010("output", "OUTPUT", 5.5f);

    add010("boost_drv", "BOOST DRIVE", 4.0f);
    add010("boost_lvl", "BOOST LEVEL", 4.5f);
    add010("boost_tone", "BOOST TONE", 5.5f);
    add010("amp_sag", "AMP SAG", 4.5f);
    add010("air", "AIR", 4.5f);

    add010("wah_sens", "WAH SENS", 6.5f);
    add010("wah_peak", "WAH PEAK", 7.0f);
    add010("wah_mix", "WAH MIX", 8.0f);
    add010("ps_sens", "PITCH SENS", 7.0f);
    add010("ps_depth", "PITCH DEPTH", 6.5f);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"channel", 1}, "CHANNEL", juce::StringArray{"JUNGLE", "RAGE"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_en", 1}, "BOOST", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_char", 1}, "BOOST CHARACTER",
        juce::StringArray{"TUBE SCREAMER", "GRIND BOOSTER", "BRUTAL BOOST", "PRECISION DRIVE"}, 3));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"atk_step", 1}, "PRECISION ATTACK",
        juce::StringArray{"1 (150Hz)", "2 (260Hz)", "3 (380Hz)", "4 (510Hz)", "5 (650Hz)", "6 (800Hz)"}, 2));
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
        juce::ParameterID{"ps_en", 1}, "PITCH ENABLE", juce::StringArray{"OFF", "ON"}, 0));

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

void Roots96AudioProcessor::resetDspState() {
    for (auto& st : chState) {
        st = ChannelState {};
    }
    wahEnv = 0.0f;
    psEnv = 0.0f;
    gateEnv = 0.0f;
    gateGain = 1.0f;
    compEnv = 0.0f;
    sagEnv = 0.0f;
}

void Roots96AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    currentBlockSize = static_cast<juce::uint32>(juce::jmax(1, samplesPerBlock));

    resetDspState();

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
    auto* hpfRaw = apvts.getRawParameterValue("ir_hpf");
    auto* lpfRaw = apvts.getRawParameterValue("ir_lpf");
    const float hpfHz = hpfRaw != nullptr ? hpfRaw->load() : 75.0f;
    const float lpfHz = lpfRaw != nullptr ? lpfRaw->load() : 11500.0f;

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
    irLoaded.store(false);
    irConvolution.reset();
    {
        const juce::ScopedLock sl(irLock);
        currentIrFile = {};
        currentIrName = "No IR loaded";
    }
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
    auto* enRaw = apvts.getRawParameterValue("ir_en");
    const bool irEnabled = enRaw != nullptr && enRaw->load() > 0.5f;
    if (!irEnabled || !irLoaded.load() || buffer.getNumSamples() <= 0)
        return;

    updateIrFilters();

    auto* mixRaw = apvts.getRawParameterValue("ir_mix");
    auto* trimRaw = apvts.getRawParameterValue("ir_trim");
    const float mix = juce::jlimit(0.0f, 1.0f, (mixRaw != nullptr ? mixRaw->load() : 100.0f) * 0.01f);
    const float trimGain = juce::Decibels::decibelsToGain(trimRaw != nullptr ? trimRaw->load() : 0.0f);

    if (irDryBuffer.getNumChannels() != buffer.getNumChannels()
        || irDryBuffer.getNumSamples() < buffer.getNumSamples()) {
        irDryBuffer.setSize(buffer.getNumChannels(), buffer.getNumSamples(), false, false, true);
    }

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        irDryBuffer.copyFrom(ch, 0, buffer, ch, 0, buffer.getNumSamples());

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

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0)
        return;

    const int totalNumInputChannels = getTotalNumInputChannels();
    for (int i = totalNumInputChannels; i < numChannels; ++i)
        buffer.clear(i, 0, numSamples);

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const bool powerOn = loadF("power", 1.0f) >= 0.5f;
    if (!powerOn) {
        wahEnv *= 0.98f;
        psEnv *= 0.98f;
        applyIrStage(buffer);
        return;
    }

    const float sr = static_cast<float>(currentSampleRate > 0.0 ? currentSampleRate : 48000.0);

    const float grind       = juce::jlimit(0.0f, 1.0f, loadF("grind", 6.5f) * 0.1f);
    const float thump       = juce::jlimit(0.0f, 1.0f, loadF("thump", 6.0f) * 0.1f);
    const float bite        = juce::jlimit(0.0f, 1.0f, loadF("bite", 5.5f) * 0.1f);
    const float clank       = juce::jlimit(0.0f, 1.0f, loadF("clank", 5.0f) * 0.1f);
    const float midRoar     = juce::jlimit(0.0f, 1.0f, loadF("mid_roar", 4.5f) * 0.1f);
    const float tight       = juce::jlimit(0.0f, 1.0f, loadF("tight", 5.5f) * 0.1f);

    const float p9_db       = loadF("preamp_gain", 6.5f) * 3.0f;
    const float p10_db      = -12.0f + loadF("input_trim", 5.0f) * 2.4f;
    const float p11_head    = loadF("headroom", 4.5f) * 10.0f;
    const float p12_db      = -12.0f + loadF("bass", 6.0f) * 2.4f;
    const float p13_db      = -12.0f + loadF("mid", 4.0f) * 2.4f;
    const float p14_db      = -12.0f + loadF("treble", 6.0f) * 2.4f;
    const float presence    = juce::jlimit(0.0f, 1.0f, loadF("presence", 6.0f) * 0.1f);
    const float p16_db      = -12.0f + loadF("low_mid_cut", 5.5f) * 1.8f;
    const float gateThrDb   = -80.0f + loadF("gate_thr", 3.5f) * 6.0f;
    const float gateRelMs   = 10.0f + loadF("gate_rel", 2.5f) * 49.0f;
    const float p19_db      = -24.0f + loadF("output", 5.5f) * 3.0f;

    const int channelIdx    = static_cast<int>(std::lround(loadF("channel", 0.0f)));
    const bool boostOn      = loadF("boost_en", 1.0f) >= 0.5f;
    const int boostMode     = static_cast<int>(std::lround(loadF("boost_char", 3.0f)));
    const float boostDrive  = juce::jlimit(0.0f, 1.0f, loadF("boost_drv", 4.0f) * 0.1f);
    const float boostLevel  = db2lin(loadF("boost_lvl", 4.5f) * 1.8f);
    const float boostTone   = juce::jlimit(0.0f, 1.0f, loadF("boost_tone", 5.5f) * 0.1f);
    const float sagAmount   = juce::jlimit(0.0f, 1.0f, loadF("amp_sag", 4.5f) * 0.1f);
    const float airAmount   = juce::jlimit(0.0f, 1.0f, loadF("air", 4.5f) * 0.1f);
    const int atkStep       = juce::jlimit(0, 5, static_cast<int>(std::lround(loadF("atk_step", 2.0f))));

    const bool wahOn        = loadF("wah_en", 0.0f) >= 0.5f;
    const float wahSens     = juce::jlimit(0.0f, 1.0f, loadF("wah_sens", 6.5f) * 0.1f);
    const float wahPeak     = juce::jlimit(0.0f, 1.0f, loadF("wah_peak", 7.0f) * 0.1f);
    const float wahMix      = juce::jlimit(0.0f, 1.0f, loadF("wah_mix", 8.0f) * 0.1f);

    const bool octaveOn     = loadF("oct_en", 0.0f) >= 0.5f;
    const bool pitchDynOn   = loadF("ps_en", 0.0f) >= 0.5f;
    const float pitchSens   = juce::jlimit(0.0f, 1.0f, loadF("ps_sens", 7.0f) * 0.1f);
    const float pitchDepth  = juce::jlimit(0.0f, 1.0f, loadF("ps_depth", 6.5f) * 0.1f);

    const float inputGain   = db2lin(p10_db);
    const float preGain     = db2lin(p9_db) * 0.16f;
    const float outputGain  = db2lin(p19_db);
    const float headroom    = 1.65f - p11_head * 0.0065f;

    const float bassGain    = db2lin(p12_db);
    const float midGain     = db2lin(p13_db);
    const float trebleGain  = db2lin(p14_db);
    const float lowMidGain  = db2lin(p16_db);

    const float jWeight     = channelIdx == 0 ? 1.0f : 0.0f;
    const float rWeight     = channelIdx == 1 ? 1.0f : 0.0f;

    const float boostMix = 0.50f;
    const float boostLowCut = 0.55f;
    const float boostCompression = 0.35f;
    const float octaveMix = 0.24f;

    static constexpr std::array<float, 6> atkHzTable { 150.0f, 260.0f, 380.0f, 510.0f, 650.0f, 800.0f };
    const float atkHz = atkHzTable[static_cast<size_t>(atkStep)];

    const float hpC        = std::exp(-2.0f * kPi * 110.0f / sr);
    const float tightC     = std::exp(-2.0f * kPi * 125.0f / sr);
    const float boostLowC  = boostMode == 3
                               ? std::exp(-2.0f * kPi * atkHz / sr)
                               : std::exp(-2.0f * kPi * (90.0f + boostLowCut * 180.0f) / sr);
    const float boostMidC  = std::exp(-2.0f * kPi * 900.0f / sr);
    const float boostHighC = std::exp(-2.0f * kPi * 3500.0f / sr);

    const float bassC      = std::exp(-2.0f * kPi * 130.0f / sr);
    const float midLowC    = std::exp(-2.0f * kPi * 250.0f / sr);
    const float midHighC   = std::exp(-2.0f * kPi * 1800.0f / sr);
    const float low180C    = std::exp(-2.0f * kPi * 180.0f / sr);
    const float low450C    = std::exp(-2.0f * kPi * 450.0f / sr);
    const float biteLowC   = std::exp(-2.0f * kPi * 1800.0f / sr);
    const float biteHighC  = std::exp(-2.0f * kPi * 2600.0f / sr);
    const float edgeLowC   = std::exp(-2.0f * kPi * 3000.0f / sr);
    const float edgeHighC  = std::exp(-2.0f * kPi * 4500.0f / sr);
    const float airC       = std::exp(-2.0f * kPi * 6000.0f / sr);

    const float gateAttack  = std::exp(-1.0f / (0.003f * sr));
    const float gateRelease = std::exp(-1.0f / (std::max(1.0f, gateRelMs) * 0.001f * sr));
    const float gateOpen    = std::exp(-1.0f / (0.003f * sr));
    const float gateClose   = std::exp(-1.0f / (0.015f * sr));
    const float gateThrLin  = db2lin(gateThrDb);

    const float compAttack  = std::exp(-1.0f / (0.005f * sr));
    const float compRelease = std::exp(-1.0f / (0.100f * sr));
    const float sagAttack   = std::exp(-1.0f / (0.010f * sr));
    const float sagRelease  = std::exp(-1.0f / (0.140f * sr));

    const float rootDrive = 1.15f + grind * 0.75f;
    const float rageDrive = 1.25f + grind * 1.05f;

    const float wahDamp = juce::jlimit(0.11f, 0.55f, 0.42f - wahPeak * 0.28f);
    const float wahEnvAtt = std::exp(-1.0f / (std::max(0.001f, 0.014f - wahSens * 0.011f) * sr));
    const float wahEnvRel = std::exp(-1.0f / (std::max(0.025f, 0.240f - wahSens * 0.140f) * sr));

    const float psEnvAtt = std::exp(-1.0f / (std::max(0.001f, 0.011f - pitchSens * 0.0085f) * sr));
    const float psEnvRel = std::exp(-1.0f / (std::max(0.020f, 0.190f - pitchSens * 0.115f) * sr));

    constexpr int octWin = 2048;
    constexpr int psWin  = 1536;
    const float octRate  = (1.0f - 0.5f) / static_cast<float>(octWin);

    float* chPtrs[2] {
        buffer.getWritePointer(0),
        numChannels > 1 ? buffer.getWritePointer(1) : nullptr
    };

    for (int i = 0; i < numSamples; ++i) {
        float s[2] {
            chPtrs[0][i] * inputGain,
            chPtrs[1] != nullptr ? chPtrs[1][i] * inputGain : chPtrs[0][i] * inputGain
        };

        // Dynamic pitch shifter
        if (pitchDynOn) {
            const float psDet = std::max(std::abs(s[0]), std::abs(s[1])) * (1.1f + pitchSens * 5.2f);
            psEnv = psDet > psEnv
                        ? (psEnv * psEnvAtt + psDet * (1.0f - psEnvAtt))
                        : (psEnv * psEnvRel + psDet * (1.0f - psEnvRel));
            const float psNorm = juce::jlimit(0.0f, 1.0f, psEnv);
            const float psHardness = std::pow(psNorm, 0.65f) * pitchDepth;
            const float psSemi = -psHardness * 12.0f;
            const float psRatio = std::pow(2.0f, psSemi / 12.0f);
            const float psRate = (1.0f - psRatio) / static_cast<float>(psWin);
            const float psBlend = std::min(0.85f, psHardness * 0.85f);

            for (int c = 0; c < 2; ++c) {
                auto& st = chState[static_cast<size_t>(c)];
                st.psBuf[static_cast<size_t>(st.psWrite)] = s[c];

                const float ph1 = st.psPhase;
                float ph2 = ph1 + 0.5f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;

                const float w1 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph1));
                const float w2 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph2));

                const float psOut = readInterp(st.psBuf, static_cast<float>(st.psWrite) - ph1 * psWin) * w1
                                  + readInterp(st.psBuf, static_cast<float>(st.psWrite) - ph2 * psWin) * w2;
                const float satPs = softSat(psOut * (1.0f + psHardness * 2.2f));
                s[c] = s[c] * (1.0f - psBlend) + satPs * psBlend;

                st.psPhase += psRate;
                while (st.psPhase < 0.0f) st.psPhase += 1.0f;
                while (st.psPhase >= 1.0f) st.psPhase -= 1.0f;
                st.psWrite = (st.psWrite + 1) % ChannelState::psBufSize;
            }
        } else {
            psEnv *= 0.98f;
        }

        // Octave (-12 st)
        if (octaveOn) {
            for (int c = 0; c < 2; ++c) {
                auto& st = chState[static_cast<size_t>(c)];
                st.octBuf[static_cast<size_t>(st.octWrite)] = s[c];

                const float ph1 = st.octPhase;
                float ph2 = ph1 + 0.5f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;

                const float w1 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph1));
                const float w2 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph2));

                const float octOut = readInterp(st.octBuf, static_cast<float>(st.octWrite) - ph1 * octWin) * w1
                                   + readInterp(st.octBuf, static_cast<float>(st.octWrite) - ph2 * octWin) * w2;
                s[c] = s[c] * (1.0f - octaveMix) + octOut * octaveMix;

                st.octPhase += octRate;
                while (st.octPhase < 0.0f) st.octPhase += 1.0f;
                while (st.octPhase >= 1.0f) st.octPhase -= 1.0f;
                st.octWrite = (st.octWrite + 1) % ChannelState::octBufSize;
            }
        }

        // Gate
        const float det = std::max(std::abs(s[0]), std::abs(s[1]));
        gateEnv = det > gateEnv
                      ? (gateEnv * gateAttack + det * (1.0f - gateAttack))
                      : (gateEnv * gateRelease + det * (1.0f - gateRelease));
        gateGain = gateEnv > gateThrLin
                       ? (gateGain * gateOpen + (1.0f - gateOpen))
                       : (gateGain * gateClose);
        s[0] *= gateGain;
        s[1] *= gateGain;

        // Input HPF 110 Hz + Auto-wah + Boost + Tight + Preamp + Dual Sat + EQ
        float wahFreq = 420.0f;
        float wahF = 0.0f;
        if (wahOn) {
            const float wDet = std::max(std::abs(s[0]), std::abs(s[1])) * (1.2f + wahSens * 4.5f);
            wahEnv = wDet > wahEnv
                         ? (wahEnv * wahEnvAtt + wDet * (1.0f - wahEnvAtt))
                         : (wahEnv * wahEnvRel + wDet * (1.0f - wahEnvRel));
            const float wahNorm = juce::jlimit(0.0f, 1.0f, wahEnv);
            wahFreq = 420.0f + std::pow(wahNorm, 0.72f) * 2130.0f;
            wahF = 2.0f * std::sin(kPi * std::min(wahFreq, sr * 0.35f) / sr);
        } else {
            wahEnv *= 0.98f;
        }

        const float driveAmount = 1.0f + boostDrive * 3.0f;

        for (int c = 0; c < 2; ++c) {
            auto& st = chState[static_cast<size_t>(c)];
            float x = s[c];

            st.hp = st.hp * hpC + x * (1.0f - hpC);
            x -= st.hp;

            if (wahOn) {
                st.wahHp = x - st.wahLp - wahDamp * st.wahBp;
                st.wahBp += wahF * st.wahHp;
                st.wahLp += wahF * st.wahBp;
                const float wahOut = softSat(st.wahBp * (2.2f + wahPeak * 2.4f));
                x = x * (1.0f - wahMix) + wahOut * wahMix;
            }

            if (boostOn) {
                const float dryB = x;
                st.boostLow  = st.boostLow * boostLowC + x * (1.0f - boostLowC);
                st.boostMid  = st.boostMid * boostMidC + x * (1.0f - boostMidC);
                st.boostHigh = st.boostHigh * boostHighC + x * (1.0f - boostHighC);

                float shape = x;
                if (boostMode == 0)
                    shape = x - st.boostLow * 0.65f + (st.boostMid - st.boostLow) * 0.45f;
                else if (boostMode == 1)
                    shape = x - st.boostLow * 0.40f + (st.boostHigh - st.boostMid) * 0.25f;
                else if (boostMode == 2)
                    shape = x - st.boostLow * 0.75f + (st.boostHigh - st.boostMid) * 0.40f;
                else
                    shape = (x - st.boostLow * 0.92f) + (st.boostHigh - st.boostMid) * (0.25f + boostTone * 0.45f);

                const float boosted = boostSat(shape, boostMode, driveAmount, boostTone) * boostLevel;
                x = dryB * (1.0f - boostMix) + boosted * boostMix;
            }

            st.tight = st.tight * tightC + x * (1.0f - tightC);
            x -= st.tight * tight * 0.68f;

            x *= preGain * headroom;

            float rootX = rootsSat(x * rootDrive);
            rootX = rootsSat(rootX * 1.45f);
            float rageX = rageSat(x * rageDrive);
            rageX = rageSat(rageX * 1.25f);
            x = rootX * jWeight + rageX * rWeight;

            s[c] = x;
        }

        // Sag & boost compression
        const float sagDet = std::max(std::abs(s[0]), std::abs(s[1]));
        sagEnv = sagDet > sagEnv
                     ? (sagEnv * sagAttack + sagDet * (1.0f - sagAttack))
                     : (sagEnv * sagRelease + sagDet * (1.0f - sagRelease));
        const float sagGain = 1.0f - sagAmount * 0.20f * sagEnv / (sagEnv + 0.5f);

        const float compDet = std::max(std::abs(s[0]), std::abs(s[1]));
        compEnv = compDet > compEnv
                      ? (compEnv * compAttack + compDet * (1.0f - compAttack))
                      : (compEnv * compRelease + compDet * (1.0f - compRelease));
        const float compGain = 1.0f - boostCompression * 0.20f * compEnv / (compEnv + 0.5f);

        s[0] *= sagGain * compGain;
        s[1] *= sagGain * compGain;

        // Post-EQ & voicing
        for (int c = 0; c < 2; ++c) {
            auto& st = chState[static_cast<size_t>(c)];
            float x = s[c];

            st.low180 = st.low180 * low180C + x * (1.0f - low180C);
            st.low450 = st.low450 * low450C + x * (1.0f - low450C);
            x += (st.low450 - st.low180) * (lowMidGain - 1.0f);

            st.bass = st.bass * bassC + x * (1.0f - bassC);
            x += st.bass * (bassGain - 1.0f);

            st.midLow = st.midLow * midLowC + x * (1.0f - midLowC);
            st.midHigh = st.midHigh * midHighC + x * (1.0f - midHighC);
            const float midBand = st.midHigh - st.midLow;
            x += midBand * (midGain - 1.0f);
            x += (x - st.midHigh) * (trebleGain - 1.0f);

            x += midBand * midRoar * 0.65f;
            x += st.bass * thump * 0.32f;

            st.biteLow = st.biteLow * biteLowC + x * (1.0f - biteLowC);
            st.biteHigh = st.biteHigh * biteHighC + x * (1.0f - biteHighC);
            x += (st.biteHigh - st.biteLow) * bite * 0.90f;

            st.edgeLow = st.edgeLow * edgeLowC + x * (1.0f - edgeLowC);
            st.edgeHigh = st.edgeHigh * edgeHighC + x * (1.0f - edgeHighC);
            x += (st.edgeHigh - st.edgeLow) * clank * 0.95f;

            st.air = st.air * airC + x * (1.0f - airC);
            x += (x - st.air) * presence * 0.55f;
            x += (x - st.air) * airAmount * 0.45f;

            x *= outputGain;
            chPtrs[c][i] = x;
            if (c == 0 && chPtrs[1] == nullptr)
                break;
        }
    }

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
