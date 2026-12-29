#include "PluginProcessor.h"
#include <BinaryData.h>
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kFxTwoPi = 6.28318530717958647692f;

inline float fxSoftSat(float x, float drive) noexcept {
    const float k = juce::jlimit(0.1f, 12.0f, drive);
    return std::tanh(x * k) / std::tanh(k);
}
inline float fxClamp01(float v) noexcept { return juce::jlimit(0.0f, 1.0f, v); }
inline float fxGetParam(const juce::AudioProcessorValueTreeState& state, const char* id, float fallback) noexcept {
    auto* raw = state.getRawParameterValue(id);
    return raw != nullptr ? raw->load() : fallback;
}
inline int fxGetChoice(const juce::AudioProcessorValueTreeState& state, const char* id, int fallback) noexcept {
    auto* raw = state.getRawParameterValue(id);
    return raw != nullptr ? juce::roundToInt(raw->load()) : fallback;
}
inline void fxWriteStereo(juce::AudioBuffer<float>& buffer, int index, float left, float right) noexcept {
    const int channels = buffer.getNumChannels();
    if (channels <= 0) return;
    buffer.setSample(0, index, juce::jlimit(-4.0f, 4.0f, left));
    if (channels > 1) buffer.setSample(1, index, juce::jlimit(-4.0f, 4.0f, right));
    for (int ch = 2; ch < channels; ++ch) buffer.setSample(ch, index, 0.5f * (left + right));
}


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
        juce::ParameterID{"channel", 1}, "CHANNEL",
        juce::StringArray{"JUNGLE", "RAGE", "THALL"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_en", 1}, "BOOST", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_char", 1}, "BOOST CHARACTER",
        juce::StringArray{"TUBE SCREAMER", "GRIND BOOSTER", "BRUTAL BOOST", "PRECISION DRIVE", "FAT FUZZ"}, 3));
    // Legacy/compat parameters kept for saved states and preset sync.
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"thall_en", 1}, "THALL CHANNEL", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_fuzz", 1}, "FAT FUZZ", juce::StringArray{"OFF", "ON"}, 0));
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
        juce::ParameterID{"ir_en", 1}, "IR ENABLE", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_mix", 1}, "IR MIX", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_trim", 1}, "IR TRIM", juce::NormalisableRange<float>(-18.0f, 12.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_hpf", 1}, "IR HPF", juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.45f), 75.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_lpf", 1}, "IR LPF", juce::NormalisableRange<float>(2500.0f, 20000.0f, 10.0f, 0.45f), 11500.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chaos_en", 1}, "CHAOS ENABLE", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_panic", 1}, "CHAOS PANIC", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_amount", 1}, "CHAOS", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_speed", 1}, "CHAOS SPEED", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 2.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_rise", 1}, "CHAOS RISE", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chaos_oct", 1}, "CHAOS OCTAVE", juce::StringArray{"OFF", "+1 OCT", "+2 OCT"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_mix", 1}, "CHAOS DRY/WET", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_out", 1}, "CHAOS OUTPUT", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));


    // V67 pre-effects (default OFF: transparent to the legacy amp tone).
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"prefx_phaser_en", 1}, "Phaser", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"prefx_phaser_rate", 1}, "Phaser Rate", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 2.2f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"prefx_phaser_fb", 1}, "Phaser Res", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"prefx_phaser_mix", 1}, "Phaser Mix", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.5f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"prefx_flanger_en", 1}, "Flanger", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"prefx_flanger_rate", 1}, "Flanger Rate", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 1.8f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"prefx_flanger_fb", 1}, "Flanger FB", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"prefx_flanger_mix", 1}, "Flanger Mix", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 4.5f));
    // V67 post-effects.
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"postfx_rev_en", 1}, "Room Reverb", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"postfx_rev_mix", 1}, "Room Mix", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 2.5f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"postfx_shimmer_en", 1}, "Shimmer", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"postfx_shimmer_mix", 1}, "Shimmer Mix", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 3.5f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"postfx_dly_en", 1}, "H-Delay", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"postfx_dly_time", 1}, "Delay Time", juce::NormalisableRange<float>(40.0f, 1200.0f, 0.1f), 380.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"postfx_dly_fb", 1}, "Delay FB", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 4.2f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"postfx_dly_analog", 1}, "Analog", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"postfx_dly_mix", 1}, "Delay Mix", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 2.8f));

    return { params.begin(), params.end() };
}
} // namespace

Roots96AudioProcessor::Roots96AudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ROOTS96_STATE", createParameterLayout()) {
    loadEmbeddedImpulseResponse();
}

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
    chaosState = ChaosState {};
    tunerRing.fill(0.0f);
    tunerWritePos.store(0, std::memory_order_relaxed);
    wahEnv = 0.0f;
    psEnv = 0.0f;
    gateEnv = 0.0f;
    gateGain = 1.0f;
    compEnv = 0.0f;
    sagEnv = 0.0f;
    preFxState = PreFxState {};
    postFxState.dlyL.fill(0.0f); postFxState.dlyR.fill(0.0f); postFxState.dlyWr = 0;
    postFxState.dlyLpL = postFxState.dlyLpR = postFxState.dlyHpL = postFxState.dlyHpR = postFxState.dlyModPhase = 0.0f;
    for (auto& channel : postFxState.combL) channel.fill(0.0f);
    for (auto& channel : postFxState.combR) channel.fill(0.0f);
    postFxState.combIdxL.fill(0); postFxState.combIdxR.fill(0);
    postFxState.revLpL = postFxState.revLpR = 0.0f;
    postFxState.shimBufL.fill(0.0f); postFxState.shimBufR.fill(0.0f);
    postFxState.shimWr = 0; postFxState.shimPhase = 0.0f;
    postFxState.shimLpL = postFxState.shimLpR = 0.0f;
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
    if (savedIr.existsAsFile()) {
        if (!loadImpulseResponse(savedIr))
            loadEmbeddedImpulseResponse();
    } else if (!irLoaded.load()) {
        loadEmbeddedImpulseResponse();
    }
}

void Roots96AudioProcessor::copyTunerSamples(float* dest, int numSamples) const noexcept {
    if (dest == nullptr || numSamples <= 0)
        return;

    const int count = juce::jmin(numSamples, kTunerRingSize);
    const int wp = tunerWritePos.load(std::memory_order_acquire);
    int start = (wp - count) & kTunerRingMask;

    for (int i = 0; i < count; ++i) {
        dest[i] = tunerRing[static_cast<size_t>((start + i) & kTunerRingMask)];
    }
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

bool Roots96AudioProcessor::loadEmbeddedImpulseResponse() {
#if ROOTS96_HAS_BINARY_ASSETS
    const void* data = Roots96BinaryData::roots96_default_ir_wav;
    const int dataSize = Roots96BinaryData::roots96_default_ir_wavSize;
    if (data == nullptr || dataSize <= 0)
        return false;

    juce::WavAudioFormat wavFormat;
    auto* input = new juce::MemoryInputStream(data, static_cast<size_t>(dataSize), false);
    std::unique_ptr<juce::AudioFormatReader> reader(wavFormat.createReaderFor(input, true));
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
        currentIrFile = {};
        currentIrName = "Built-in 4x12 SM57";
    }
    irLoaded.store(true);
    return true;
#else
    return false;
#endif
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

void Roots96AudioProcessor::applyChaosStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const float tgtEnable = loadF("chaos_en", 0.0f) >= 0.5f ? 1.0f : 0.0f;
    const float tgtPanic  = juce::jlimit(0.0f, 10.0f, loadF("chaos_panic", 0.0f));
    const float tgtChaos  = juce::jlimit(0.0f, 10.0f, loadF("chaos_amount", 0.0f));
    const float tgtSpeed  = juce::jlimit(0.0f, 10.0f, loadF("chaos_speed", 2.5f));
    const float riseNorm  = juce::jlimit(0.0f, 1.0f, loadF("chaos_rise", 1.0f) * 0.1f);
    const int octIdx      = juce::jlimit(0, 2, static_cast<int>(std::lround(loadF("chaos_oct", 0.0f))));
    const float tgtWet    = juce::jlimit(0.0f, 1.0f, loadF("chaos_mix", 100.0f) * 0.01f);
    const float tgtGain   = db2lin(juce::jlimit(-12.0f, 12.0f, loadF("chaos_out", 0.0f)));

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);
    const float paramCoeff = 1.0f - std::exp(-1.0f / (0.012f * sr));
    const float octCoeff   = 1.0f - std::exp(-1.0f / (0.035f * sr));
    const float riseTimeSec = 0.008f + std::pow(riseNorm, 2.2f) * 1.8f;
    const float riseCoeff  = 1.0f - std::exp(-1.0f / (riseTimeSec * sr));

    const int winSamples = juce::jlimit(512, 2400, static_cast<int>(sr * 0.026f));
    const float octTarget = octIdx == 1 ? 12.0f : (octIdx == 2 ? 24.0f : 0.0f);

    const float speedNorm = tgtSpeed * 0.1f;
    const float chaosRateHz = 0.35f + std::pow(speedNorm, 1.6f) * 18.0f;
    const float wobbleRateHz = 1.2f + std::pow(speedNorm, 1.4f) * 14.0f;
    const float amRateHz = 0.5f + speedNorm * 9.0f;

    auto& st = chaosState;
    auto readBuf = [&](const std::array<float, ChaosState::kBufLen>& buf, float delaySamp) noexcept {
        const float d = juce::jlimit(2.0f, static_cast<float>(ChaosState::kBufLen - 4), delaySamp);
        const int idx0 = static_cast<int>(d);
        const float frac = d - static_cast<float>(idx0);
        const int idx1 = idx0 + 1;
        const float s0 = buf[static_cast<size_t>((st.wrPos - idx0) & ChaosState::kBufMask)];
        const float s1 = buf[static_cast<size_t>((st.wrPos - idx1) & ChaosState::kBufMask)];
        return s0 + (s1 - s0) * frac;
    };
    auto wrap01 = [](float p) noexcept {
        p -= std::floor(p);
        return p < 0.0f ? p + 1.0f : p;
    };
    auto nextRand = [&]() noexcept {
        st.rngState = st.rngState * 1664525u + 1013904223u;
        const float r = static_cast<float>(st.rngState & 0x7fffffffu) / 2147483647.0f;
        return juce::jlimit(-1.0f, 1.0f, r * 2.0f - 1.0f);
    };

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;

    for (int i = 0; i < numSamples; ++i) {
        const float inL = std::isfinite(ch0[i]) ? ch0[i] : 0.0f;
        const float inR = ch1 != nullptr ? (std::isfinite(ch1[i]) ? ch1[i] : 0.0f) : inL;

        st.smPanic  += (tgtPanic  - st.smPanic)  * paramCoeff;
        st.smChaos  += (tgtChaos  - st.smChaos)  * paramCoeff;
        st.smWet    += (tgtWet    - st.smWet)    * paramCoeff;
        st.smGain   += (tgtGain   - st.smGain)   * paramCoeff;
        st.smEnable += (tgtEnable - st.smEnable) * paramCoeff;
        st.octSmooth += (octTarget - st.octSmooth) * octCoeff;

        st.bufL[static_cast<size_t>(st.wrPos)] = inL;
        st.bufR[static_cast<size_t>(st.wrPos)] = inR;

        const float chaosNorm = juce::jlimit(0.0f, 1.0f, st.smChaos * 0.1f);
        st.chaosPhase += chaosRateHz / sr;
        if (st.chaosPhase >= 1.0f) {
            st.chaosPhase -= std::floor(st.chaosPhase);
            st.chaosHold = st.chaosNext;
            st.chaosNext = nextRand();
        }
        const float chaosT = 0.5f - 0.5f * std::cos(kPi * st.chaosPhase);
        const float chaosVal = (st.chaosHold + (st.chaosNext - st.chaosHold) * chaosT) * chaosNorm;

        const float panicNorm = juce::jlimit(0.0f, 1.0f, st.smPanic * 0.1f);
        const float wobInc = wobbleRateHz / sr;
        st.wobblePhaseL = wrap01(st.wobblePhaseL + wobInc);
        st.wobblePhaseR = wrap01(st.wobblePhaseR + wobInc * 1.13f);
        const float wobL = std::sin(2.0f * kPi * st.wobblePhaseL) * 0.65f
                         + std::sin(2.0f * kPi * st.wobblePhaseL * 2.71f) * 0.35f;
        const float wobR = std::sin(2.0f * kPi * st.wobblePhaseR) * 0.65f
                         + std::sin(2.0f * kPi * st.wobblePhaseR * 2.63f) * 0.35f;

        const float panicDepthSt = std::pow(panicNorm, 1.35f) * 7.5f;
        const float chaosDepthSt = std::pow(chaosNorm, 1.2f) * 12.0f;

        const float tgtSemi = st.octSmooth + wobL * panicDepthSt + chaosVal * chaosDepthSt;
        st.curSemitones += (tgtSemi - st.curSemitones) * riseCoeff;

        const float semiClamped = juce::jlimit(-24.0f, 36.0f, st.curSemitones);
        const float pitchRatio = std::pow(2.0f, semiClamped / 12.0f);
        const float phRate = (1.0f - pitchRatio) / static_cast<float>(winSamples);

        st.phL = wrap01(st.phL + phRate);
        st.phR = wrap01(st.phR + phRate * (1.0f + panicNorm * 0.025f));
        const float phL2 = wrap01(st.phL + 0.5f);
        const float phR2 = wrap01(st.phR + 0.5f);

        const float wL1 = 0.5f - 0.5f * std::cos(2.0f * kPi * st.phL);
        const float wL2 = 0.5f - 0.5f * std::cos(2.0f * kPi * phL2);
        const float wNormL = (wL1 + wL2) > 1.0e-5f ? 1.0f / (wL1 + wL2) : 0.5f;

        const float wR1 = 0.5f - 0.5f * std::cos(2.0f * kPi * st.phR);
        const float wR2 = 0.5f - 0.5f * std::cos(2.0f * kPi * phR2);
        const float wNormR = (wR1 + wR2) > 1.0e-5f ? 1.0f / (wR1 + wR2) : 0.5f;

        const float span = static_cast<float>(winSamples - 32);
        float wetL = (readBuf(st.bufL, 16.0f + st.phL * span) * wL1
                    + readBuf(st.bufL, 16.0f + phL2 * span) * wL2) * wNormL;
        float wetR = (readBuf(st.bufR, 16.0f + st.phR * span) * wR1
                    + readBuf(st.bufR, 16.0f + phR2 * span) * wR2) * wNormR;

        const float apCoef = juce::jlimit(0.0f, 0.45f, 0.12f + speedNorm * 0.28f * panicNorm);
        const float apOutL = -apCoef * wetL + st.apL;
        st.apL = wetL + apCoef * apOutL + 1.0e-18f;
        const float apOutR = -apCoef * wetR + st.apR;
        st.apR = wetR + apCoef * apOutR + 1.0e-18f;

        const float apMix = 0.35f * panicNorm;
        wetL = wetL * (1.0f - apMix) + apOutL * apMix;
        wetR = wetR * (1.0f - apMix) + apOutR * apMix;

        st.amPhase = wrap01(st.amPhase + amRateHz / sr);
        const float amDepth = 0.14f * panicNorm * (0.25f + 0.75f * speedNorm);
        const float amMod = 1.0f - amDepth * (0.5f - 0.5f * std::cos(2.0f * kPi * st.amPhase));
        wetL *= amMod;
        wetR *= amMod * (0.98f + 0.02f * wobR);

        const float mixL = inL * (1.0f - st.smWet) + wetL * st.smWet;
        const float mixR = inR * (1.0f - st.smWet) + wetR * st.smWet;

        const float outL = juce::jlimit(-8.0f, 8.0f, (inL * (1.0f - st.smEnable) + mixL * st.smEnable) * st.smGain);
        const float outR = juce::jlimit(-8.0f, 8.0f, (inR * (1.0f - st.smEnable) + mixR * st.smEnable) * st.smGain);

        ch0[i] = std::isfinite(outL) ? outL : 0.0f;
        if (ch1 != nullptr)
            ch1[i] = std::isfinite(outR) ? outR : 0.0f;

        st.wrPos = (st.wrPos + 1) & ChaosState::kBufMask;
    }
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

    const float p10_db = -12.0f + loadF("input_trim", 5.0f) * 2.4f;
    const float inputGain = db2lin(p10_db);

    // Записываем сухой сигнал (с учётом input_trim) в кольцевой буфер тюнера
    {
        const float* in0 = buffer.getReadPointer(0);
        const float* in1 = numChannels > 1 ? buffer.getReadPointer(1) : nullptr;
        int wp = tunerWritePos.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i) {
            const float m = (in1 != nullptr ? 0.5f * (in0[i] + in1[i]) : in0[i]) * inputGain;
            tunerRing[static_cast<size_t>(wp)] = std::isfinite(m) ? m : 0.0f;
            wp = (wp + 1) & kTunerRingMask;
        }
        tunerWritePos.store(wp, std::memory_order_release);
    }

    applyPreFxStage(buffer);

    const bool powerOn = loadF("power", 1.0f) >= 0.5f;
    if (!powerOn) {
        wahEnv *= 0.98f;
        psEnv *= 0.98f;
        applyChaosStage(buffer);
        applyIrStage(buffer);
        applyPostFxStage(buffer);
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
    const float p11_head    = loadF("headroom", 4.5f) * 10.0f;
    const float p12_db      = -12.0f + loadF("bass", 6.0f) * 2.4f;
    const float p13_db      = -12.0f + loadF("mid", 4.0f) * 2.4f;
    const float p14_db      = -12.0f + loadF("treble", 6.0f) * 2.4f;
    const float presence    = juce::jlimit(0.0f, 1.0f, loadF("presence", 6.0f) * 0.1f);
    const float p16_db      = -12.0f + loadF("low_mid_cut", 5.5f) * 1.8f;
    const float gateThrDb   = -80.0f + loadF("gate_thr", 3.5f) * 6.0f;
    const float gateRelMs   = 10.0f + loadF("gate_rel", 2.5f) * 49.0f;
    const float p19_db      = -24.0f + loadF("output", 5.5f) * 3.0f;

    const int channelIdx      = static_cast<int>(std::lround(loadF("channel", 0.0f)));
    const bool thallLegacyOn  = loadF("thall_en", 0.0f) >= 0.5f;
    const bool thallOn        = (channelIdx == 2) || thallLegacyOn;
    const bool boostOn        = loadF("boost_en", 1.0f) >= 0.5f;
    const int boostMode       = static_cast<int>(std::lround(loadF("boost_char", 3.0f)));
    const bool boostFuzzOn    = (boostMode == 4) || (loadF("boost_fuzz", 0.0f) >= 0.5f);
    const float boostDrive    = juce::jlimit(0.0f, 1.0f, loadF("boost_drv", 4.0f) * 0.1f);
    const float boostLevel    = db2lin(loadF("boost_lvl", 4.5f) * 1.8f);
    const float boostTone     = juce::jlimit(0.0f, 1.0f, loadF("boost_tone", 5.5f) * 0.1f);
    const float sagAmount     = juce::jlimit(0.0f, 1.0f, loadF("amp_sag", 4.5f) * 0.1f);
    const float airAmount     = juce::jlimit(0.0f, 1.0f, loadF("air", 4.5f) * 0.1f);
    const int atkStep         = juce::jlimit(0, 5, static_cast<int>(std::lround(loadF("atk_step", 2.0f))));

    const bool wahOn        = loadF("wah_en", 0.0f) >= 0.5f;
    const float wahSens     = juce::jlimit(0.0f, 1.0f, loadF("wah_sens", 6.5f) * 0.1f);
    const float wahPeak     = juce::jlimit(0.0f, 1.0f, loadF("wah_peak", 7.0f) * 0.1f);
    const float wahMix      = juce::jlimit(0.0f, 1.0f, loadF("wah_mix", 8.0f) * 0.1f);

    const bool octaveOn     = loadF("oct_en", 0.0f) >= 0.5f;
    const bool pitchDynOn   = loadF("ps_en", 0.0f) >= 0.5f;
    const float pitchSens   = juce::jlimit(0.0f, 1.0f, loadF("ps_sens", 7.0f) * 0.1f);
    const float pitchDepth  = juce::jlimit(0.0f, 1.0f, loadF("ps_depth", 6.5f) * 0.1f);

    const float preGain     = db2lin(p9_db) * 0.16f;
    const float outputGain  = db2lin(p19_db);
    const float headroom    = 1.65f - p11_head * 0.0065f;

    const float bassGain    = db2lin(p12_db);
    const float midGain     = db2lin(p13_db);
    const float trebleGain  = db2lin(p14_db);
    const float lowMidGain  = db2lin(p16_db);

    const float jWeight     = (!thallOn && channelIdx == 0) ? 1.0f : 0.0f;
    const float rWeight     = (!thallOn && channelIdx == 1) ? 1.0f : 0.0f;
    const float tWeight     = thallOn ? 1.0f : 0.0f;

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

    const float thallLowC       = std::exp(-2.0f * kPi * 78.0f / sr);
    const float thallMidC       = std::exp(-2.0f * kPi * 210.0f / sr);
    const float thallAttackLoC  = std::exp(-2.0f * kPi * 1050.0f / sr);
    const float thallAttackHiC  = std::exp(-2.0f * kPi * 5200.0f / sr);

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

        const float det = std::max(std::abs(s[0]), std::abs(s[1]));
        gateEnv = det > gateEnv
                      ? (gateEnv * gateAttack + det * (1.0f - gateAttack))
                      : (gateEnv * gateRelease + det * (1.0f - gateRelease));
        gateGain = gateEnv > gateThrLin
                       ? (gateGain * gateOpen + (1.0f - gateOpen))
                       : (gateGain * gateClose);
        s[0] *= gateGain;
        s[1] *= gateGain;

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

            if (boostOn || boostFuzzOn) {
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
                else if (boostMode == 3)
                    shape = (x - st.boostLow * 0.92f) + (st.boostHigh - st.boostMid) * (0.25f + boostTone * 0.45f);
                else
                    shape = x - st.boostLow * 0.55f + (st.boostMid - st.boostLow) * 0.35f;

                if (boostFuzzOn) {
                    const float fuzzDrive = 12.0f + boostDrive * 22.0f;
                    const float pre = shape * fuzzDrive;
                    const float hard = juce::jlimit(-1.0f, 1.0f, pre * 1.35f);
                    const float square = std::tanh(pre * 2.8f);
                    const float asym = std::tanh((pre + 0.18f) * 4.2f) * 0.82f
                                     + std::tanh((pre - 0.18f) * 2.1f) * 0.18f;
                    const float octaveGrind = std::tanh(std::abs(pre) * 2.0f) * (pre >= 0.0f ? 1.0f : -1.0f);

                    const float fuzzBass = st.boostLow;
                    const float fuzzLowMid = st.boostMid - st.boostLow;
                    const float bassRound = std::tanh(fuzzBass * (13.0f + boostDrive * 8.0f));
                    const float bassBark = std::tanh((fuzzBass * 0.78f + fuzzLowMid * 0.42f)
                                                     * (22.0f + boostDrive * 12.0f));
                    const float bassAsym = std::tanh((fuzzBass * 0.72f + 0.16f) * 18.0f)
                                         - std::tanh(0.16f * 18.0f);
                    const float bassFold = std::sin((fuzzBass * 19.0f) + (fuzzLowMid * 5.5f));
                    const float lowGrind = bassRound * 0.24f + bassBark * 0.34f
                                         + bassAsym * 0.20f + bassFold * 0.22f;
                    const float highRasp = std::tanh((x - st.boostHigh) * (5.0f + boostTone * 12.0f));
                    const float fuzzBus = hard * 0.17f + square * 0.19f + asym * 0.17f
                                        + octaveGrind * 0.08f + lowGrind * 0.55f
                                        + highRasp * (0.06f + boostTone * 0.12f);
                    const float fuzzOut = std::tanh(fuzzBus * 2.55f) * boostLevel * 0.96f;
                    x = dryB * 0.045f + fuzzOut * 0.955f;
                } else if (boostOn) {
                    const float boosted = boostSat(shape, boostMode, driveAmount, boostTone) * boostLevel;
                    x = dryB * (1.0f - boostMix) + boosted * boostMix;
                }
            }

            st.tight = st.tight * tightC + x * (1.0f - tightC);
            x -= st.tight * tight * 0.68f;

            x *= preGain * headroom;

            float rootX = rootsSat(x * rootDrive);
            rootX = rootsSat(rootX * 1.45f);
            float rageX = rageSat(x * rageDrive);
            rageX = rageSat(rageX * 1.25f);

            st.thallLow = st.thallLow * thallLowC + x * (1.0f - thallLowC);
            st.thallMid = st.thallMid * thallMidC + x * (1.0f - thallMidC);
            st.thallAttackLo = st.thallAttackLo * thallAttackLoC + x * (1.0f - thallAttackLoC);
            st.thallAttackHi = st.thallAttackHi * thallAttackHiC + x * (1.0f - thallAttackHiC);
            const float thallAbs = std::abs(x);
            const float thallTransient = std::max(0.0f, thallAbs - st.thallEnv);
            st.thallEnv += (thallAbs - st.thallEnv) * (thallAbs > st.thallEnv ? 0.055f : 0.0018f);
            const float pickBand = st.thallAttackLo - st.thallAttackHi;
            const float subTight = x - st.thallLow * 0.82f;
            const float lowMidFocus = (st.thallMid - st.thallLow) * 0.22f;
            const float pickSnap = pickBand * 0.34f + thallTransient * 0.48f;
            const float thallPre = subTight + lowMidFocus + pickSnap;
            const float thallDrive = 7.5f + grind * 5.0f;
            const float thallStage1 = std::tanh(thallPre * thallDrive);
            const float thallStage2 = std::tanh(thallStage1 * 3.4f);
            const float thallStage3 = std::tanh((thallStage2 * 1.85f) + pickBand * 0.10f);
            const float thallClamp = juce::jlimit(-0.96f, 0.96f, thallStage3 * 1.32f);
            const float thallLowDirt = std::tanh((st.thallMid - st.thallLow * 0.35f) * 8.0f) * 0.20f;
            const float thallX = thallClamp * 1.12f + thallLowDirt;

            x = rootX * jWeight + rageX * rWeight + thallX * tWeight;

            s[c] = x;
        }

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

    applyChaosStage(buffer);
    applyIrStage(buffer);
    applyPostFxStage(buffer);
}



void Roots96AudioProcessor::applyPreFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const float sr = static_cast<float>(currentSampleRate);
    const bool phaserEn = fxGetChoice(apvts, "prefx_phaser_en", 0) > 0;
    const float phaserRate01 = fxClamp01(fxGetParam(apvts, "prefx_phaser_rate", 2.2f) * 0.1f);
    const float phaserFb01 = fxClamp01(fxGetParam(apvts, "prefx_phaser_fb", 5.5f) * 0.1f);
    const float phaserMix01 = fxClamp01(fxGetParam(apvts, "prefx_phaser_mix", 5.5f) * 0.1f);

    const bool flangerEn = fxGetChoice(apvts, "prefx_flanger_en", 0) > 0;
    const float flangerRate01 = fxClamp01(fxGetParam(apvts, "prefx_flanger_rate", 1.8f) * 0.1f);
    const float flangerFb01 = fxClamp01(fxGetParam(apvts, "prefx_flanger_fb", 5.0f) * 0.1f);
    const float flangerMix01 = fxClamp01(fxGetParam(apvts, "prefx_flanger_mix", 4.5f) * 0.1f);

    // Exact bypass: do not touch samples or clamp the legacy amp signal when both pre-FX are off.
    if ((!phaserEn || phaserMix01 <= 0.001f) && (!flangerEn || flangerMix01 <= 0.001f))
        return;

    const float phInc = (0.15f + phaserRate01 * 5.5f) / sr;
    const float flInc = (0.12f + flangerRate01 * 4.5f) / sr;

    for (int i = 0; i < numSamples; ++i) {
        float xL = buffer.getSample(0, i);
        float xR = numChannels > 1 ? buffer.getSample(1, i) : xL;

        preFxState.phaserPhase += phInc;
        if (preFxState.phaserPhase >= 1.0f)
            preFxState.phaserPhase -= 1.0f;

        if (phaserEn && phaserMix01 > 0.001f) {
            const float mod = 0.5f + 0.5f * std::sin(kFxTwoPi * preFxState.phaserPhase);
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

            preFxState.phaserFbL = fxSoftSat(yL, 1.5f);
            preFxState.phaserFbR = fxSoftSat(yR, 1.5f);
            xL = xL * (1.0f - phaserMix01) + (xL * 0.5f + yL * 0.5f) * phaserMix01;
            xR = xR * (1.0f - phaserMix01) + (xR * 0.5f + yR * 0.5f) * phaserMix01;
        }

        preFxState.flangerPhase += flInc;
        if (preFxState.flangerPhase >= 1.0f)
            preFxState.flangerPhase -= 1.0f;

        const float flMod = 0.5f + 0.5f * std::sin(kFxTwoPi * preFxState.flangerPhase);
        const float delaySamp = 12.0f + flMod * (sr * 0.0045f);
        const int rdIdx = (preFxState.flangerWr - juce::roundToInt(delaySamp)) & PreFxState::kDelayMask;
        const float dL = preFxState.flangerBufL[static_cast<size_t>(rdIdx)];
        const float dR = preFxState.flangerBufR[static_cast<size_t>(rdIdx)];

        preFxState.flangerBufL[static_cast<size_t>(preFxState.flangerWr)] =
            fxSoftSat(xL + dL * flangerFb01 * 0.65f, 1.5f);
        preFxState.flangerBufR[static_cast<size_t>(preFxState.flangerWr)] =
            fxSoftSat(xR + dR * flangerFb01 * 0.65f, 1.5f);
        preFxState.flangerWr = (preFxState.flangerWr + 1) & PreFxState::kDelayMask;

        if (flangerEn && flangerMix01 > 0.001f) {
            xL = xL * (1.0f - flangerMix01) + (xL * 0.65f + dL * 0.65f) * flangerMix01;
            xR = xR * (1.0f - flangerMix01) + (xR * 0.65f + dR * 0.65f) * flangerMix01;
        }

        fxWriteStereo(buffer, i, xL, xR);
    }
}

void Roots96AudioProcessor::applyPostFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const float sr = static_cast<float>(currentSampleRate);
    const bool revEn = fxGetChoice(apvts, "postfx_rev_en", 0) > 0;
    const float revMix01 = fxClamp01(fxGetParam(apvts, "postfx_rev_mix", 2.5f) * 0.1f);
    const bool shimEn = fxGetChoice(apvts, "postfx_shimmer_en", 0) > 0;
    const float shimMix01 = fxClamp01(fxGetParam(apvts, "postfx_shimmer_mix", 3.5f) * 0.1f);
    const bool dlyEn = fxGetChoice(apvts, "postfx_dly_en", 0) > 0;
    const float dlyMs = juce::jlimit(40.0f, 1200.0f, fxGetParam(apvts, "postfx_dly_time", 380.0f));
    const float dlyFb01 = fxClamp01(fxGetParam(apvts, "postfx_dly_fb", 4.2f) * 0.1f);
    const float dlyAnalog01 = fxClamp01(fxGetParam(apvts, "postfx_dly_analog", 5.0f) * 0.1f);
    const float dlyMix01 = fxClamp01(fxGetParam(apvts, "postfx_dly_mix", 2.8f) * 0.1f);

    // Exact bypass: disabled post-FX leave every sample bit-for-bit untouched.
    if ((!revEn || revMix01 <= 0.001f) && (!shimEn || shimMix01 <= 0.001f)
        && (!dlyEn || dlyMix01 <= 0.001f))
        return;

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

            const int shDelay = 1200 + juce::roundToInt(800.0f * (0.5f + 0.5f * std::sin(kFxTwoPi * postFxState.shimPhase)));
            const int shIdx = (postFxState.shimWr - shDelay) & PostFxState::kShimmerMask;
            const float shL = postFxState.shimBufL[static_cast<size_t>(shIdx)];
            const float shR = postFxState.shimBufR[static_cast<size_t>(shIdx)];

            postFxState.shimLpL += 0.35f * (shL - postFxState.shimLpL);
            postFxState.shimLpR += 0.35f * (shR - postFxState.shimLpR);
            const float brightL = fxSoftSat((shL - postFxState.shimLpL) * 2.4f, 2.0f);
            const float brightR = fxSoftSat((shR - postFxState.shimLpR) * 2.4f, 2.0f);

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

            dL = fxSoftSat(postFxState.dlyLpL, 1.0f + dlyAnalog01 * 2.5f);
            dR = fxSoftSat(postFxState.dlyLpR, 1.0f + dlyAnalog01 * 2.5f);

            const float fbAmt = juce::jlimit(0.0f, 0.88f, dlyFb01 * 0.85f);
            postFxState.dlyL[static_cast<size_t>(postFxState.dlyWr)] = xL + dL * fbAmt;
            postFxState.dlyR[static_cast<size_t>(postFxState.dlyWr)] = xR + dR * fbAmt;
            postFxState.dlyWr = (postFxState.dlyWr + 1) & PostFxState::kDelayMask;

            xL = xL * (1.0f - dlyMix01 * 0.35f) + dL * dlyMix01 * 0.75f;
            xR = xR * (1.0f - dlyMix01 * 0.35f) + dR * dlyMix01 * 0.75f;
        }

        fxWriteStereo(buffer, i, xL, xR);
    }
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

        if (auto* chParam = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter("channel"))) {
            if (chParam->getIndex() == 2) {
                if (auto* thallParam = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter("thall_en"))) {
                    const float norm = thallParam->convertTo0to1(1.0f);
                    thallParam->setValueNotifyingHost(norm);
                }
            }
        }

        const juce::String irPath = vt.getProperty("ir_file_path", "").toString();
        if (irPath.isNotEmpty()) {
            const juce::File f(irPath);
            if (f.existsAsFile()) {
                if (!loadImpulseResponse(f))
                    loadEmbeddedImpulseResponse();
            } else {
                loadEmbeddedImpulseResponse();
            }
        } else if (!irLoaded.load()) {
            loadEmbeddedImpulseResponse();
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Roots96AudioProcessor();
}