#include "PluginProcessor.h"
#if ROOTS96_HAS_BINARY_ASSETS
#include <BinaryData.h>
#endif
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kTwoPi = 6.28318530717958647692f;

float dbToGain(float db) noexcept {
    return std::pow(10.0f, db * 0.05f);
}

float clamp01(float v) noexcept {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

float softSat(float x, float drive) noexcept {
    const float k = juce::jlimit(0.1f, 12.0f, drive);
    return std::tanh(x * k) / std::tanh(k);
}

float getParamValue(const juce::AudioProcessorValueTreeState& apvts, const char* id, float fallback) noexcept {
    auto* raw = apvts.getRawParameterValue(id);
    return raw != nullptr ? raw->load() : fallback;
}

int getChoiceValue(const juce::AudioProcessorValueTreeState& apvts, const char* id, int fallback) noexcept {
    auto* raw = apvts.getRawParameterValue(id);
    return raw != nullptr ? juce::roundToInt(raw->load()) : fallback;
}

void setChoiceParamIndex(juce::AudioProcessorValueTreeState& apvts, const char* paramId, int index) {
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(paramId))) {
        const int clamped = juce::jlimit(0, choice->choices.size() - 1, index);
        const float norm = choice->convertTo0to1(static_cast<float>(clamped));
        choice->beginChangeGesture();
        choice->setValueNotifyingHost(norm);
        choice->endChangeGesture();
    }
}

void writeStereoSample(juce::AudioBuffer<float>& buffer, int sampleIdx, float left, float right) noexcept {
    const int numChannels = buffer.getNumChannels();
    if (numChannels <= 0)
        return;

    const float l = juce::jlimit(-4.0f, 4.0f, left);
    const float r = juce::jlimit(-4.0f, 4.0f, right);

    buffer.setSample(0, sampleIdx, l);
    if (numChannels > 1)
        buffer.setSample(1, sampleIdx, r);
    for (int ch = 2; ch < numChannels; ++ch)
        buffer.setSample(ch, sampleIdx, 0.5f * (l + r));
}
} // namespace

Roots96AudioProcessor::Roots96AudioProcessor()
    : AudioProcessor(BusesProperties()
#if !JucePlugin_IsMidiEffect
#if !JucePlugin_IsSynth
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
                         ),
      apvts(*this, nullptr, "Parameters", buildParameterLayout()) {
#if ROOTS96_HAS_BINARY_ASSETS
    // Load the bundled cabinet IR for every fresh plugin instance.
    // User-loaded IRs can still replace it through loadImpulseResponse().
    loadImpulseResponseFromMemory(
        Roots96BinaryData::roots96_default_ir_wav,
        Roots96BinaryData::roots96_default_ir_wavSize,
        "roots96_default_ir.wav");
#endif
}

Roots96AudioProcessor::~Roots96AudioProcessor() = default;

const juce::String Roots96AudioProcessor::getName() const {
    return JucePlugin_Name;
}

bool Roots96AudioProcessor::acceptsMidi() const {
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool Roots96AudioProcessor::producesMidi() const {
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool Roots96AudioProcessor::isMidiEffect() const {
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double Roots96AudioProcessor::getTailLengthSeconds() const {
    return 0.5;
}

int Roots96AudioProcessor::getNumPrograms() {
    return 1;
}

int Roots96AudioProcessor::getCurrentProgram() {
    return 0;
}

void Roots96AudioProcessor::setCurrentProgram(int index) {
    juce::ignoreUnused(index);
}

const juce::String Roots96AudioProcessor::getProgramName(int index) {
    juce::ignoreUnused(index);
    return {};
}

void Roots96AudioProcessor::changeProgramName(int index, const juce::String& newName) {
    juce::ignoreUnused(index, newName);
}

juce::AudioProcessorValueTreeState::ParameterLayout Roots96AudioProcessor::buildParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto addFloat = [&](const char* id, const char* name, float minV, float maxV, float defV) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name,
            juce::NormalisableRange<float>(minV, maxV, 0.01f), defV));
    };

    auto addChoice = [&](const char* id, const char* name, const juce::StringArray& choices, int defIdx) {
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ id, 1 }, name, choices, defIdx));
    };

    addChoice("power", "Power", { "OFF", "ON" }, 1);
    addChoice("channel", "Channel", { "JUNGLE", "RAGE", "THALL" }, 0);
    addChoice("thall_en", "Thall Mode", { "OFF", "ON" }, 0);

    addFloat("input_trim", "Input Trim", 0.0f, 10.0f, 5.0f);
    addFloat("preamp_gain", "Preamp Gain", 0.0f, 10.0f, 6.5f);
    addFloat("headroom", "Headroom", 0.0f, 10.0f, 4.5f);
    addFloat("grind", "Grind", 0.0f, 10.0f, 6.5f);
    addFloat("thump", "Thump", 0.0f, 10.0f, 6.0f);
    addFloat("bite", "Bite", 0.0f, 10.0f, 5.5f);
    addFloat("clank", "Clank", 0.0f, 10.0f, 5.0f);
    addFloat("mid_roar", "Mid Roar", 0.0f, 10.0f, 4.5f);
    addFloat("tight", "Tight", 0.0f, 10.0f, 5.5f);
    addFloat("amp_sag", "Amp Sag", 0.0f, 10.0f, 4.5f);
    addFloat("air", "Air", 0.0f, 10.0f, 4.5f);
    addFloat("output", "Output", 0.0f, 10.0f, 5.5f);

    addFloat("bass", "Bass", 0.0f, 10.0f, 6.0f);
    addFloat("mid", "Mid", 0.0f, 10.0f, 4.0f);
    addFloat("treble", "Treble", 0.0f, 10.0f, 6.0f);
    addFloat("presence", "Presence", 0.0f, 10.0f, 6.0f);
    addFloat("low_mid_cut", "Low Mid Cut", 0.0f, 10.0f, 5.5f);
    addFloat("gate_thr", "Gate Threshold", 0.0f, 10.0f, 3.5f);
    addFloat("gate_rel", "Gate Release", 0.0f, 10.0f, 2.5f);

    addChoice("boost_en", "Boost Enable", { "OFF", "ON" }, 1);
    addChoice("boost_char", "Boost Character", { "CLEAN", "TS", "GRIND", "BRUTAL", "FUZZ" }, 3);
    addChoice("boost_fuzz", "Fuzz Mode", { "OFF", "ON" }, 0);
    addChoice("atk_step", "Attack Step", { "SLOW", "MED", "FAST", "ULTRA", "INSANE" }, 2);
    addFloat("boost_drv", "Boost Drive", 0.0f, 10.0f, 4.0f);
    addFloat("boost_lvl", "Boost Level", 0.0f, 10.0f, 4.5f);
    addFloat("boost_tone", "Boost Tone", 0.0f, 10.0f, 10.0f);

    addChoice("wah_en", "Auto-Wah", { "OFF", "ON" }, 0);
    addFloat("wah_sens", "Wah Sens", 0.0f, 10.0f, 6.5f);
    addFloat("wah_peak", "Wah Peak", 0.0f, 10.0f, 7.0f);
    addFloat("wah_mix", "Wah Mix", 0.0f, 10.0f, 8.0f);

    addChoice("oct_en", "Octave", { "OFF", "ON" }, 0);
    addChoice("ps_en", "Pitch Shift", { "OFF", "ON" }, 0);
    addFloat("ps_sens", "Pitch Sens", 0.0f, 10.0f, 7.0f);
    addFloat("ps_depth", "Pitch Depth", 0.0f, 10.0f, 6.5f);

    addChoice("chaos_en", "Chaos Enable", { "OFF", "ON" }, 0);
    addFloat("chaos_panic", "Chaos Panic", 0.0f, 10.0f, 0.0f);
    addFloat("chaos_amount", "Chaos Amount", 0.0f, 10.0f, 0.0f);
    addFloat("chaos_speed", "Chaos Speed", 0.0f, 10.0f, 2.5f);
    addFloat("chaos_rise", "Chaos Rise", 0.0f, 10.0f, 1.0f);
    addChoice("chaos_oct", "Chaos Octave", { "OFF", "+1 OCT", "+2 OCT" }, 0);
    addFloat("chaos_mix", "Chaos Mix", 0.0f, 100.0f, 100.0f);
    addFloat("chaos_out", "Chaos Out", -12.0f, 12.0f, 0.0f);

    addChoice("prefx_phaser_en", "Phaser", { "OFF", "ON" }, 0);
    addFloat("prefx_phaser_rate", "Phaser Rate", 0.0f, 10.0f, 2.2f);
    addFloat("prefx_phaser_fb", "Phaser Res", 0.0f, 10.0f, 5.5f);
    addFloat("prefx_phaser_mix", "Phaser Mix", 0.0f, 10.0f, 5.5f);

    addChoice("prefx_flanger_en", "Flanger", { "OFF", "ON" }, 0);
    addFloat("prefx_flanger_rate", "Flanger Rate", 0.0f, 10.0f, 1.8f);
    addFloat("prefx_flanger_fb", "Flanger FB", 0.0f, 10.0f, 5.0f);
    addFloat("prefx_flanger_mix", "Flanger Mix", 0.0f, 10.0f, 4.5f);

    addChoice("ir_en", "Cab IR", { "OFF", "ON" }, 0);
    addFloat("ir_mix", "IR Mix", 0.0f, 10.0f, 10.0f);
    addFloat("ir_trim", "IR Trim", 0.0f, 10.0f, 5.0f);

    addChoice("postfx_rev_en", "Room Reverb", { "OFF", "ON" }, 0);
    addFloat("postfx_rev_mix", "Room Mix", 0.0f, 10.0f, 2.5f);
    addChoice("postfx_shimmer_en", "Shimmer", { "OFF", "ON" }, 0);
    addFloat("postfx_shimmer_mix", "Shimmer Mix", 0.0f, 10.0f, 3.5f);
    addChoice("postfx_dly_en", "H-Delay", { "OFF", "ON" }, 0);
    addFloat("postfx_dly_time", "Delay Time", 40.0f, 1200.0f, 380.0f);
    addFloat("postfx_dly_fb", "Delay FB", 0.0f, 10.0f, 4.2f);
    addFloat("postfx_dly_analog", "Analog", 0.0f, 10.0f, 5.0f);
    addFloat("postfx_dly_mix", "Delay Mix", 0.0f, 10.0f, 2.8f);

    return { params.begin(), params.end() };
}

void Roots96AudioProcessor::resetDspState() {
    // Keep reset allocation-free and avoid constructing the ~1.2 MB PostFxState
    // temporary on the caller's stack. prepareToPlay() may be called from a
    // host-managed thread with a comparatively small stack (notably in REAPER).
    preFxState = PreFxState {};

    postFxState.dlyL.fill(0.0f);
    postFxState.dlyR.fill(0.0f);
    postFxState.dlyWr = 0;
    postFxState.dlyLpL = postFxState.dlyLpR = 0.0f;
    postFxState.dlyHpL = postFxState.dlyHpR = 0.0f;
    postFxState.dlyModPhase = 0.0f;

    for (auto& channel : postFxState.combL)
        channel.fill(0.0f);
    for (auto& channel : postFxState.combR)
        channel.fill(0.0f);
    postFxState.combIdxL.fill(0);
    postFxState.combIdxR.fill(0);
    postFxState.revLpL = postFxState.revLpR = 0.0f;

    postFxState.shimBufL.fill(0.0f);
    postFxState.shimBufR.fill(0.0f);
    postFxState.shimWr = 0;
    postFxState.shimPhase = 0.0f;
    postFxState.shimLpL = postFxState.shimLpR = 0.0f;

    chaosPhase = 0.0f;
    chaosEnv = 0.0f;
    chaosPitchPhase = 0.0f;
    chaosDelayL.fill(0.0f);
    chaosDelayR.fill(0.0f);
    chaosDelayWr = 0;

    gateEnv = 0.0f;
    wahEnv = 0.0f;
    wahBpL = wahBpR = 0.0f;
    wahLpL = wahLpR = 0.0f;
    ampLpL = ampLpR = 0.0f;
    ampHpL = ampHpR = 0.0f;
}

void Roots96AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = sampleRate > 1000.0 ? sampleRate : 48000.0;
    currentBlockSize = juce::jmax(1, samplesPerBlock);

    juce::dsp::ProcessSpec spec {
        currentSampleRate,
        static_cast<juce::uint32>(currentBlockSize),
        static_cast<juce::uint32>(juce::jmax(1, getTotalNumOutputChannels()))
    };
    inputGain.prepare(spec);
    outputGain.prepare(spec);
    inputGain.setRampDurationSeconds(0.01);
    outputGain.setRampDurationSeconds(0.01);

    tunerRing.fill(0.0f);
    tunerWritePos.store(0, std::memory_order_relaxed);
    irReadPos = 0;

    resetDspState();
}

void Roots96AudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool Roots96AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
#if !JucePlugin_IsSynth
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (!layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainInputChannelSet() != layouts.getMainOutputChannelSet())
        return false;
#endif
    return true;
#endif
}
#endif

void Roots96AudioProcessor::loadImpulseResponse(const juce::File& file) {
    if (!file.existsAsFile())
        return;

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader != nullptr)
        loadImpulseResponseFromReader(*reader, file.getFileName());
}

void Roots96AudioProcessor::loadImpulseResponseFromMemory(
    const void* data, int dataSize, const juce::String& displayName) {
    if (data == nullptr || dataSize <= 0)
        return;

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    auto stream = std::make_unique<juce::MemoryInputStream>(data, static_cast<size_t>(dataSize), false);
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(std::move(stream)));
    if (reader != nullptr)
        loadImpulseResponseFromReader(*reader, displayName);
}

void Roots96AudioProcessor::loadImpulseResponseFromReader(
    juce::AudioFormatReader& reader, const juce::String& displayName) {
    const int numSamples = static_cast<int>(juce::jmin<juce::int64>(reader.lengthInSamples, 65536));
    if (numSamples <= 0)
        return;

    juce::AudioBuffer<float> temp(juce::jmax(1, static_cast<int>(reader.numChannels)), numSamples);
    if (!reader.read(&temp, 0, numSamples, 0, true, true))
        return;

    float peak = 0.0001f;
    for (int ch = 0; ch < temp.getNumChannels(); ++ch) {
        const float* p = temp.getReadPointer(ch);
        for (int i = 0; i < numSamples; ++i)
            peak = juce::jmax(peak, std::abs(p[i]));
    }
    const float norm = 0.75f / peak;

    const float* lSrc = temp.getReadPointer(0);
    const float* rSrc = temp.getNumChannels() > 1 ? temp.getReadPointer(1) : lSrc;

    {
        const juce::SpinLock::ScopedLockType lock(irLock);
        irBufferL.resize(static_cast<size_t>(numSamples));
        irBufferR.resize(static_cast<size_t>(numSamples));
        for (int i = 0; i < numSamples; ++i) {
            irBufferL[static_cast<size_t>(i)] = lSrc[i] * norm;
            irBufferR[static_cast<size_t>(i)] = rSrc[i] * norm;
        }
        irReadPos = 0;
        currentIrName = displayName;
        irLoaded.store(true, std::memory_order_release);
    }

    setChoiceParamIndex(apvts, "ir_en", 1);
}

void Roots96AudioProcessor::clearImpulseResponse() {
    const juce::SpinLock::ScopedLockType lock(irLock);
    irLoaded.store(false, std::memory_order_release);
    irBufferL.clear();
    irBufferR.clear();
    irReadPos = 0;
    currentIrName = "NO IR LOADED";
}

bool Roots96AudioProcessor::hasImpulseResponse() const noexcept {
    return irLoaded.load(std::memory_order_acquire);
}

juce::String Roots96AudioProcessor::getCurrentIrName() const {
    const juce::SpinLock::ScopedLockType lock(irLock);
    return currentIrName;
}

void Roots96AudioProcessor::copyTunerSamples(float* dest, int numSamples) const noexcept {
    if (dest == nullptr || numSamples <= 0)
        return;

    const int ringSize = static_cast<int>(tunerRing.size());
    const int n = juce::jmin(numSamples, ringSize);
    const int wr = tunerWritePos.load(std::memory_order_acquire);
    const int start = (wr - n + ringSize) % ringSize;

    for (int i = 0; i < n; ++i) {
        const int idx = (start + i) % ringSize;
        dest[i] = tunerRing[static_cast<size_t>(idx)];
    }
}

void Roots96AudioProcessor::applyPreFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const float sr = static_cast<float>(currentSampleRate);
    const bool phaserEn = getChoiceValue(apvts, "prefx_phaser_en", 0) > 0;
    const float phaserRate01 = clamp01(getParamValue(apvts, "prefx_phaser_rate", 2.2f) * 0.1f);
    const float phaserFb01 = clamp01(getParamValue(apvts, "prefx_phaser_fb", 5.5f) * 0.1f);
    const float phaserMix01 = clamp01(getParamValue(apvts, "prefx_phaser_mix", 5.5f) * 0.1f);

    const bool flangerEn = getChoiceValue(apvts, "prefx_flanger_en", 0) > 0;
    const float flangerRate01 = clamp01(getParamValue(apvts, "prefx_flanger_rate", 1.8f) * 0.1f);
    const float flangerFb01 = clamp01(getParamValue(apvts, "prefx_flanger_fb", 5.0f) * 0.1f);
    const float flangerMix01 = clamp01(getParamValue(apvts, "prefx_flanger_mix", 4.5f) * 0.1f);

    const float phInc = (0.15f + phaserRate01 * 5.5f) / sr;
    const float flInc = (0.12f + flangerRate01 * 4.5f) / sr;

    for (int i = 0; i < numSamples; ++i) {
        float xL = buffer.getSample(0, i);
        float xR = numChannels > 1 ? buffer.getSample(1, i) : xL;

        preFxState.phaserPhase += phInc;
        if (preFxState.phaserPhase >= 1.0f)
            preFxState.phaserPhase -= 1.0f;

        if (phaserEn && phaserMix01 > 0.001f) {
            const float mod = 0.5f + 0.5f * std::sin(kTwoPi * preFxState.phaserPhase);
            const float fbAmt = phaserFb01 * 0.65f;
            float yL = xL + preFxState.phaserFbL * fbAmt;
            float yR = xR + preFxState.phaserFbR * fbAmt;

            for (int s = 0; s < 6; ++s) {
                const float g = 0.25f + mod * 0.55f + static_cast<float>(s) * 0.02f;
                const float nextL = -g * yL + preFxState.phaserApL[static_cast<size_t>(s)];
                preFxState.phaserApL[static_cast<size_t>(s)] = yL + g * nextL;
                yL = nextL;

                const float nextR = -g * yR + preFxState.phaserApR[static_cast<size_t>(s)];
                preFxState.phaserApR[static_cast<size_t>(s)] = yR + g * nextR;
                yR = nextR;
            }

            preFxState.phaserFbL = softSat(yL, 1.5f);
            preFxState.phaserFbR = softSat(yR, 1.5f);
            xL = xL * (1.0f - phaserMix01) + (xL * 0.5f + yL * 0.5f) * phaserMix01;
            xR = xR * (1.0f - phaserMix01) + (xR * 0.5f + yR * 0.5f) * phaserMix01;
        }

        preFxState.flangerPhase += flInc;
        if (preFxState.flangerPhase >= 1.0f)
            preFxState.flangerPhase -= 1.0f;

        const float flMod = 0.5f + 0.5f * std::sin(kTwoPi * preFxState.flangerPhase);
        const float delaySamp = 12.0f + flMod * (sr * 0.0045f);
        const int rdIdx = (preFxState.flangerWr - juce::roundToInt(delaySamp)) & PreFxState::kDelayMask;
        const float dL = preFxState.flangerBufL[static_cast<size_t>(rdIdx)];
        const float dR = preFxState.flangerBufR[static_cast<size_t>(rdIdx)];

        preFxState.flangerBufL[static_cast<size_t>(preFxState.flangerWr)] =
            softSat(xL + dL * flangerFb01 * 0.65f, 1.5f);
        preFxState.flangerBufR[static_cast<size_t>(preFxState.flangerWr)] =
            softSat(xR + dR * flangerFb01 * 0.65f, 1.5f);
        preFxState.flangerWr = (preFxState.flangerWr + 1) & PreFxState::kDelayMask;

        if (flangerEn && flangerMix01 > 0.001f) {
            xL = xL * (1.0f - flangerMix01) + (xL * 0.65f + dL * 0.65f) * flangerMix01;
            xR = xR * (1.0f - flangerMix01) + (xR * 0.65f + dR * 0.65f) * flangerMix01;
        }

        writeStereoSample(buffer, i, xL, xR);
    }
}

void Roots96AudioProcessor::applyChaosStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const bool chaosEn = getChoiceValue(apvts, "chaos_en", 0) > 0;
    const float panic01 = clamp01(getParamValue(apvts, "chaos_panic", 0.0f) * 0.1f);
    const float amt01 = clamp01(getParamValue(apvts, "chaos_amount", 0.0f) * 0.1f);
    const float spd01 = clamp01(getParamValue(apvts, "chaos_speed", 2.5f) * 0.1f);
    const float rise01 = clamp01(getParamValue(apvts, "chaos_rise", 1.0f) * 0.1f);
    const int octMode = getChoiceValue(apvts, "chaos_oct", 0);
    const float mix = clamp01(getParamValue(apvts, "chaos_mix", 100.0f) * 0.01f);
    const float outGain = dbToGain(getParamValue(apvts, "chaos_out", 0.0f));

    const float sr = static_cast<float>(currentSampleRate);
    const float inc = (0.25f + spd01 * 18.0f) / sr;
    constexpr int kChaosMask = 16383;

    for (int i = 0; i < numSamples; ++i) {
        const float inL = buffer.getSample(0, i);
        const float inR = numChannels > 1 ? buffer.getSample(1, i) : inL;

        chaosPhase += inc;
        if (chaosPhase >= 1.0f)
            chaosPhase -= 1.0f;

        const float envTarget = clamp01(0.5f * (std::abs(inL) + std::abs(inR)) * (1.5f + rise01 * 5.0f));
        chaosEnv += (envTarget - chaosEnv) * (0.002f + rise01 * 0.03f);

        chaosDelayL[static_cast<size_t>(chaosDelayWr)] = inL;
        chaosDelayR[static_cast<size_t>(chaosDelayWr)] = inR;
        chaosDelayWr = (chaosDelayWr + 1) & kChaosMask;

        if (!chaosEn || (amt01 <= 0.001f && panic01 <= 0.001f && octMode <= 0)) {
            writeStereoSample(buffer, i, inL, inR);
            continue;
        }

        const float modAmt = amt01 * 0.65f + panic01 * 0.85f;
        const float lfo = std::sin(kTwoPi * chaosPhase);
        const float tapDelay = 32.0f + (0.5f + 0.5f * lfo) * (sr * 0.015f) * (0.2f + panic01);
        const int rdIdx = (chaosDelayWr - juce::roundToInt(tapDelay)) & kChaosMask;

        float cL = softSat(inL * (1.0f + modAmt * 3.0f) + chaosDelayL[static_cast<size_t>(rdIdx)] * panic01 * 0.5f,
                           1.5f + panic01 * 6.0f);
        float cR = softSat(inR * (1.0f + modAmt * 3.0f) + chaosDelayR[static_cast<size_t>(rdIdx)] * panic01 * 0.5f,
                           1.5f + panic01 * 6.0f);

        if (octMode > 0) {
            const float mult = octMode == 1 ? 2.0f : 3.0f;
            chaosPitchPhase += (110.0f * mult) / sr;
            if (chaosPitchPhase >= 1.0f)
                chaosPitchPhase -= 1.0f;
            const float octSig = std::sin(kTwoPi * chaosPitchPhase) * chaosEnv * 0.28f;
            cL += octSig;
            cR -= octSig;
        }

        const float effMix = clamp01(mix * (0.25f + 0.75f * modAmt));
        const float outL = (inL * (1.0f - effMix) + cL * effMix) * outGain;
        const float outR = (inR * (1.0f - effMix) + cR * effMix) * outGain;
        writeStereoSample(buffer, i, outL, outR);
    }
}

void Roots96AudioProcessor::applyIrStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const bool irEn = getChoiceValue(apvts, "ir_en", 0) > 0;
    const float irMix01 = clamp01(getParamValue(apvts, "ir_mix", 10.0f) * 0.1f);
    const float irTrimGain = dbToGain((getParamValue(apvts, "ir_trim", 5.0f) - 5.0f) * 2.4f);

    if (!irEn || irMix01 <= 0.001f || !irLoaded.load(std::memory_order_acquire))
        return;

    const juce::SpinLock::ScopedLockType lock(irLock);
    const int irLen = static_cast<int>(juce::jmin(irBufferL.size(), irBufferR.size()));
    if (irLen <= 0)
        return;

    const int taps = juce::jmin(irLen, 512);
    for (int i = 0; i < numSamples; ++i) {
        const float inL = buffer.getSample(0, i);
        const float inR = numChannels > 1 ? buffer.getSample(1, i) : inL;

        chaosDelayL[static_cast<size_t>(chaosDelayWr)] = inL;
        chaosDelayR[static_cast<size_t>(chaosDelayWr)] = inR;

        double convL = 0.0;
        double convR = 0.0;
        for (int k = 0; k < taps; ++k) {
            const int idx = (chaosDelayWr - k) & 16383;
            convL += static_cast<double>(chaosDelayL[static_cast<size_t>(idx)])
                     * static_cast<double>(irBufferL[static_cast<size_t>(k)]);
            convR += static_cast<double>(chaosDelayR[static_cast<size_t>(idx)])
                     * static_cast<double>(irBufferR[static_cast<size_t>(k)]);
        }

        chaosDelayWr = (chaosDelayWr + 1) & 16383;
        irReadPos = (irReadPos + 1) % irLen;

        const float wetL = static_cast<float>(convL) * irTrimGain;
        const float wetR = static_cast<float>(convR) * irTrimGain;
        const float outL = inL * (1.0f - irMix01) + wetL * irMix01;
        const float outR = inR * (1.0f - irMix01) + wetR * irMix01;
        writeStereoSample(buffer, i, outL, outR);
    }
}

void Roots96AudioProcessor::applyPostFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const float sr = static_cast<float>(currentSampleRate);
    const bool revEn = getChoiceValue(apvts, "postfx_rev_en", 0) > 0;
    const float revMix01 = clamp01(getParamValue(apvts, "postfx_rev_mix", 2.5f) * 0.1f);
    const bool shimEn = getChoiceValue(apvts, "postfx_shimmer_en", 0) > 0;
    const float shimMix01 = clamp01(getParamValue(apvts, "postfx_shimmer_mix", 3.5f) * 0.1f);
    const bool dlyEn = getChoiceValue(apvts, "postfx_dly_en", 0) > 0;
    const float dlyMs = juce::jlimit(40.0f, 1200.0f, getParamValue(apvts, "postfx_dly_time", 380.0f));
    const float dlyFb01 = clamp01(getParamValue(apvts, "postfx_dly_fb", 4.2f) * 0.1f);
    const float dlyAnalog01 = clamp01(getParamValue(apvts, "postfx_dly_analog", 5.0f) * 0.1f);
    const float dlyMix01 = clamp01(getParamValue(apvts, "postfx_dly_mix", 2.8f) * 0.1f);

    const int dlySamples = juce::jlimit(1, PostFxState::kDelayMask,
                                       juce::roundToInt((dlyMs * 0.001f) * sr));

    for (int i = 0; i < numSamples; ++i) {
        float xL = buffer.getSample(0, i);
        float xR = numChannels > 1 ? buffer.getSample(1, i) : xL;

        if (revEn && revMix01 > 0.001f) {
            float combSumL = 0.0f;
            float combSumR = 0.0f;
            for (int c = 0; c < 4; ++c) {
                const size_t idx = static_cast<size_t>(c);
                const int lenL = juce::jmin(PostFxState::kCombLenL[idx], 2047);
                const int lenR = juce::jmin(PostFxState::kCombLenR[idx], 2047);

                const float outCL = postFxState.combL[idx][static_cast<size_t>(postFxState.combIdxL[idx])];
                const float outCR = postFxState.combR[idx][static_cast<size_t>(postFxState.combIdxR[idx])];

                postFxState.combL[idx][static_cast<size_t>(postFxState.combIdxL[idx])] = xL + outCL * 0.62f;
                postFxState.combR[idx][static_cast<size_t>(postFxState.combIdxR[idx])] = xR + outCR * 0.62f;

                postFxState.combIdxL[idx] = (postFxState.combIdxL[idx] + 1) % lenL;
                postFxState.combIdxR[idx] = (postFxState.combIdxR[idx] + 1) % lenR;

                combSumL += outCL;
                combSumR += outCR;
            }

            postFxState.revLpL += 0.25f * (combSumL * 0.25f - postFxState.revLpL);
            postFxState.revLpR += 0.25f * (combSumR * 0.25f - postFxState.revLpR);
            xL += postFxState.revLpL * revMix01 * 0.7f;
            xR += postFxState.revLpR * revMix01 * 0.7f;
        }

        postFxState.shimBufL[static_cast<size_t>(postFxState.shimWr)] = xL;
        postFxState.shimBufR[static_cast<size_t>(postFxState.shimWr)] = xR;
        if (shimEn && shimMix01 > 0.001f) {
            postFxState.shimPhase += 2.0f / sr;
            if (postFxState.shimPhase >= 1.0f)
                postFxState.shimPhase -= 1.0f;

            const int shDelay = 1200 + juce::roundToInt(800.0f * (0.5f + 0.5f * std::sin(kTwoPi * postFxState.shimPhase)));
            const int shIdx = (postFxState.shimWr - shDelay) & PostFxState::kShimmerMask;
            const float shL = postFxState.shimBufL[static_cast<size_t>(shIdx)];
            const float shR = postFxState.shimBufR[static_cast<size_t>(shIdx)];

            postFxState.shimLpL += 0.35f * (shL - postFxState.shimLpL);
            postFxState.shimLpR += 0.35f * (shR - postFxState.shimLpR);
            const float brightL = softSat((shL - postFxState.shimLpL) * 2.4f, 2.0f);
            const float brightR = softSat((shR - postFxState.shimLpR) * 2.4f, 2.0f);

            xL += brightL * shimMix01 * 0.65f;
            xR += brightR * shimMix01 * 0.65f;
        }
        postFxState.shimWr = (postFxState.shimWr + 1) & PostFxState::kShimmerMask;

        if (dlyEn && dlyMix01 > 0.001f) {
            const int rdIdx = (postFxState.dlyWr - dlySamples) & PostFxState::kDelayMask;
            float dL = postFxState.dlyL[static_cast<size_t>(rdIdx)];
            float dR = postFxState.dlyR[static_cast<size_t>(rdIdx)];

            const float lpCoeff = 0.75f - dlyAnalog01 * 0.55f;
            postFxState.dlyLpL += lpCoeff * (dL - postFxState.dlyLpL);
            postFxState.dlyLpR += lpCoeff * (dR - postFxState.dlyLpR);

            dL = softSat(postFxState.dlyLpL, 1.0f + dlyAnalog01 * 2.5f);
            dR = softSat(postFxState.dlyLpR, 1.0f + dlyAnalog01 * 2.5f);

            const float fbAmt = juce::jlimit(0.0f, 0.88f, dlyFb01 * 0.85f);
            postFxState.dlyL[static_cast<size_t>(postFxState.dlyWr)] = xL + dL * fbAmt;
            postFxState.dlyR[static_cast<size_t>(postFxState.dlyWr)] = xR + dR * fbAmt;
            postFxState.dlyWr = (postFxState.dlyWr + 1) & PostFxState::kDelayMask;

            xL = xL * (1.0f - dlyMix01 * 0.35f) + dL * dlyMix01 * 0.75f;
            xR = xR * (1.0f - dlyMix01 * 0.35f) + dR * dlyMix01 * 0.75f;
        }

        writeStereoSample(buffer, i, xL, xR);
    }
}

void Roots96AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const bool powerOn = getChoiceValue(apvts, "power", 1) > 0;
    const int ringSize = static_cast<int>(tunerRing.size());
    int wr = tunerWritePos.load(std::memory_order_relaxed);

    for (int i = 0; i < numSamples; ++i) {
        const float inL = buffer.getSample(0, i);
        const float inR = numChannels > 1 ? buffer.getSample(1, i) : inL;
        tunerRing[static_cast<size_t>(wr)] = 0.5f * (inL + inR);
        wr = (wr + 1) % ringSize;
    }
    tunerWritePos.store(wr, std::memory_order_release);

    if (!powerOn)
        return;

    const float sr = static_cast<float>(currentSampleRate);
    const int channelIdx = getChoiceValue(apvts, "channel", 0);
    const bool thallMode = (channelIdx == 2) || (getChoiceValue(apvts, "thall_en", 0) > 0);
    const bool rageMode = !thallMode && (channelIdx == 1);

    const float trim01 = clamp01(getParamValue(apvts, "input_trim", 5.0f) * 0.1f);
    const float gain01 = clamp01(getParamValue(apvts, "preamp_gain", 6.5f) * 0.1f);
    const float headroom01 = clamp01(getParamValue(apvts, "headroom", 4.5f) * 0.1f);
    const float grind01 = clamp01(getParamValue(apvts, "grind", 6.5f) * 0.1f);
    const float thump01 = clamp01(getParamValue(apvts, "thump", 6.0f) * 0.1f);
    const float bite01 = clamp01(getParamValue(apvts, "bite", 5.5f) * 0.1f);
    const float clank01 = clamp01(getParamValue(apvts, "clank", 5.0f) * 0.1f);
    const float roar01 = clamp01(getParamValue(apvts, "mid_roar", 4.5f) * 0.1f);
    const float tight01 = clamp01(getParamValue(apvts, "tight", 5.5f) * 0.1f);
    const float sag01 = clamp01(getParamValue(apvts, "amp_sag", 4.5f) * 0.1f);
    const float air01 = clamp01(getParamValue(apvts, "air", 4.5f) * 0.1f);
    const float out01 = clamp01(getParamValue(apvts, "output", 5.5f) * 0.1f);

    const float bass01 = clamp01(getParamValue(apvts, "bass", 6.0f) * 0.1f);
    const float mid01 = clamp01(getParamValue(apvts, "mid", 4.0f) * 0.1f);
    const float treb01 = clamp01(getParamValue(apvts, "treble", 6.0f) * 0.1f);
    const float pres01 = clamp01(getParamValue(apvts, "presence", 6.0f) * 0.1f);
    const float lowMidCut01 = clamp01(getParamValue(apvts, "low_mid_cut", 5.5f) * 0.1f);
    const float gateThr01 = clamp01(getParamValue(apvts, "gate_thr", 3.5f) * 0.1f);
    const float gateRel01 = clamp01(getParamValue(apvts, "gate_rel", 2.5f) * 0.1f);

    const bool boostEn = getChoiceValue(apvts, "boost_en", 1) > 0;
    const int boostChar = getChoiceValue(apvts, "boost_char", 3);
    const bool fuzzEn = (boostChar == 4) || (getChoiceValue(apvts, "boost_fuzz", 0) > 0);
    const int atkStep = getChoiceValue(apvts, "atk_step", 2);
    const float boostDrv01 = clamp01(getParamValue(apvts, "boost_drv", 4.0f) * 0.1f);
    const float boostLvl01 = clamp01(getParamValue(apvts, "boost_lvl", 4.5f) * 0.1f);
    const float boostTone01 = clamp01(getParamValue(apvts, "boost_tone", 10.0f) * 0.1f);

    const bool wahEn = getChoiceValue(apvts, "wah_en", 0) > 0;
    const float wahSens01 = clamp01(getParamValue(apvts, "wah_sens", 6.5f) * 0.1f);
    const float wahPeak01 = clamp01(getParamValue(apvts, "wah_peak", 7.0f) * 0.1f);
    const float wahMix01 = clamp01(getParamValue(apvts, "wah_mix", 8.0f) * 0.1f);

    const bool octEn = getChoiceValue(apvts, "oct_en", 0) > 0;
    const bool psEn = getChoiceValue(apvts, "ps_en", 0) > 0;
    const float psSens01 = clamp01(getParamValue(apvts, "ps_sens", 7.0f) * 0.1f);
    const float psDepth01 = clamp01(getParamValue(apvts, "ps_depth", 6.5f) * 0.1f);

    inputGain.setGainLinear(dbToGain((trim01 - 0.5f) * 24.0f));
    outputGain.setGainLinear(dbToGain((out01 - 0.5f) * 24.0f) * 0.85f);

    juce::dsp::AudioBlock<float> block(buffer);
    inputGain.process(juce::dsp::ProcessContextReplacing<float>(block));

    applyPreFxStage(buffer);

    const float gateThresh = gateThr01 * 0.08f;
    const float gateRelCoeff = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, sr * (0.01f + gateRel01 * 0.25f)));
    const float hpFreq = 45.0f + tight01 * 180.0f + (thallMode ? 25.0f : 0.0f);
    const float hpCoeff = 1.0f - std::exp(-kTwoPi * hpFreq / sr);
    const float lpFreq = 5200.0f + air01 * 11000.0f + pres01 * 2500.0f;
    const float lpCoeff = 1.0f - std::exp(-kTwoPi * lpFreq / sr);
    const float atkShape = 0.6f + static_cast<float>(atkStep) * 0.35f;
    const float baseDrive = (1.2f + gain01 * 9.5f)
                            * (rageMode ? 1.25f : (thallMode ? 1.35f : 1.0f))
                            * (1.0f + headroom01 * 0.35f);

    for (int i = 0; i < numSamples; ++i) {
        float xL = buffer.getSample(0, i);
        float xR = numChannels > 1 ? buffer.getSample(1, i) : xL;

        const float absPeak = juce::jmax(std::abs(xL), std::abs(xR));
        const float targetGate = absPeak > gateThresh ? 1.0f : 0.0f;
        if (targetGate > gateEnv)
            gateEnv += (targetGate - gateEnv) * 0.25f;
        else
            gateEnv += (targetGate - gateEnv) * gateRelCoeff;

        xL *= gateEnv;
        xR *= gateEnv;

        if (boostEn) {
            const float bDrive = 1.0f + boostDrv01 * 8.0f + (fuzzEn ? 5.5f : 0.0f);
            const float bTone = 0.25f + boostTone01 * 0.75f;
            float bL = softSat(xL * bDrive * atkShape, bDrive) * bTone;
            float bR = softSat(xR * bDrive * atkShape, bDrive) * bTone;
            if (fuzzEn) {
                bL = juce::jlimit(-0.85f, 0.85f, bL * 1.45f) + 0.22f * std::sin(bL * 9.0f);
                bR = juce::jlimit(-0.85f, 0.85f, bR * 1.45f) + 0.22f * std::sin(bR * 9.0f);
            }
            const float bMix = clamp01(0.25f + boostLvl01 * 0.75f);
            xL = xL * (1.0f - bMix) + bL * bMix;
            xR = xR * (1.0f - bMix) + bR * bMix;
        }

        const float monoIn = 0.5f * (xL + xR);
        wahEnv += (std::abs(monoIn) * (1.0f + wahSens01 * 6.0f) - wahEnv) * 0.02f;
        if (wahEn && wahMix01 > 0.001f) {
            const float wahCutoff = 280.0f + clamp01(wahEnv) * 2600.0f;
            const float f = juce::jlimit(0.01f, 0.45f, kTwoPi * wahCutoff / sr);
            const float q = 0.15f + (1.0f - wahPeak01 * 0.82f) * 0.5f;
            wahLpL += f * (xL - wahLpL);
            wahBpL += f * (xL - wahLpL - q * wahBpL);
            wahLpR += f * (xR - wahLpR);
            wahBpR += f * (xR - wahLpR - q * wahBpR);
            xL = xL * (1.0f - wahMix01) + wahBpL * (1.4f + wahPeak01 * 1.8f) * wahMix01;
            xR = xR * (1.0f - wahMix01) + wahBpR * (1.4f + wahPeak01 * 1.8f) * wahMix01;
        }

        if (octEn) {
            const float sub = std::sin(kTwoPi * (chaosPitchPhase * 0.5f)) * clamp01(std::abs(monoIn) * 4.0f) * 0.45f;
            xL += sub;
            xR += sub;
        }

        if (psEn && psDepth01 > 0.001f) {
            chaosPitchPhase += (140.0f + psSens01 * 420.0f) / sr;
            if (chaosPitchPhase >= 1.0f)
                chaosPitchPhase -= 1.0f;
            const float sh = std::sin(kTwoPi * chaosPitchPhase) * clamp01(std::abs(monoIn) * 3.5f) * psDepth01 * 0.35f;
            xL += sh;
            xR += sh;
        }

        const float sagScale = 1.0f - sag01 * clamp01(chaosEnv * 1.4f) * 0.45f;
        const float drive = baseDrive * sagScale * (1.0f + grind01 * 1.6f);

        float ampL = softSat(xL * drive, 2.2f + grind01 * 4.5f);
        float ampR = softSat(xR * drive, 2.2f + grind01 * 4.5f);

        ampHpL += hpCoeff * (ampL - ampHpL);
        ampHpR += hpCoeff * (ampR - ampHpR);
        ampL -= ampHpL;
        ampR -= ampHpR;

        const float toneBlend = (bass01 - 0.5f) * 0.35f + thump01 * 0.25f
                                + (mid01 - 0.5f) * 0.3f + roar01 * 0.25f
                                + (treb01 - 0.5f) * 0.3f + bite01 * 0.2f + clank01 * 0.2f
                                - lowMidCut01 * 0.35f + pres01 * 0.2f;

        ampLpL += lpCoeff * (ampL - ampLpL);
        ampLpR += lpCoeff * (ampR - ampLpR);

        writeStereoSample(buffer, i, ampLpL * (1.0f + toneBlend * 0.25f), ampLpR * (1.0f + toneBlend * 0.25f));
    }

    applyChaosStage(buffer);
    applyIrStage(buffer);
    applyPostFxStage(buffer);

    outputGain.process(juce::dsp::ProcessContextReplacing<float>(block));
}

bool Roots96AudioProcessor::hasEditor() const {
    return true;
}

juce::AudioProcessorEditor* Roots96AudioProcessor::createEditor() {
    return new Roots96AudioProcessorEditor(*this);
}

void Roots96AudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml != nullptr) {
        xml->setAttribute("currentIrName", getCurrentIrName());
        copyXmlToBinary(*xml, destData);
    }
}

void Roots96AudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
        const juce::String savedIr = xmlState->getStringAttribute("currentIrName");
        if (savedIr.isNotEmpty() && !hasImpulseResponse()) {
            const juce::SpinLock::ScopedLockType lock(irLock);
            currentIrName = savedIr;
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Roots96AudioProcessor();
}
