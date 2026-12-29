#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <cstdint>
#include <memory>

class Roots96AudioProcessor : public juce::AudioProcessor {
public:
    static constexpr int kTunerRingSize = 16384;
    static constexpr int kTunerRingMask = kTunerRingSize - 1;

    Roots96AudioProcessor();
    ~Roots96AudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ROOTS-96 V6.7"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    bool loadImpulseResponse(const juce::File& file);
    bool loadEmbeddedImpulseResponse();
    void clearImpulseResponse();
    bool hasImpulseResponse() const noexcept { return irLoaded.load(); }
    juce::String getCurrentIrName() const;
    juce::File getCurrentIrFile() const;

    double getSampleRateForUi() const noexcept { return currentSampleRate; }
    void copyTunerSamples(float* dest, int numSamples) const noexcept;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    struct ChannelState {
        float hp = 0.0f;
        float tight = 0.0f;

        float wahLp = 0.0f;
        float wahBp = 0.0f;
        float wahHp = 0.0f;

        float boostLow = 0.0f;
        float boostMid = 0.0f;
        float boostHigh = 0.0f;

        float bass = 0.0f;
        float midLow = 0.0f;
        float midHigh = 0.0f;

        float low180 = 0.0f;
        float low450 = 0.0f;

        float biteLow = 0.0f;
        float biteHigh = 0.0f;

        float edgeLow = 0.0f;
        float edgeHigh = 0.0f;

        float air = 0.0f;

        // Dedicated state for the THALL-inspired channel.
        float thallLow = 0.0f;
        float thallMid = 0.0f;
        float thallAttackLo = 0.0f;
        float thallAttackHi = 0.0f;
        float thallEnv = 0.0f;

        static constexpr int octBufSize = 8192;
        static constexpr int psBufSize  = 8192;
        std::array<float, octBufSize> octBuf {};
        std::array<float, psBufSize>  psBuf {};
        int octWrite = 0;
        float octPhase = 0.0f;
        int psWrite = 0;
        float psPhase = 0.0f;
    };

    struct ChaosState {
        static constexpr int kBufLen = 16384;
        static constexpr int kBufMask = kBufLen - 1;
        std::array<float, kBufLen> bufL {};
        std::array<float, kBufLen> bufR {};
        int wrPos = 0;
        float phL = 0.0f;
        float phR = 0.0f;

        float smPanic = 0.0f;
        float smChaos = 0.0f;
        float smWet = 1.0f;
        float smGain = 1.0f;
        float smEnable = 0.0f;

        float curSemitones = 0.0f;
        float octSmooth = 0.0f;

        uint32_t rngState = 133742069u;
        float chaosHold = 0.0f;
        float chaosNext = 0.0f;
        float chaosPhase = 0.0f;

        float wobblePhaseL = 0.0f;
        float wobblePhaseR = 0.37f;
        float amPhase = 0.0f;

        float apL = 0.0f;
        float apR = 0.0f;
    };

    void resetDspState();
    void updateIrFilters();
    void applyChaosStage(juce::AudioBuffer<float>& buffer);
    void applyIrStage(juce::AudioBuffer<float>& buffer);

    double currentSampleRate = 48000.0;
    juce::uint32 currentBlockSize = 512;

    std::array<ChannelState, 2> chState;
    ChaosState chaosState;

    std::array<float, kTunerRingSize> tunerRing {};
    std::atomic<int> tunerWritePos { 0 };

    float wahEnv = 0.0f;
    float psEnv = 0.0f;
    float gateEnv = 0.0f;
    float gateGain = 1.0f;
    float compEnv = 0.0f;
    float sagEnv = 0.0f;

    juce::dsp::Convolution irConvolution;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                   juce::dsp::IIR::Coefficients<float>> irHpf;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                   juce::dsp::IIR::Coefficients<float>> irLpf;
    juce::AudioBuffer<float> irDryBuffer;

    mutable juce::CriticalSection irLock;
    juce::File currentIrFile;
    juce::String currentIrName { "No IR loaded" };
    std::atomic<bool> irLoaded { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessor)
};
```[cite: 8]

---

### 2. `Source/PluginProcessor.cpp`

```cpp
#include "PluginProcessor.h"
#include <BinaryData.h>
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

    const bool powerOn = loadF("power", 1.0f) >= 0.5f;
    if (!powerOn) {
        wahEnv *= 0.98f;
        psEnv *= 0.98f;
        applyChaosStage(buffer);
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
```[cite: 9]

---

### 3. `Source/PluginEditor.h`

```cpp
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <array>
#include <memory>
#include <vector>

#include "PluginProcessor.h"

namespace Roots96Ui {
juce::Font makePanelFont(float height, bool bold = false);
juce::Font makeBadgeFont(float height);
juce::Image extractStripFrame(const juce::Image& strip, int frameIndex, int totalFrames = 0);
} // namespace Roots96Ui

class Roots96AudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::Timer,
                                     public juce::FileDragAndDropTarget {
public:
    struct FactoryPreset {
        const char* name;
        int channelIdx;
        int boostEnIdx;
        int boostCharIdx;
        int atkStepIdx;
        int wahEnIdx;
        int octEnIdx;
        int psEnIdx;
        int thallEnIdx;
        int boostFuzzIdx;

        float inputTrim;
        float preampGain;
        float headroom;
        float grind;
        float thump;
        float bite;
        float clank;
        float midRoar;
        float tight;
        float ampSag;
        float air;
        float output;

        float bass;
        float mid;
        float treble;
        float presence;
        float lowMidCut;
        float gateThr;
        float gateRel;

        float boostDrv;
        float boostLvl;
        float boostTone;
        float wahSens;
        float wahPeak;
        float wahMix;
        float psSens;
        float psDepth;
    };

    struct ChaosPreset {
        const char* name;
        float panic;
        float chaos;
        float speed;
        float rise;
        int octave;
        float dryWet;
        float outputDb;
        bool enabled;
    };

    explicit Roots96AudioProcessorEditor(Roots96AudioProcessor& p);
    ~Roots96AudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void timerCallback() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    struct UserPreset {
        juce::String name;
        int channelIdx = 0;
        int boostEnIdx = 1;
        int boostCharIdx = 3;
        int atkStepIdx = 2;
        int wahEnIdx = 0;
        int octEnIdx = 0;
        int psEnIdx = 0;
        int thallEnIdx = 0;
        int boostFuzzIdx = 0;

        float inputTrim = 5.0f;
        float preampGain = 6.5f;
        float headroom = 4.5f;
        float grind = 6.5f;
        float thump = 6.0f;
        float bite = 5.5f;
        float clank = 5.0f;
        float midRoar = 4.5f;
        float tight = 5.5f;
        float ampSag = 4.5f;
        float air = 4.5f;
        float output = 5.5f;

        float bass = 6.0f;
        float mid = 4.0f;
        float treble = 6.0f;
        float presence = 6.0f;
        float lowMidCut = 5.5f;
        float gateThr = 3.5f;
        float gateRel = 2.5f;

        float boostDrv = 4.0f;
        float boostLvl = 4.5f;
        float boostTone = 5.5f;
        float wahSens = 6.5f;
        float wahPeak = 7.0f;
        float wahMix = 8.0f;
        float psSens = 7.0f;
        float psDepth = 6.5f;
    };

    class SpriteLookAndFeel : public juce::LookAndFeel_V4 {
    public:
        SpriteLookAndFeel(juce::Image knobStrip, juce::Image buttonStrip);

        void setAccentColour(juce::Colour c) noexcept { accentColour = c; }
        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                              juce::Slider& slider) override;
        void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                  const juce::Colour& backgroundColour,
                                  bool shouldDrawButtonAsHighlighted,
                                  bool shouldDrawButtonAsDown) override;
        void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                            bool shouldDrawButtonAsHighlighted,
                            bool shouldDrawButtonAsDown) override;

    private:
        juce::Image knobStrip;
        juce::Image buttonStrip;
        juce::Colour accentColour { 0xffe0b84c };
    };

    struct KnobSlot {
        juce::String paramId;
        juce::String label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    struct ChoiceSlot {
        juce::String paramId;
        juce::String label;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    struct ToggleSlot {
        juce::String paramId;
        juce::String label;
        std::unique_ptr<juce::ToggleButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    struct IrKnob {
        const char* paramId;
        const char* label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    struct ChaosKnob {
        const char* paramId;
        const char* label;
        float minVal;
        float maxVal;
        float defaultVal;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    Roots96AudioProcessor& audioProcessor;

    std::vector<KnobSlot> knobs;
    std::vector<ChoiceSlot> choices;
    std::vector<ToggleSlot> toggles;
    std::vector<IrKnob> irKnobs;
    std::vector<ChaosKnob> chaosKnobs;
    std::vector<UserPreset> userPresets;

    juce::ComboBox presetBox;
    juce::TextButton applyPresetButton;
    juce::TextButton savePresetButton;
    juce::TextButton deletePresetButton;
    std::unique_ptr<juce::AlertWindow> savePresetDialog;

    juce::Rectangle<int> headBannerRect;
    juce::Rectangle<int> headBadgeRect;
    juce::Rectangle<int> presetPanelRect;
    juce::Rectangle<int> stripBarRect;
    juce::Rectangle<int> preampSectionRect;
    juce::Rectangle<int> dynamicsSectionRect;

    // Правая шторка: IR Cabinet Loader
    bool irDrawerOpen = false;
    float irDrawerProgress = 0.0f;
    juce::Rectangle<int> irButtonRect;
    juce::Rectangle<int> irDrawerRect;
    juce::Rectangle<int> irCloseRect;
    juce::Rectangle<int> irEnableRect;
    juce::Rectangle<int> irLoadRect;
    juce::Rectangle<int> irClearRect;
    std::unique_ptr<juce::FileChooser> irFileChooser;

    // Левая шторка: ROOTS CHAOS + TUNER
    bool chaosDrawerOpen = false;
    float chaosDrawerProgress = 0.0f;
    int chaosDrawerTab = 0; // 0 = CHAOS, 1 = TUNER
    bool chaosMomentaryMode = false;
    bool chaosMomOctActive = false;
    bool chaosMomPwrActive = false;
    int chaosPresetIndex = 0;
    int tunerRefIdx = 1; // 0 = 432, 1 = 440, 2 = 442
    float detectedHz = 0.0f;
    float smoothedCents = 0.0f;
    juce::String detectedNote { "--" };
    std::array<float, 4096> tunerScratch {};

    juce::Rectangle<int> chaosButtonRect;
    juce::Rectangle<int> chaosDrawerRect;
    juce::Rectangle<int> chaosCloseRect;
    juce::Rectangle<int> chaosTabChaosRect;
    juce::Rectangle<int> chaosTabTunerRect;
    juce::Rectangle<int> chaosEnableRect;
    juce::Rectangle<int> chaosModeRect;
    juce::Rectangle<int> chaosPresetRect;
    std::array<juce::Rectangle<int>, 3> chaosOctRects {};
    std::array<juce::Rectangle<int>, 3> tunerRefRects {};

    juce::Image backgroundSprite;
    juce::Image plateBgSprite;
    juce::Image plateDarkBgSprite;
    juce::Image logoSprite;
    juce::Image logoBezelSprite;
    juce::Image dividerStripSprite;
    juce::Image screwStripSprite;
    juce::Image ledStripSprite;
    juce::Image badgeStripSprite;
    juce::Image atkFrameSprite;
    juce::Image boostFrameSprite;
    juce::Image meterFrameSprite;
    juce::Image statusFrameSprite;
    juce::Image glowStripSprite;
    juce::Image knobSprite;
    juce::Image toggleSprite;

    std::unique_ptr<SpriteLookAndFeel> spriteLookAndFeel;

    int lastChannelIndex = -1;
    bool lastPowerState = true;

    void buildControls();
    void buildIrDrawerControls();
    void buildChaosDrawerControls();
    void buildPresetBar();
    void loadSprites();
    void configureTooltips();
    void addToggle(const char* paramId, const char* label);

    float getParamPlainValue(const char* paramId, float fallback) const noexcept;
    int getChoiceIndex(const char* paramId, int fallback) const noexcept;
    void setParamValue(const char* paramId, float plainValue);
    void setChoiceIndex(const char* paramId, int index);

    juce::File getUserPresetsFile() const;
    void loadUserPresets();
    void saveUserPresets() const;
    void refreshPresetBox(int selectId = -1);
    void applyPresetByIndex(int presetIndex);
    void openSavePresetDialog();
    void deleteSelectedUserPreset();

    void applyChaosPreset(int idx);
    void updateTunerFromAudio();

    bool isToggleEffectParam(const juce::String& paramId) const noexcept;
    bool isRageChannel(int channelIndex, const juce::String& channelName) const;
    juce::Colour getChannelColour(int channelIndex, const juce::String& channelName) const;
    juce::Colour getBoostCharColour(const juce::String& charName, juce::Colour fallback) const;

    void drawToggleSwitch(juce::Graphics& g, const juce::Rectangle<float>& bounds,
                          const juce::String& label, bool isOn, juce::Colour ledColour) const;
    void drawVentSlots(juce::Graphics& g, const juce::Rectangle<int>& area, juce::Colour tint) const;
    void drawSpriteFallbackBackground(juce::Graphics& g) const;

    void layoutDrawers();
    void paintIrDrawer(juce::Graphics& g, juce::Colour accent);
    void paintChaosDrawer(juce::Graphics& g, juce::Colour accent);
    void openIrFileDialog();
    bool handleDrawersMouseDown(const juce::MouseEvent& event);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
```[cite: 8]

---

### 4. `Source/PluginEditor.cpp`

```cpp
#include "PluginEditor.h"
#include <array>
#include <cmath>
#include <initializer_list>

#if ROOTS96_HAS_BINARY_ASSETS
#if defined(__has_include)
#if __has_include("BinaryData.h")
#include "BinaryData.h"
#elif __has_include("Roots96Assets/BinaryData.h")
#include "Roots96Assets/BinaryData.h"
#endif
#else
#include "BinaryData.h"
#endif
#endif

namespace Roots96Ui {
juce::Font makePanelFont(float height, bool bold) {
    auto opts = juce::FontOptions(height);
    if (bold)
        opts = opts.withStyle("Bold");
    return juce::Font(opts);
}

juce::Font makeBadgeFont(float height) {
    return juce::Font(juce::FontOptions(height).withStyle("Bold"));
}

juce::Image extractStripFrame(const juce::Image& strip, int frameIndex, int totalFrames) {
    if (!strip.isValid() || strip.getWidth() <= 0 || strip.getHeight() <= 0)
        return {};

    const int w = strip.getWidth();
    const int h = strip.getHeight();
    int frames = totalFrames;

    if (frames <= 0) {
        if (h > w && w > 0)
            frames = (h % 3 == 0) ? 3 : juce::jmax(1, h / w);
        else if (w > h && h > 0)
            frames = juce::jmax(1, w / h);
        else
            frames = 1;
    }

    const int idx = juce::jlimit(0, frames - 1, frameIndex);

    if (h >= w && frames > 1) {
        const int frameH = h / frames;
        const int y = juce::jlimit(0, h - frameH, idx * frameH);
        return strip.getClippedImage(juce::Rectangle<int>(0, y, w, frameH));
    }

    if (w > h && frames > 1) {
        const int frameW = w / frames;
        const int x = juce::jlimit(0, w - frameW, idx * frameW);
        return strip.getClippedImage(juce::Rectangle<int>(x, 0, frameW, h));
    }

    return strip;
}
} // namespace Roots96Ui

Roots96AudioProcessorEditor::SpriteLookAndFeel::SpriteLookAndFeel(juce::Image knob,
                                                                 juce::Image button)
    : knobStrip(std::move(knob)), buttonStrip(std::move(button)) {}

void Roots96AudioProcessorEditor::SpriteLookAndFeel::drawRotarySlider(
    juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
    float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider) {
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
    const float diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const auto knobRect = juce::Rectangle<float>(bounds.getCentreX() - diameter * 0.5f,
                                                 bounds.getCentreY() - diameter * 0.5f,
                                                 diameter, diameter);

    if (knobStrip.isValid()) {
        const int w = knobStrip.getWidth();
        const int h = knobStrip.getHeight();
        const int frames = (h > w && w > 0) ? juce::jmax(1, h / w) : 1;
        const int frameIdx = juce::jlimit(0, frames - 1,
                                          juce::roundToInt(juce::jlimit(0.0f, 1.0f, sliderPos) * (frames - 1)));
        const auto frame = Roots96Ui::extractStripFrame(knobStrip, frameIdx, frames);
        if (frame.isValid()) {
            g.drawImage(frame, knobRect, juce::RectanglePlacement::centred);
            return;
        }
    }

    slider.getLookAndFeel().drawRotarySlider(g, x, y, width, height, sliderPos,
                                            rotaryStartAngle, rotaryEndAngle, slider);
    juce::ignoreUnused(accentColour);
}

void Roots96AudioProcessorEditor::SpriteLookAndFeel::drawButtonBackground(
    juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    const auto r = button.getLocalBounds().toFloat();
    if (buttonStrip.isValid()) {
        const int frame = shouldDrawButtonAsDown ? 2 : (shouldDrawButtonAsHighlighted ? 1 : 0);
        const auto img = Roots96Ui::extractStripFrame(buttonStrip, frame, 3);
        if (img.isValid()) {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.setOpacity(1.0f);
            g.drawImage(img, r, juce::RectanglePlacement::stretchToFit);
            g.setColour(shouldDrawButtonAsDown ? juce::Colour(0x66ffffff) : juce::Colour(0x2effffff));
            g.drawRoundedRectangle(r.reduced(0.6f), 3.0f, 1.0f);
            return;
        }
    }

    const juce::Colour base = backgroundColour.isTransparent() ? juce::Colour(0xff1b1e26) : backgroundColour;
    g.setColour(shouldDrawButtonAsDown ? base.brighter(0.18f) : base);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0x78ffffff) : juce::Colour(0x30ffffff));
    g.drawRoundedRectangle(r.reduced(0.6f), 3.0f, 1.0f);
}

void Roots96AudioProcessorEditor::SpriteLookAndFeel::drawButtonText(
    juce::Graphics& g, juce::TextButton& button,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    auto r = button.getLocalBounds().reduced(3, 2);
    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    const juce::Colour txtCol = shouldDrawButtonAsDown
                                  ? juce::Colour(0xffffffff)
                                  : (shouldDrawButtonAsHighlighted ? juce::Colour(0xfffff6e5)
                                                                   : juce::Colour(0xffe6dfd0));
    g.setColour(juce::Colour(0xcc000000));
    g.drawFittedText(button.getButtonText(), r.translated(0, 1), juce::Justification::centred, 1);
    g.setColour(txtCol);
    g.drawFittedText(button.getButtonText(), r, juce::Justification::centred, 1);
}

namespace {
juce::String normalizeResourceKey(const juce::String& s) {
    return s.toLowerCase().removeCharacters("_- .");
}

#if ROOTS96_HAS_BINARY_ASSETS
const char* resolveBinaryResourceName(const char* requestedName) {
    if (requestedName == nullptr || *requestedName == '\0')
        return nullptr;

    int unusedSize = 0;
    if (Roots96BinaryData::getNamedResource(requestedName, unusedSize) != nullptr)
        return requestedName;

    const juce::String targetKey = normalizeResourceKey(juce::String(requestedName));

    for (int i = 0; i < Roots96BinaryData::namedResourceListSize; ++i) {
        const char* candidate = Roots96BinaryData::namedResourceList[i];
        if (candidate == nullptr)
            continue;

        if (normalizeResourceKey(juce::String(candidate)) == targetKey)
            return candidate;
    }

    for (int i = 0; i < Roots96BinaryData::namedResourceListSize; ++i) {
        const char* candidate = Roots96BinaryData::namedResourceList[i];
        if (candidate == nullptr)
            continue;

        const juce::String key = normalizeResourceKey(juce::String(candidate));
        if (key.contains(targetKey) || targetKey.contains(key))
            return candidate;
    }

    return nullptr;
}
#endif

juce::Image loadImageFromBinary(const char* resourceName) {
#if ROOTS96_HAS_BINARY_ASSETS
    const char* resolved = resolveBinaryResourceName(resourceName);
    if (resolved == nullptr)
        return {};

    int size = 0;
    const char* data = Roots96BinaryData::getNamedResource(resolved, size);
    if (data != nullptr && size > 0) {
        const juce::Image img = juce::ImageFileFormat::loadFrom(data, static_cast<size_t>(size));
        if (img.isValid())
            return img;
    }
#else
    juce::ignoreUnused(resourceName);
#endif
    return {};
}

juce::Image loadFirstValidImage(std::initializer_list<const char*> names) {
    for (const char* name : names) {
        juce::Image img = loadImageFromBinary(name);
        if (img.isValid())
            return img;
    }
    return {};
}

juce::String u8(const char* s) {
    return juce::String::fromUTF8(s);
}

const std::array<Roots96AudioProcessorEditor::FactoryPreset, 5>& getFactoryPresets() {
    static const std::array<Roots96AudioProcessorEditor::FactoryPreset, 5> presets {{
        { "Groove", 0, 1, 3, 2, 0, 0, 0, 0, 0,
          5.0f, 6.5f, 4.5f, 6.5f, 6.0f, 5.5f, 5.0f, 4.5f, 5.5f, 4.5f, 4.5f, 5.5f,
          6.0f, 4.0f, 6.0f, 6.0f, 5.5f, 3.5f, 2.5f,
          4.0f, 4.5f, 5.5f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Tight Riff", 0, 1, 3, 2, 0, 0, 0, 0, 0,
          5.5f, 7.2f, 4.0f, 7.6f, 7.2f, 6.4f, 6.8f, 6.0f, 7.4f, 3.8f, 5.0f, 5.5f,
          6.8f, 4.8f, 6.2f, 6.5f, 6.8f, 4.2f, 2.0f,
          5.2f, 5.5f, 6.0f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Drop Octave", 1, 1, 3, 3, 0, 1, 1, 0, 0,
          5.0f, 6.8f, 5.2f, 7.0f, 6.6f, 6.0f, 5.8f, 5.0f, 8.2f, 3.5f, 5.2f, 5.0f,
          5.4f, 3.6f, 6.5f, 6.8f, 7.5f, 4.8f, 1.8f,
          4.6f, 4.8f, 6.2f, 6.5f, 7.0f, 8.0f, 8.0f, 7.5f },

        { "Rage Wah", 1, 1, 0, 1, 1, 0, 1, 0, 0,
          5.2f, 7.8f, 4.2f, 7.8f, 5.2f, 7.2f, 5.5f, 7.0f, 5.0f, 4.8f, 5.8f, 5.2f,
          5.2f, 6.4f, 6.8f, 7.2f, 4.5f, 3.2f, 3.2f,
          5.8f, 5.2f, 6.8f, 7.4f, 8.6f, 8.5f, 8.5f, 7.0f },

        { "Fat Fuzz Thall", 2, 1, 4, 2, 0, 0, 0, 1, 1,
          5.4f, 7.5f, 4.6f, 7.4f, 6.8f, 6.2f, 5.6f, 6.0f, 6.8f, 4.2f, 5.2f, 5.5f,
          6.6f, 4.6f, 6.4f, 6.2f, 6.0f, 4.0f, 2.2f,
          6.5f, 5.2f, 6.2f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f }
    }};
    return presets;
}

const std::array<Roots96AudioProcessorEditor::ChaosPreset, 5>& getChaosPresets() {
    static const std::array<Roots96AudioProcessorEditor::ChaosPreset, 5> presets {{
        { "INIT / CLEAN",     0.0f, 0.0f, 2.5f, 1.0f, 0, 100.0f,  0.0f, true },
        { "BREAKDOWN DIVE",   2.2f, 3.4f, 3.0f, 1.8f, 0,  65.0f, -0.5f, true },
        { "OCTAVE RISE",      0.8f, 0.6f, 2.0f, 5.5f, 1,  55.0f, -1.0f, true },
        { "DEATHCORE SHRIEK", 4.0f, 2.5f, 6.2f, 0.8f, 2,  45.0f, -2.0f, true },
        { "CHAOS WOBBLE",     6.8f, 7.5f, 5.0f, 3.2f, 1,  75.0f, -1.5f, true }
    }};
    return presets;
}

float detectPitchYin(const float* samples, int n, double sampleRate) {
    if (samples == nullptr || n < 512 || sampleRate <= 1000.0)
        return 0.0f;

    float rms = 0.0f;
    for (int i = 0; i < n; ++i)
        rms += samples[i] * samples[i];
    rms = std::sqrt(rms / static_cast<float>(n));
    if (rms < 0.008f)
        return 0.0f;

    const int minTau = juce::jmax(2, static_cast<int>(sampleRate / 1200.0));
    const int maxTau = juce::jmin(n / 2, static_cast<int>(sampleRate / 32.0));
    if (maxTau <= minTau + 2)
        return 0.0f;

    std::vector<float> diff(static_cast<size_t>(maxTau + 1), 0.0f);
    for (int tau = 1; tau <= maxTau; ++tau) {
        double sum = 0.0;
        const int limit = n - tau;
        for (int i = 0; i < limit; ++i) {
            const double d = static_cast<double>(samples[i] - samples[i + tau]);
            sum += d * d;
        }
        diff[static_cast<size_t>(tau)] = static_cast<float>(sum);
    }

    std::vector<float> cmnd(static_cast<size_t>(maxTau + 1), 1.0f);
    double runningSum = 0.0;
    for (int tau = 1; tau <= maxTau; ++tau) {
        runningSum += diff[static_cast<size_t>(tau)];
        cmnd[static_cast<size_t>(tau)] = runningSum > 1.0e-9
            ? diff[static_cast<size_t>(tau)] * static_cast<float>(tau) / static_cast<float>(runningSum)
            : 1.0f;
    }

    int bestTau = -1;
    const float threshold = 0.14f;
    for (int tau = minTau; tau < maxTau; ++tau) {
        if (cmnd[static_cast<size_t>(tau)] < threshold) {
            while (tau + 1 < maxTau && cmnd[static_cast<size_t>(tau + 1)] < cmnd[static_cast<size_t>(tau)])
                ++tau;
            bestTau = tau;
            break;
        }
    }

    if (bestTau < 0)
        return 0.0f;

    float betterTau = static_cast<float>(bestTau);
    if (bestTau > minTau && bestTau + 1 <= maxTau) {
        const float s0 = cmnd[static_cast<size_t>(bestTau - 1)];
        const float s1 = cmnd[static_cast<size_t>(bestTau)];
        const float s2 = cmnd[static_cast<size_t>(bestTau + 1)];
        const float denom = 2.0f * (s0 - 2.0f * s1 + s2);
        if (std::abs(denom) > 1.0e-6f)
            betterTau += (s0 - s2) / denom;
    }

    const float hz = static_cast<float>(sampleRate / static_cast<double>(betterTau));
    return (hz >= 32.0f && hz <= 1200.0f) ? hz : 0.0f;
}

int getLogoFrameIndex(bool powerOn, bool rageMode, bool thallMode) noexcept {
    if (!powerOn || thallMode)
        return 0; // серый спрайт в байпасе и на канале THALL
    return rageMode ? 2 : 1; // 1 = Jungle (жёлтый), 2 = Rage (красный)
}

juce::Image extractFrameSafe(const juce::Image& strip, int frameIndex, int frames = 3) {
    if (!strip.isValid() || frames <= 0)
        return {};

    const int w = strip.getWidth();
    const int h = strip.getHeight();
    const int idx = juce::jlimit(0, frames - 1, frameIndex);

    juce::Rectangle<int> src;
    if (frames > 1 && w > h * 1.2) {
        const int frameW = juce::jmax(1, w / frames);
        const int x = (idx == frames - 1) ? (w - frameW) : (idx * frameW);
        src = { juce::jlimit(0, w - frameW, x), 0, frameW, h };
    } else if (frames > 1) {
        const int frameH = juce::jmax(1, h / frames);
        const int y = (idx == frames - 1) ? (h - frameH) : (idx * frameH);
        src = { 0, juce::jlimit(0, h - frameH, y), w, frameH };
    } else {
        src = { 0, 0, w, h };
    }

    juce::Image out(juce::Image::ARGB, src.getWidth(), src.getHeight(), true);
    juce::Graphics og(out);
    og.drawImage(strip,
                 0, 0, out.getWidth(), out.getHeight(),
                 src.getX(), src.getY(), src.getWidth(), src.getHeight());
    return out;
}
} // namespace

Roots96AudioProcessorEditor::Roots96AudioProcessorEditor(Roots96AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    loadUserPresets();
    buildControls();
    buildIrDrawerControls();
    buildChaosDrawerControls();
    buildPresetBar();
    loadSprites();
    configureTooltips();

    for (auto& t : toggles)
        if (t.button) t.button->setVisible(false);
    for (auto& c : choices)
        if (c.combo) c.combo->setVisible(false);
    for (auto& k : irKnobs)
        if (k.slider) k.slider->setVisible(false);
    for (auto& k : chaosKnobs)
        if (k.slider) k.slider->setVisible(false);

    setResizable(true, true);
    setResizeLimits(1024, 580, 2100, 1200);
    setSize(1360, 740);

    startTimerHz(30);
}

Roots96AudioProcessorEditor::~Roots96AudioProcessorEditor() {
    stopTimer();
    savePresetDialog.reset();

    presetBox.setLookAndFeel(nullptr);
    applyPresetButton.setLookAndFeel(nullptr);
    savePresetButton.setLookAndFeel(nullptr);
    deletePresetButton.setLookAndFeel(nullptr);

    for (auto& k : knobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& k : irKnobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& k : chaosKnobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& c : choices)
        if (c.combo) c.combo->setLookAndFeel(nullptr);
    for (auto& t : toggles)
        if (t.button) t.button->setLookAndFeel(nullptr);
}

bool Roots96AudioProcessorEditor::isToggleEffectParam(const juce::String& paramId) const noexcept {
    return paramId == "boost_en" || paramId == "wah_en" || paramId == "oct_en" || paramId == "ps_en";
}

juce::Colour Roots96AudioProcessorEditor::getBoostCharColour(const juce::String& charName,
                                                             juce::Colour fallback) const {
    const auto upper = charName.toUpperCase();
    if (upper.contains("FUZZ"))
        return juce::Colour(0xff4cc3ff);
    return fallback;
}

juce::File Roots96AudioProcessorEditor::getUserPresetsFile() const {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Roots96")
        .getChildFile("presets.xml");
}

void Roots96AudioProcessorEditor::loadUserPresets() {
    userPresets.clear();
    const auto file = getUserPresetsFile();
    if (!file.existsAsFile())
        return;

    std::unique_ptr<juce::XmlElement> root(juce::XmlDocument::parse(file));
    if (root == nullptr || !root->hasTagName("ROOTS96_USER_PRESETS"))
        return;

    for (auto* elem : root->getChildIterator()) {
        if (!elem->hasTagName("Preset"))
            continue;

        UserPreset p;
        p.name = elem->getStringAttribute("name").trim();
        if (p.name.isEmpty())
            continue;

        p.channelIdx   = elem->getIntAttribute("channel", 0);
        p.boostEnIdx   = elem->getIntAttribute("boost_en", 1);
        p.boostCharIdx = elem->getIntAttribute("boost_char", 3);
        p.atkStepIdx   = elem->getIntAttribute("atk_step", 2);
        p.wahEnIdx     = elem->getIntAttribute("wah_en", 0);
        p.octEnIdx     = elem->getIntAttribute("oct_en", 0);
        p.psEnIdx      = elem->getIntAttribute("ps_en", 0);
        p.thallEnIdx   = elem->getIntAttribute("thall_en", p.channelIdx == 2 ? 1 : 0);
        p.boostFuzzIdx = elem->getIntAttribute("boost_fuzz", p.boostCharIdx == 4 ? 1 : 0);

        p.inputTrim    = static_cast<float>(elem->getDoubleAttribute("input_trim", 5.0));
        p.preampGain   = static_cast<float>(elem->getDoubleAttribute("preamp_gain", 6.5));
        p.headroom     = static_cast<float>(elem->getDoubleAttribute("headroom", 4.5));
        p.grind        = static_cast<float>(elem->getDoubleAttribute("grind", 6.5));
        p.thump        = static_cast<float>(elem->getDoubleAttribute("thump", 6.0));
        p.bite         = static_cast<float>(elem->getDoubleAttribute("bite", 5.5));
        p.clank        = static_cast<float>(elem->getDoubleAttribute("clank", 5.0));
        p.midRoar      = static_cast<float>(elem->getDoubleAttribute("mid_roar", 4.5));
        p.tight        = static_cast<float>(elem->getDoubleAttribute("tight", 5.5));
        p.ampSag       = static_cast<float>(elem->getDoubleAttribute("amp_sag", 4.5));
        p.air          = static_cast<float>(elem->getDoubleAttribute("air", 4.5));
        p.output       = static_cast<float>(elem->getDoubleAttribute("output", 5.5));

        p.bass         = static_cast<float>(elem->getDoubleAttribute("bass", 6.0));
        p.mid          = static_cast<float>(elem->getDoubleAttribute("mid", 4.0));
        p.treble       = static_cast<float>(elem->getDoubleAttribute("treble", 6.0));
        p.presence     = static_cast<float>(elem->getDoubleAttribute("presence", 6.0));
        p.lowMidCut    = static_cast<float>(elem->getDoubleAttribute("low_mid_cut", 5.5));
        p.gateThr      = static_cast<float>(elem->getDoubleAttribute("gate_thr", 3.5));
        p.gateRel      = static_cast<float>(elem->getDoubleAttribute("gate_rel", 2.5));

        p.boostDrv     = static_cast<float>(elem->getDoubleAttribute("boost_drv", 4.0));
        p.boostLvl     = static_cast<float>(elem->getDoubleAttribute("boost_lvl", 4.5));
        p.boostTone    = static_cast<float>(elem->getDoubleAttribute("boost_tone", 5.5));
        p.wahSens      = static_cast<float>(elem->getDoubleAttribute("wah_sens", 6.5));
        p.wahPeak      = static_cast<float>(elem->getDoubleAttribute("wah_peak", 7.0));
        p.wahMix       = static_cast<float>(elem->getDoubleAttribute("wah_mix", 8.0));
        p.psSens       = static_cast<float>(elem->getDoubleAttribute("ps_sens", 7.0));
        p.psDepth      = static_cast<float>(elem->getDoubleAttribute("ps_depth", 6.5));

        userPresets.push_back(std::move(p));
    }
}

void Roots96AudioProcessorEditor::saveUserPresets() const {
    const auto file = getUserPresetsFile();
    file.getParentDirectory().createDirectory();

    juce::XmlElement root("ROOTS96_USER_PRESETS");
    for (const auto& p : userPresets) {
        auto* elem = root.createNewChildElement("Preset");
        elem->setAttribute("name", p.name);
        elem->setAttribute("channel", p.channelIdx);
        elem->setAttribute("boost_en", p.boostEnIdx);
        elem->setAttribute("boost_char", p.boostCharIdx);
        elem->setAttribute("atk_step", p.atkStepIdx);
        elem->setAttribute("wah_en", p.wahEnIdx);
        elem->setAttribute("oct_en", p.octEnIdx);
        elem->setAttribute("ps_en", p.psEnIdx);
        elem->setAttribute("thall_en", p.thallEnIdx);
        elem->setAttribute("boost_fuzz", p.boostFuzzIdx);

        elem->setAttribute("input_trim", p.inputTrim);
        elem->setAttribute("preamp_gain", p.preampGain);
        elem->setAttribute("headroom", p.headroom);
        elem->setAttribute("grind", p.grind);
        elem->setAttribute("thump", p.thump);
        elem->setAttribute("bite", p.bite);
        elem->setAttribute("clank", p.clank);
        elem->setAttribute("mid_roar", p.midRoar);
        elem->setAttribute("tight", p.tight);
        elem->setAttribute("amp_sag", p.ampSag);
        elem->setAttribute("air", p.air);
        elem->setAttribute("output", p.output);

        elem->setAttribute("bass", p.bass);
        elem->setAttribute("mid", p.mid);
        elem->setAttribute("treble", p.treble);
        elem->setAttribute("presence", p.presence);
        elem->setAttribute("low_mid_cut", p.lowMidCut);
        elem->setAttribute("gate_thr", p.gateThr);
        elem->setAttribute("gate_rel", p.gateRel);

        elem->setAttribute("boost_drv", p.boostDrv);
        elem->setAttribute("boost_lvl", p.boostLvl);
        elem->setAttribute("boost_tone", p.boostTone);
        elem->setAttribute("wah_sens", p.wahSens);
        elem->setAttribute("wah_peak", p.wahPeak);
        elem->setAttribute("wah_mix", p.wahMix);
        elem->setAttribute("ps_sens", p.psSens);
        elem->setAttribute("ps_depth", p.psDepth);
    }

    root.writeTo(file);
}

void Roots96AudioProcessorEditor::refreshPresetBox(int selectId) {
    const auto& factory = getFactoryPresets();
    presetBox.clear(juce::dontSendNotification);

    int nextId = 1;
    for (const auto& p : factory)
        presetBox.addItem(p.name, nextId++);
    if (!userPresets.empty()) {
        presetBox.addSeparator();
        for (const auto& p : userPresets)
            presetBox.addItem(u8("[User] ") + p.name, nextId++);
    }

    const int maxId = static_cast<int>(factory.size() + userPresets.size());
    const int targetId = selectId > 0 ? juce::jmin(selectId, maxId) : 1;
    if (maxId > 0)
        presetBox.setSelectedId(targetId, juce::dontSendNotification);

    const int selectedIdx = presetBox.getSelectedId() - 1;
    deletePresetButton.setEnabled(selectedIdx >= static_cast<int>(factory.size()));
}

void Roots96AudioProcessorEditor::buildPresetBar() {
    presetBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff13151a));
    presetBox.setColour(juce::ComboBox::textColourId, juce::Colour(0xfff2e8d5));
    presetBox.setColour(juce::ComboBox::outlineColourId, juce::Colour(0x38ffffff));
    presetBox.setColour(juce::ComboBox::arrowColourId, juce::Colour(0xffcbbd9f));
    presetBox.setTooltip(u8("Заводские и пользовательские пресеты"));
    presetBox.onChange = [this]() {
        const int idx = presetBox.getSelectedId() - 1;
        const int factoryCount = static_cast<int>(getFactoryPresets().size());
        deletePresetButton.setEnabled(idx >= factoryCount);
    };
    addAndMakeVisible(presetBox);

    auto stylePresetBtn = [](juce::TextButton& btn, juce::Colour bg, juce::Colour fg, juce::Colour border) {
        btn.setColour(juce::TextButton::buttonColourId, bg);
        btn.setColour(juce::TextButton::buttonOnColourId, bg.brighter(0.15f));
        btn.setColour(juce::TextButton::textColourOffId, fg);
        btn.setColour(juce::TextButton::textColourOnId, fg);
        btn.setColour(juce::ComboBox::outlineColourId, border);
    };

    applyPresetButton.setButtonText("LOAD");
    stylePresetBtn(applyPresetButton, juce::Colour(0xff22262f), juce::Colour(0xfffff5e2), juce::Colour(0x55ffffff));
    applyPresetButton.onClick = [this]() {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            applyPresetByIndex(id - 1);
    };
    addAndMakeVisible(applyPresetButton);

    savePresetButton.setButtonText("SAVE");
    stylePresetBtn(savePresetButton, juce::Colour(0xff191c22), juce::Colour(0xffe2dac9), juce::Colour(0x38ffffff));
    savePresetButton.onClick = [this]() { openSavePresetDialog(); };
    addAndMakeVisible(savePresetButton);

    deletePresetButton.setButtonText("DEL");
    stylePresetBtn(deletePresetButton, juce::Colour(0xff241719), juce::Colour(0xffe5b8b8), juce::Colour(0x44e05a47));
    deletePresetButton.onClick = [this]() { deleteSelectedUserPreset(); };
    addAndMakeVisible(deletePresetButton);

    refreshPresetBox(1);
}

float Roots96AudioProcessorEditor::getParamPlainValue(const char* paramId, float fallback) const noexcept {
    auto* raw = audioProcessor.apvts.getRawParameterValue(paramId);
    return raw != nullptr ? raw->load() : fallback;
}

int Roots96AudioProcessorEditor::getChoiceIndex(const char* paramId, int fallback) const noexcept {
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
            audioProcessor.apvts.getParameter(paramId))) {
        return choice->getIndex();
    }
    return fallback;
}

void Roots96AudioProcessorEditor::setParamValue(const char* paramId, float plainValue) {
    if (auto* param = audioProcessor.apvts.getParameter(paramId)) {
        const float norm = param->convertTo0to1(plainValue);
        param->beginChangeGesture();
        param->setValueNotifyingHost(norm);
        param->endChangeGesture();
    }
}

void Roots96AudioProcessorEditor::setChoiceIndex(const char* paramId, int index) {
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
            audioProcessor.apvts.getParameter(paramId))) {
        const int clamped = juce::jlimit(0, choice->choices.size() - 1, index);
        const float norm = choice->convertTo0to1(static_cast<float>(clamped));
        choice->beginChangeGesture();
        choice->setValueNotifyingHost(norm);
        choice->endChangeGesture();
    }
}

void Roots96AudioProcessorEditor::applyPresetByIndex(int presetIndex) {
    const auto& factory = getFactoryPresets();
    const int factoryCount = static_cast<int>(factory.size());
    if (presetIndex < 0)
        return;

    auto applyValues = [&](int channelIdx, int boostEnIdx, int boostCharIdx, int atkStepIdx,
                           int wahEnIdx, int octEnIdx, int psEnIdx, int thallEnIdx, int boostFuzzIdx,
                           float inputTrim, float preampGain, float headroom, float grind,
                           float thump, float bite, float clank, float midRoar, float tight,
                           float ampSag, float air, float output,
                           float bass, float mid, float treble, float presence, float lowMidCut,
                           float gateThr, float gateRel,
                           float boostDrv, float boostLvl, float boostTone,
                           float wahSens, float wahPeak, float wahMix,
                           float psSens, float psDepth) {
        const int resolvedThall = (channelIdx == 2) ? 1 : thallEnIdx;
        const int resolvedFuzz  = (boostCharIdx == 4) ? 1 : boostFuzzIdx;

        setChoiceIndex("channel", channelIdx);
        setChoiceIndex("boost_en", boostEnIdx);
        setChoiceIndex("boost_char", boostCharIdx);
        setChoiceIndex("atk_step", atkStepIdx);
        setChoiceIndex("wah_en", wahEnIdx);
        setChoiceIndex("oct_en", octEnIdx);
        setChoiceIndex("ps_en", psEnIdx);
        setChoiceIndex("thall_en", resolvedThall);
        setChoiceIndex("boost_fuzz", resolvedFuzz);

        setParamValue("input_trim", inputTrim);
        setParamValue("preamp_gain", preampGain);
        setParamValue("headroom", headroom);
        setParamValue("grind", grind);
        setParamValue("thump", thump);
        setParamValue("bite", bite);
        setParamValue("clank", clank);
        setParamValue("mid_roar", midRoar);
        setParamValue("tight", tight);
        setParamValue("amp_sag", ampSag);
        setParamValue("air", air);
        setParamValue("output", output);

        setParamValue("bass", bass);
        setParamValue("mid", mid);
        setParamValue("treble", treble);
        setParamValue("presence", presence);
        setParamValue("low_mid_cut", lowMidCut);
        setParamValue("gate_thr", gateThr);
        setParamValue("gate_rel", gateRel);

        setParamValue("boost_drv", boostDrv);
        setParamValue("boost_lvl", boostLvl);
        setParamValue("boost_tone", boostTone);
        setParamValue("wah_sens", wahSens);
        setParamValue("wah_peak", wahPeak);
        setParamValue("wah_mix", wahMix);
        setParamValue("ps_sens", psSens);
        setParamValue("ps_depth", psDepth);
    };

    if (presetIndex < factoryCount) {
        const auto& pr = factory[static_cast<size_t>(presetIndex)];
        applyValues(pr.channelIdx, pr.boostEnIdx, pr.boostCharIdx, pr.atkStepIdx,
                    pr.wahEnIdx, pr.octEnIdx, pr.psEnIdx, pr.thallEnIdx, pr.boostFuzzIdx,
                    pr.inputTrim, pr.preampGain, pr.headroom, pr.grind,
                    pr.thump, pr.bite, pr.clank, pr.midRoar, pr.tight,
                    pr.ampSag, pr.air, pr.output,
                    pr.bass, pr.mid, pr.treble, pr.presence, pr.lowMidCut,
                    pr.gateThr, pr.gateRel,
                    pr.boostDrv, pr.boostLvl, pr.boostTone,
                    pr.wahSens, pr.wahPeak, pr.wahMix,
                    pr.psSens, pr.psDepth);
    } else {
        const size_t userIdx = static_cast<size_t>(presetIndex - factoryCount);
        if (userIdx >= userPresets.size())
            return;
        const auto& pr = userPresets[userIdx];
        applyValues(pr.channelIdx, pr.boostEnIdx, pr.boostCharIdx, pr.atkStepIdx,
                    pr.wahEnIdx, pr.octEnIdx, pr.psEnIdx, pr.thallEnIdx, pr.boostFuzzIdx,
                    pr.inputTrim, pr.preampGain, pr.headroom, pr.grind,
                    pr.thump, pr.bite, pr.clank, pr.midRoar, pr.tight,
                    pr.ampSag, pr.air, pr.output,
                    pr.bass, pr.mid, pr.treble, pr.presence, pr.lowMidCut,
                    pr.gateThr, pr.gateRel,
                    pr.boostDrv, pr.boostLvl, pr.boostTone,
                    pr.wahSens, pr.wahPeak, pr.wahMix,
                    pr.psSens, pr.psDepth);
    }

    repaint();
}

void Roots96AudioProcessorEditor::openSavePresetDialog() {
    savePresetDialog = std::make_unique<juce::AlertWindow>(
        u8("Сохранить пресет"),
        u8("Введите название пользовательского пресета:"),
        juce::MessageBoxIconType::NoIcon);

    savePresetDialog->addTextEditor("name", u8("My Tone"), u8("Название:"));
    savePresetDialog->addButton(u8("Сохранить"), 1, juce::KeyPress(juce::KeyPress::returnKey));
    savePresetDialog->addButton(u8("Отмена"), 0, juce::KeyPress(juce::KeyPress::escapeKey));

    juce::Component::SafePointer<Roots96AudioProcessorEditor> safeThis(this);
    savePresetDialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safeThis](int result) {
            if (safeThis == nullptr || safeThis->savePresetDialog == nullptr)
                return;

            if (result == 1) {
                juce::String name = safeThis->savePresetDialog->getTextEditorContents("name").trim();
                if (name.isEmpty())
                    name = u8("My Tone");

                UserPreset pr;
                pr.name         = name;
                pr.channelIdx   = safeThis->getChoiceIndex("channel", 0);
                pr.boostEnIdx   = safeThis->getChoiceIndex("boost_en", 1);
                pr.boostCharIdx = safeThis->getChoiceIndex("boost_char", 3);
                pr.atkStepIdx   = safeThis->getChoiceIndex("atk_step", 2);
                pr.wahEnIdx     = safeThis->getChoiceIndex("wah_en", 0);
                pr.octEnIdx     = safeThis->getChoiceIndex("oct_en", 0);
                pr.psEnIdx      = safeThis->getChoiceIndex("ps_en", 0);
                pr.thallEnIdx   = (pr.channelIdx == 2) ? 1 : safeThis->getChoiceIndex("thall_en", 0);
                pr.boostFuzzIdx = (pr.boostCharIdx == 4) ? 1 : safeThis->getChoiceIndex("boost_fuzz", 0);

                pr.inputTrim    = safeThis->getParamPlainValue("input_trim", 5.0f);
                pr.preampGain   = safeThis->getParamPlainValue("preamp_gain", 6.5f);
                pr.headroom     = safeThis->getParamPlainValue("headroom", 4.5f);
                pr.grind        = safeThis->getParamPlainValue("grind", 6.5f);
                pr.thump        = safeThis->getParamPlainValue("thump", 6.0f);
                pr.bite         = safeThis->getParamPlainValue("bite", 5.5f);
                pr.clank        = safeThis->getParamPlainValue("clank", 5.0f);
                pr.midRoar      = safeThis->getParamPlainValue("mid_roar", 4.5f);
                pr.tight        = safeThis->getParamPlainValue("tight", 5.5f);
                pr.ampSag       = safeThis->getParamPlainValue("amp_sag", 4.5f);
                pr.air          = safeThis->getParamPlainValue("air", 4.5f);
                pr.output       = safeThis->getParamPlainValue("output", 5.5f);

                pr.bass         = safeThis->getParamPlainValue("bass", 6.0f);
                pr.mid          = safeThis->getParamPlainValue("mid", 4.0f);
                pr.treble       = safeThis->getParamPlainValue("treble", 6.0f);
                pr.presence     = safeThis->getParamPlainValue("presence", 6.0f);
                pr.lowMidCut    = safeThis->getParamPlainValue("low_mid_cut", 5.5f);
                pr.gateThr      = safeThis->getParamPlainValue("gate_thr", 3.5f);
                pr.gateRel      = safeThis->getParamPlainValue("gate_rel", 2.5f);

                pr.boostDrv     = safeThis->getParamPlainValue("boost_drv", 4.0f);
                pr.boostLvl     = safeThis->getParamPlainValue("boost_lvl", 4.5f);
                pr.boostTone    = safeThis->getParamPlainValue("boost_tone", 5.5f);
                pr.wahSens      = safeThis->getParamPlainValue("wah_sens", 6.5f);
                pr.wahPeak      = safeThis->getParamPlainValue("wah_peak", 7.0f);
                pr.wahMix       = safeThis->getParamPlainValue("wah_mix", 8.0f);
                pr.psSens       = safeThis->getParamPlainValue("ps_sens", 7.0f);
                pr.psDepth      = safeThis->getParamPlainValue("ps_depth", 6.5f);

                size_t savedIdx = safeThis->userPresets.size();
                bool replaced = false;
                for (size_t i = 0; i < safeThis->userPresets.size(); ++i) {
                    if (safeThis->userPresets[i].name.equalsIgnoreCase(name)) {
                        safeThis->userPresets[i] = pr;
                        savedIdx = i;
                        replaced = true;
                        break;
                    }
                }
                if (!replaced)
                    safeThis->userPresets.push_back(std::move(pr));

                safeThis->saveUserPresets();
                const int newId = static_cast<int>(getFactoryPresets().size() + savedIdx + 1);
                safeThis->refreshPresetBox(newId);
            }

            safeThis->savePresetDialog.reset();
        }), true);
}

void Roots96AudioProcessorEditor::deleteSelectedUserPreset() {
    const int idx = presetBox.getSelectedId() - 1;
    const int factoryCount = static_cast<int>(getFactoryPresets().size());
    const int userIdx = idx - factoryCount;
    if (userIdx < 0 || userIdx >= static_cast<int>(userPresets.size()))
        return;

    userPresets.erase(userPresets.begin() + userIdx);
    saveUserPresets();
    refreshPresetBox(1);
}

void Roots96AudioProcessorEditor::applyChaosPreset(int idx) {
    const auto& list = getChaosPresets();
    const int count = static_cast<int>(list.size());
    if (count <= 0)
        return;

    chaosPresetIndex = ((idx % count) + count) % count;
    const auto& pr = list[static_cast<size_t>(chaosPresetIndex)];

    setParamValue("chaos_panic", pr.panic);
    setParamValue("chaos_amount", pr.chaos);
    setParamValue("chaos_speed", pr.speed);
    setParamValue("chaos_rise", pr.rise);
    setChoiceIndex("chaos_oct", pr.octave);
    setParamValue("chaos_mix", pr.dryWet);
    setParamValue("chaos_out", pr.outputDb);
    setChoiceIndex("chaos_en", pr.enabled ? 1 : 0);

    for (auto& k : chaosKnobs) {
        if (!k.slider || audioProcessor.apvts.getParameter(k.paramId) != nullptr)
            continue;
        const juce::String pid(k.paramId);
        if (pid == "chaos_panic")  k.slider->setValue(pr.panic, juce::sendNotificationSync);
        if (pid == "chaos_amount") k.slider->setValue(pr.chaos, juce::sendNotificationSync);
        if (pid == "chaos_speed")  k.slider->setValue(pr.speed, juce::sendNotificationSync);
        if (pid == "chaos_rise")   k.slider->setValue(pr.rise, juce::sendNotificationSync);
        if (pid == "chaos_mix")    k.slider->setValue(pr.dryWet, juce::sendNotificationSync);
        if (pid == "chaos_out")    k.slider->setValue(pr.outputDb, juce::sendNotificationSync);
    }

    repaint();
}

void Roots96AudioProcessorEditor::updateTunerFromAudio() {
    const int n = static_cast<int>(tunerScratch.size());
    audioProcessor.copyTunerSamples(tunerScratch.data(), n);
    const float hz = detectPitchYin(tunerScratch.data(), n, audioProcessor.getSampleRateForUi());

    if (hz <= 0.0f) {
        detectedHz *= 0.85f;
        if (detectedHz < 1.0f) {
            detectedHz = 0.0f;
            detectedNote = "--";
        }
        return;
    }

    detectedHz = detectedHz > 0.0f ? (detectedHz * 0.65f + hz * 0.35f) : hz;
    const float refHz = tunerRefIdx == 0 ? 432.0f : (tunerRefIdx == 2 ? 442.0f : 440.0f);
    const float midiExact = 69.0f + 12.0f * std::log2(detectedHz / refHz);
    const int midiNearest = juce::roundToInt(midiExact);
    const float cents = juce::jlimit(-50.0f, 50.0f, (midiExact - static_cast<float>(midiNearest)) * 100.0f);
    smoothedCents = smoothedCents * 0.6f + cents * 0.4f;

    static const char* kNotes[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int noteIdx = ((midiNearest % 12) + 12) % 12;
    const int octave = (midiNearest / 12) - 1;
    detectedNote = juce::String(kNotes[noteIdx]) + juce::String(octave);
}

void Roots96AudioProcessorEditor::timerCallback() {
    const int chIdx = getChoiceIndex("channel", 0);
    const juce::String chName = [&]() -> juce::String {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->choices[juce::jlimit(0, p->choices.size() - 1, chIdx)];
        }
        return "JUNGLE";
    }();
    const bool thallMode = (chIdx == 2) || chName.toUpperCase().contains("THALL")
                           || (getChoiceIndex("thall_en", 0) > 0);

    auto* powerRawTimer = audioProcessor.apvts.getRawParameterValue("power");
    const bool pwr = powerRawTimer != nullptr
                         ? (powerRawTimer->load() >= 0.5f)
                         : ((!toggles.empty() && toggles[0].button) ? toggles[0].button->getToggleState() : true);

    bool needsRepaint = false;
    if (chIdx != lastChannelIndex || pwr != lastPowerState) {
        lastChannelIndex = chIdx;
        lastPowerState = pwr;
        if (spriteLookAndFeel) {
            const juce::Colour accent = !pwr
                ? juce::Colour(0xff6b707a)
                : (thallMode ? juce::Colour(0xff4cc3ff) : getChannelColour(chIdx, chName));
            spriteLookAndFeel->setAccentColour(accent);
        }
        needsRepaint = true;
    }

    const float irTarget = irDrawerOpen ? 1.0f : 0.0f;
    const float chaosTarget = chaosDrawerOpen ? 1.0f : 0.0f;
    bool drawerChanged = false;

    if (std::abs(irDrawerProgress - irTarget) > 0.002f) {
        irDrawerProgress += (irTarget - irDrawerProgress) * 0.28f;
        drawerChanged = true;
    } else if (irDrawerProgress != irTarget) {
        irDrawerProgress = irTarget;
        drawerChanged = true;
    }

    if (std::abs(chaosDrawerProgress - chaosTarget) > 0.002f) {
        chaosDrawerProgress += (chaosTarget - chaosDrawerProgress) * 0.28f;
        drawerChanged = true;
    } else if (chaosDrawerProgress != chaosTarget) {
        chaosDrawerProgress = chaosTarget;
        drawerChanged = true;
    }

    if (drawerChanged) {
        layoutDrawers();
        needsRepaint = true;
    }

    if (chaosDrawerOpen && chaosDrawerTab == 1) {
        updateTunerFromAudio();
        needsRepaint = true;
    }

    if (needsRepaint)
        repaint();
}

bool Roots96AudioProcessorEditor::isRageChannel(int channelIndex, const juce::String& channelName) const {
    const auto upper = channelName.toUpperCase();
    if (upper.contains("THALL"))
        return false;
    if (upper.contains("RAGE"))
        return true;
    if (upper.contains("JUNGLE"))
        return false;
    return channelIndex == 1;
}

juce::Colour Roots96AudioProcessorEditor::getChannelColour(int channelIndex,
                                                           const juce::String& channelName) const {
    if (channelName.toUpperCase().contains("THALL") || channelIndex == 2)
        return juce::Colour(0xff4cc3ff);
    return isRageChannel(channelIndex, channelName)
               ? juce::Colour(0xffe05a47)
               : juce::Colour(0xffe0b84c);
}

void Roots96AudioProcessorEditor::loadSprites() {
    backgroundSprite   = loadFirstValidImage({ "roots96_panel_bg_png", "roots96_panel_bg" });
    plateBgSprite      = loadFirstValidImage({ "roots96_plate_bg_png", "roots96_plate_bg" });
    plateDarkBgSprite  = loadFirstValidImage({ "roots96_plate_dark_bg_png", "roots96_plate_dark_bg" });
    logoSprite         = loadFirstValidImage({ "logo_strip_png", "roots96_logo_strip_png" });
    logoBezelSprite    = loadFirstValidImage({ "roots96_logo_bezel_strip_png" });
    dividerStripSprite = loadFirstValidImage({ "roots96_divider_strip_png" });
    screwStripSprite   = loadFirstValidImage({ "roots96_screw_strip_png" });
    ledStripSprite     = loadFirstValidImage({ "roots96_led_strip_png" });
    badgeStripSprite   = loadFirstValidImage({ "badge_strip_png", "roots96_badge_strip_png" });
    atkFrameSprite     = loadFirstValidImage({ "roots96_atk_frame_png" });
    boostFrameSprite   = loadFirstValidImage({ "roots96_boost_frame_png" });
    meterFrameSprite   = loadFirstValidImage({ "roots96_meter_frame_strip_png" });
    statusFrameSprite  = loadFirstValidImage({ "roots96_status_frame_png" });
    glowStripSprite    = loadFirstValidImage({ "roots96_glow_strip_png" });

    knobSprite   = loadFirstValidImage({ "roots96_knob_strip_png", "knob_strip_png" });
    toggleSprite = loadFirstValidImage({ "roots96_btn_md_strip_png", "btn_md_strip_png" });

    if (knobSprite.isValid() || toggleSprite.isValid()) {
        spriteLookAndFeel = std::make_unique<SpriteLookAndFeel>(knobSprite, toggleSprite);
        spriteLookAndFeel->setAccentColour(juce::Colour(0xffd8ccb6));

        if (knobSprite.isValid()) {
            for (auto& k : knobs)
                if (k.slider) k.slider->setLookAndFeel(spriteLookAndFeel.get());
            for (auto& k : irKnobs)
                if (k.slider) k.slider->setLookAndFeel(spriteLookAndFeel.get());
            for (auto& k : chaosKnobs)
                if (k.slider) k.slider->setLookAndFeel(spriteLookAndFeel.get());
        }
    }
}

void Roots96AudioProcessorEditor::addToggle(const char* paramId, const char* label) {
    ToggleSlot slot;
    slot.paramId = paramId;
    slot.label = label;

    slot.button = std::make_unique<juce::ToggleButton>(label);
    addChildComponent(*slot.button);
    slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.apvts, paramId, *slot.button);

    toggles.push_back(std::move(slot));
}

void Roots96AudioProcessorEditor::buildControls() {
    auto addKnob = [&](const char* paramId, const char* label) {
        KnobSlot slot;
        slot.paramId = paramId;
        slot.label = label;

        slot.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                       juce::Slider::TextBoxBelow);
        slot.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 15);
        slot.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        slot.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        slot.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        slot.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        slot.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        addAndMakeVisible(*slot.slider);
        slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.apvts, paramId, *slot.slider);

        knobs.push_back(std::move(slot));
    };

    auto addChoice = [&](const char* paramId, const char* label) {
        ChoiceSlot slot;
        slot.paramId = paramId;
        slot.label = label;

        slot.combo = std::make_unique<juce::ComboBox>();
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter(paramId))) {
            slot.combo->addItemList(param->choices, 1);
        }
        addChildComponent(*slot.combo);
        slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.apvts, paramId, *slot.combo);

        choices.push_back(std::move(slot));
    };

    addToggle("power", "PWR");

    addKnob("input_trim", "TRIM");
    addKnob("preamp_gain", "GAIN");
    addKnob("headroom", "HEADROOM");
    addKnob("grind", "GRIND");
    addKnob("thump", "THUMP");
    addKnob("bite", "BITE");
    addKnob("clank", "CLANK");
    addKnob("mid_roar", "ROAR");
    addKnob("tight", "TIGHT");
    addKnob("amp_sag", "SAG");
    addKnob("air", "AIR");
    addKnob("output", "OUT");

    addKnob("bass", "BASS");
    addKnob("mid", "MID");
    addKnob("treble", "TREB");
    addKnob("presence", "PRES");
    addKnob("low_mid_cut", "LOW MID");
    addKnob("gate_thr", "GATE THR");
    addKnob("gate_rel", "GATE REL");

    addKnob("boost_drv", "DRV");
    addKnob("boost_lvl", "LVL");
    addKnob("boost_tone", "TONE");
    addKnob("wah_sens", "SENS");
    addKnob("wah_peak", "PEAK");
    addKnob("wah_mix", "MIX");
    addKnob("ps_sens", "PS SENS");
    addKnob("ps_depth", "PS DEPTH");

    addChoice("channel", "CHAN");
    addChoice("boost_en", "BOOST");
    addChoice("boost_char", "CHAR");
    addChoice("atk_step", "ATK");
    addChoice("wah_en", "WAH");
    addChoice("oct_en", "OCT");
    addChoice("ps_en", "PITCH");
}

void Roots96AudioProcessorEditor::buildIrDrawerControls() {
    const struct { const char* paramId; const char* label; } defs[] {
        { "ir_mix", "MIX" },
        { "ir_trim", "TRIM" },
        { "ir_hpf",  "HPF" },
        { "ir_lpf",  "LPF" }
    };

    for (const auto& d : defs) {
        IrKnob k;
        k.paramId = d.paramId;
        k.label = d.label;

        k.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                  juce::Slider::TextBoxBelow);
        k.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 16);
        k.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        k.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        k.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        k.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        k.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        addChildComponent(*k.slider);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.apvts, d.paramId, *k.slider);

        irKnobs.push_back(std::move(k));
    }
}

void Roots96AudioProcessorEditor::buildChaosDrawerControls() {
    const struct {
        const char* paramId;
        const char* label;
        float minVal;
        float maxVal;
        float defaultVal;
    } defs[] {
        { "chaos_panic",  "PANIC",   0.0f,  10.0f,   0.0f },
        { "chaos_amount", "CHAOS",   0.0f,  10.0f,   0.0f },
        { "chaos_speed",  "SPEED",   0.0f,  10.0f,   2.5f },
        { "chaos_rise",   "RISE",    0.0f,  10.0f,   1.0f },
        { "chaos_mix",    "DRY/WET", 0.0f, 100.0f, 100.0f },
        { "chaos_out",    "OUTPUT", -12.0f,  12.0f,   0.0f }
    };

    for (const auto& d : defs) {
        ChaosKnob k;
        k.paramId = d.paramId;
        k.label = d.label;
        k.minVal = d.minVal;
        k.maxVal = d.maxVal;
        k.defaultVal = d.defaultVal;

        k.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                  juce::Slider::TextBoxBelow);
        k.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
        k.slider->setRange(k.minVal, k.maxVal, 0.01);
        k.slider->setValue(k.defaultVal, juce::dontSendNotification);
        k.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        k.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        k.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        k.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        k.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        addChildComponent(*k.slider);
        if (audioProcessor.apvts.getParameter(k.paramId) != nullptr) {
            k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, k.paramId, *k.slider);
        }

        chaosKnobs.push_back(std::move(k));
    }
}

void Roots96AudioProcessorEditor::configureTooltips() {
    auto tipForParam = [](const juce::String& id, const juce::String& fallback) -> juce::String {
        if (id == "power")       return u8("Питание / байпас");
        if (id == "channel")     return u8("Канал: Jungle / Rage / Thall");
        if (id == "input_trim")  return u8("Входной уровень");
        if (id == "preamp_gain") return u8("Гейн преампа");
        if (id == "output")      return u8("Выходной уровень");
        return fallback;
    };

    for (auto& k : knobs) {
        if (k.slider) {
            const auto range = k.slider->getRange();
            k.slider->setTooltip(k.label + ": " + tipForParam(k.paramId, k.label)
                                 + " (" + juce::String(range.getStart(), 1) + ".."
                                 + juce::String(range.getEnd(), 1) + ")");
        }
    }
}

void Roots96AudioProcessorEditor::openIrFileDialog() {
    irFileChooser = std::make_unique<juce::FileChooser>(
        u8("Выбрать импульс кабинета (.wav)"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.wav");

    const auto chooserFlags = juce::FileBrowserComponent::openMode
                            | juce::FileBrowserComponent::canSelectFiles;
    irFileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& fc) {
        const auto result = fc.getResult();
        if (result.existsAsFile()) {
            audioProcessor.loadImpulseResponse(result);
            repaint();
        }
    });
}

bool Roots96AudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files) {
    for (const auto& path : files)
        if (path.toLowerCase().endsWith(".wav"))
            return true;
    return false;
}

void Roots96AudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int) {
    for (const auto& path : files) {
        const juce::File f(path);
        if (f.existsAsFile() && f.hasFileExtension(".wav")) {
            audioProcessor.loadImpulseResponse(f);
            irDrawerOpen = true;
            chaosDrawerOpen = false;
            layoutDrawers();
            repaint();
            break;
        }
    }
}

bool Roots96AudioProcessorEditor::handleDrawersMouseDown(const juce::MouseEvent& event) {
    const auto pos = event.getPosition();

    if (chaosButtonRect.contains(pos)) {
        chaosDrawerOpen = !chaosDrawerOpen;
        if (chaosDrawerOpen)
            irDrawerOpen = false;
        layoutDrawers();
        repaint();
        return true;
    }

    if (irButtonRect.contains(pos)) {
        irDrawerOpen = !irDrawerOpen;
        if (irDrawerOpen)
            chaosDrawerOpen = false;
        layoutDrawers();
        repaint();
        return true;
    }

    if (chaosDrawerProgress > 0.05f) {
        if (chaosDrawerRect.contains(pos)) {
            if (chaosCloseRect.contains(pos)) {
                chaosDrawerOpen = false;
                layoutDrawers();
                repaint();
                return true;
            }
            if (chaosTabChaosRect.contains(pos)) {
                chaosDrawerTab = 0;
                layoutDrawers();
                repaint();
                return true;
            }
            if (chaosTabTunerRect.contains(pos)) {
                chaosDrawerTab = 1;
                layoutDrawers();
                updateTunerFromAudio();
                repaint();
                return true;
            }

            if (chaosDrawerTab == 0) {
                if (chaosEnableRect.contains(pos)) {
                    if (chaosMomentaryMode) {
                        chaosMomPwrActive = true;
                        setChoiceIndex("chaos_en", 1);
                    } else {
                        const int next = getChoiceIndex("chaos_en", 0) > 0 ? 0 : 1;
                        setChoiceIndex("chaos_en", next);
                    }
                    repaint();
                    return true;
                }
                if (chaosModeRect.contains(pos)) {
                    chaosMomentaryMode = !chaosMomentaryMode;
                    chaosMomOctActive = false;
                    chaosMomPwrActive = false;
                    repaint();
                    return true;
                }
                if (chaosPresetRect.contains(pos)) {
                    applyChaosPreset(chaosPresetIndex + 1);
                    return true;
                }
                for (int i = 0; i < 3; ++i) {
                    if (chaosOctRects[static_cast<size_t>(i)].contains(pos)) {
                        if (chaosMomentaryMode) {
                            chaosMomOctActive = true;
                            setChoiceIndex("chaos_oct", i == 0 ? 1 : i);
                        } else {
                            setChoiceIndex("chaos_oct", i);
                        }
                        repaint();
                        return true;
                    }
                }
            } else {
                for (int i = 0; i < 3; ++i) {
                    if (tunerRefRects[static_cast<size_t>(i)].contains(pos)) {
                        tunerRefIdx = i;
                        repaint();
                        return true;
                    }
                }
            }
            return true;
        }
        chaosDrawerOpen = false;
        layoutDrawers();
        repaint();
        return true;
    }

    if (irDrawerProgress > 0.05f) {
        if (!irDrawerRect.contains(pos)) {
            irDrawerOpen = false;
            layoutDrawers();
            repaint();
            return true;
        }
        if (irCloseRect.contains(pos)) {
            irDrawerOpen = false;
            layoutDrawers();
            repaint();
            return true;
        }
        if (irLoadRect.contains(pos)) {
            openIrFileDialog();
            return true;
        }
        if (irClearRect.contains(pos)) {
            audioProcessor.clearImpulseResponse();
            repaint();
            return true;
        }
        if (irEnableRect.contains(pos)) {
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                    audioProcessor.apvts.getParameter("ir_en"))) {
                const int next = p->getIndex() == 0 ? 1 : 0;
                setChoiceIndex("ir_en", next);
                repaint();
            }
            return true;
        }
        return true;
    }

    return false;
}

void Roots96AudioProcessorEditor::mouseDown(const juce::MouseEvent& event) {
    if (handleDrawersMouseDown(event))
        return;

    const auto pos = event.getPosition();

    if (!toggles.empty() && toggles[0].button != nullptr && toggles[0].bounds.contains(pos)) {
        auto* btn = toggles[0].button.get();
        btn->setToggleState(!btn->getToggleState(), juce::sendNotificationSync);
        repaint();
        return;
    }

    for (size_t cIdx = 0; cIdx < choices.size(); ++cIdx) {
        auto& slot = choices[cIdx];
        if (slot.combo == nullptr || !slot.bounds.contains(pos))
            continue;

        const int numItems = slot.combo->getNumItems();
        if (numItems <= 0)
            return;

        const juce::String paramId = slot.paramId;
        if (event.mods.isPopupMenu()) {
            juce::PopupMenu menu;
            for (int i = 0; i < numItems; ++i) {
                const int itemId = i + 1;
                menu.addItem(itemId, slot.combo->getItemText(i), true,
                             slot.combo->getSelectedItemIndex() == i);
            }

            const auto targetBounds = slot.bounds;
            juce::Component::SafePointer<Roots96AudioProcessorEditor> safeThis(this);
            menu.showMenuAsync(juce::PopupMenu::Options()
                                   .withTargetComponent(this)
                                   .withTargetScreenArea(localAreaToGlobal(targetBounds)),
                               [safeThis, paramId, cIdx](int resultId) {
                                   if (safeThis == nullptr || resultId <= 0)
                                       return;
                                   const int idx = resultId - 1;
                                   if (cIdx < safeThis->choices.size()
                                       && safeThis->choices[cIdx].combo != nullptr) {
                                       safeThis->choices[cIdx].combo->setSelectedItemIndex(
                                           idx, juce::sendNotificationSync);
                                   }
                                   safeThis->setChoiceIndex(paramId.toRawUTF8(), idx);
                                   if (paramId == "channel")
                                       safeThis->setChoiceIndex("thall_en", idx == 2 ? 1 : 0);
                                   if (paramId == "boost_char")
                                       safeThis->setChoiceIndex("boost_fuzz", idx == 4 ? 1 : 0);
                                   safeThis->repaint();
                               });
        } else if (isToggleEffectParam(paramId) && numItems == 2) {
            const int nextIdx = slot.combo->getSelectedItemIndex() == 0 ? 1 : 0;
            slot.combo->setSelectedItemIndex(nextIdx, juce::sendNotificationSync);
            setChoiceIndex(paramId.toRawUTF8(), nextIdx);
            repaint();
        } else {
            const int nextIdx = (slot.combo->getSelectedItemIndex() + 1) % numItems;
            slot.combo->setSelectedItemIndex(nextIdx, juce::sendNotificationSync);
            setChoiceIndex(paramId.toRawUTF8(), nextIdx);
            if (paramId == "channel")
                setChoiceIndex("thall_en", nextIdx == 2 ? 1 : 0);
            if (paramId == "boost_char")
                setChoiceIndex("boost_fuzz", nextIdx == 4 ? 1 : 0);
            repaint();
        }
        return;
    }
}

void Roots96AudioProcessorEditor::mouseUp(const juce::MouseEvent& event) {
    juce::ignoreUnused(event);
    if (chaosMomentaryMode && (chaosMomOctActive || chaosMomPwrActive)) {
        if (chaosMomPwrActive)
            setChoiceIndex("chaos_en", 0);
        chaosMomOctActive = false;
        chaosMomPwrActive = false;
        repaint();
    }
}

void Roots96AudioProcessorEditor::drawToggleSwitch(juce::Graphics& g,
                                                   const juce::Rectangle<float>& bounds,
                                                   const juce::String& label,
                                                   bool isOn,
                                                   juce::Colour ledColour) const {
    g.setColour(juce::Colour(0xff121317));
    g.fillRoundedRectangle(bounds, 2.0f);
    g.setColour(isOn ? juce::Colour(0x55ffffff) : juce::Colour(0x24ffffff));
    g.drawRoundedRectangle(bounds.reduced(0.6f), 2.0f, 1.0f);

    const float swW = 18.0f;
    const float swH = juce::jmin(34.0f, bounds.getHeight() - 10.0f);
    const juce::Rectangle<float> swRect(bounds.getX() + 6.0f,
                                        bounds.getCentreY() - swH * 0.5f,
                                        swW, swH);

    g.setColour(juce::Colour(0xff08090c));
    g.fillRoundedRectangle(swRect, 2.5f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(swRect.reduced(0.5f), 2.5f, 0.8f);

    const float leverH = swH * 0.44f;
    const float leverY = isOn ? (swRect.getY() + 2.0f) : (swRect.getBottom() - leverH - 2.0f);
    const juce::Rectangle<float> lever(swRect.getX() + 2.5f, leverY, swW - 5.0f, leverH);
    g.setColour(isOn ? juce::Colour(0xffe6dfd0) : juce::Colour(0xff6b707a));
    g.fillRoundedRectangle(lever, 1.8f);

    const juce::Rectangle<float> led(swRect.getRight() + 6.0f,
                                     bounds.getCentreY() - 3.5f,
                                     7.0f, 7.0f);
    g.setColour(isOn ? ledColour : juce::Colour(0xff34373f));
    g.fillEllipse(led);
    if (isOn) {
        g.setColour(ledColour.withAlpha(0.35f));
        g.fillEllipse(led.expanded(3.0f));
    }

    const float textX = led.getRight() + 7.0f;
    const float textW = juce::jmax(10.0f, bounds.getRight() - textX - 4.0f);
    const juce::Rectangle<int> labelRect(juce::roundToInt(textX),
                                         juce::roundToInt(bounds.getY() + 3.0f),
                                         juce::roundToInt(textW),
                                         juce::roundToInt(bounds.getHeight() * 0.48f));
    const juce::Rectangle<int> stateRect(juce::roundToInt(textX),
                                         juce::roundToInt(bounds.getCentreY() - 1.0f),
                                         juce::roundToInt(textW),
                                         juce::roundToInt(bounds.getHeight() * 0.42f));

    g.setColour(isOn ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    g.drawFittedText(label, labelRect, juce::Justification::centredLeft, 1);

    g.setColour(isOn ? ledColour : juce::Colour(0xff7f8590));
    g.setFont(Roots96Ui::makePanelFont(8.0f, true));
    g.drawFittedText(isOn ? "ON" : "OFF", stateRect, juce::Justification::centredLeft, 1);
}

void Roots96AudioProcessorEditor::drawVentSlots(juce::Graphics& g,
                                                 const juce::Rectangle<int>& area,
                                                 juce::Colour tint) const {
    const int slotW = 3;
    const int gap = 7;
    const int padY = 10;
    const int h = juce::jmax(10, area.getHeight() - padY * 2);
    const int y = area.getY() + padY;

    int x = area.getX() + 10;
    while (x + slotW <= area.getRight() - 10) {
        g.setColour(juce::Colour(0xd007080a));
        g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y),
                               static_cast<float>(slotW), static_cast<float>(h), 1.0f);
        g.setColour(tint.withAlpha(0.14f));
        g.drawVerticalLine(x + slotW, static_cast<float>(y + 2), static_cast<float>(y + h - 2));
        x += slotW + gap;
    }
}

void Roots96AudioProcessorEditor::drawSpriteFallbackBackground(juce::Graphics& g) const {
    juce::ColourGradient grad(juce::Colour(0xff23252a), 0.0f, 0.0f,
                             juce::Colour(0xff0b0c0e), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(grad);
    g.fillAll();
}

void Roots96AudioProcessorEditor::layoutDrawers() {
    const int drawerW = 308;
    const int irVisibleW = juce::roundToInt(drawerW * irDrawerProgress);
    const int chaosVisibleW = juce::roundToInt(drawerW * chaosDrawerProgress);

    irDrawerRect = juce::Rectangle<int>(getWidth() - irVisibleW, 0, drawerW, getHeight());
    chaosDrawerRect = juce::Rectangle<int>(chaosVisibleW - drawerW, 0, drawerW, getHeight());

    const bool irActive = irDrawerProgress > 0.02f;
    const bool chaosActive = chaosDrawerProgress > 0.02f;
    const bool irShowControls = irDrawerProgress > 0.35f;
    const bool chaosShowControls = chaosDrawerProgress > 0.35f && chaosDrawerTab == 0;

    const bool showPresets = (!irActive || !presetPanelRect.intersects(irDrawerRect))
                             && (!chaosActive || !presetPanelRect.intersects(chaosDrawerRect));
    presetBox.setVisible(showPresets);
    applyPresetButton.setVisible(showPresets);
    savePresetButton.setVisible(showPresets);
    deletePresetButton.setVisible(showPresets);

    for (auto& k : knobs) {
        if (k.slider == nullptr)
            continue;
        const bool overlapsIr = irActive && k.bounds.intersects(irDrawerRect);
        const bool overlapsChaos = chaosActive && k.bounds.intersects(chaosDrawerRect);
        k.slider->setVisible(!overlapsIr && !overlapsChaos);
    }

    // Правая шторка (IR)
    {
        const int pad = 14;
        const int innerX = irDrawerRect.getX() + pad;
        const int innerW = drawerW - pad * 2;

        irCloseRect  = juce::Rectangle<int>(irDrawerRect.getRight() - 40, 14, 26, 26);
        irEnableRect = juce::Rectangle<int>(innerX, 56, innerW, 38);
        irLoadRect   = juce::Rectangle<int>(innerX, 146, (innerW - 8) / 2, 32);
        irClearRect  = juce::Rectangle<int>(irLoadRect.getRight() + 8, 146, (innerW - 8) / 2, 32);

        const int gridTop = 212;
        const int cellW = innerW / 2;
        const int cellH = 126;

        for (size_t i = 0; i < irKnobs.size(); ++i) {
            const int col = static_cast<int>(i % 2);
            const int row = static_cast<int>(i / 2);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 4,
                                                gridTop + row * cellH + 20,
                                                cellW - 8, cellH - 24);
            irKnobs[i].bounds = r;
            if (irKnobs[i].slider) {
                irKnobs[i].slider->setBounds(r);
                irKnobs[i].slider->setVisible(irShowControls);
            }
        }
    }

    // Левая шторка (CHAOS + TUNER)
    {
        const int pad = 14;
        const int innerX = chaosDrawerRect.getX() + pad;
        const int innerW = drawerW - pad * 2;

        chaosCloseRect    = juce::Rectangle<int>(chaosDrawerRect.getRight() - 40, 14, 26, 26);
        chaosTabChaosRect = juce::Rectangle<int>(innerX, 48, (innerW - 6) / 2, 28);
        chaosTabTunerRect = juce::Rectangle<int>(chaosTabChaosRect.getRight() + 6, 48, (innerW - 6) / 2, 28);

        chaosPresetRect = juce::Rectangle<int>(innerX, 86, innerW, 30);
        chaosEnableRect = juce::Rectangle<int>(innerX, 124, (innerW - 8) / 2, 36);
        chaosModeRect   = juce::Rectangle<int>(chaosEnableRect.getRight() + 8, 124, (innerW - 8) / 2, 36);

        const int octW = (innerW - 12) / 3;
        for (int i = 0; i < 3; ++i)
            chaosOctRects[static_cast<size_t>(i)] = juce::Rectangle<int>(innerX + i * (octW + 6), 168, octW, 30);

        const int gridTop = 216;
        const int cellW = innerW / 3;
        const int cellH = 122;
        for (size_t i = 0; i < chaosKnobs.size(); ++i) {
            const int col = static_cast<int>(i % 3);
            const int row = static_cast<int>(i / 3);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 3,
                                                gridTop + row * cellH + 18,
                                                cellW - 6, cellH - 22);
            chaosKnobs[i].bounds = r;
            if (chaosKnobs[i].slider) {
                chaosKnobs[i].slider->setBounds(r);
                chaosKnobs[i].slider->setVisible(chaosShowControls);
            }
        }

        const int refW = (innerW - 12) / 3;
        for (int i = 0; i < 3; ++i)
            tunerRefRects[static_cast<size_t>(i)] = juce::Rectangle<int>(innerX + i * (refW + 6), 360, refW, 30);
    }
}

void Roots96AudioProcessorEditor::paintIrDrawer(juce::Graphics& g, juce::Colour accent) {
    if (irDrawerProgress <= 0.001f)
        return;

    const auto panel = irDrawerRect.toFloat();
    g.setColour(juce::Colour(0xff0d0e12));
    g.fillRect(panel);

    g.setColour(accent.withAlpha(0.75f));
    g.drawLine(panel.getX(), panel.getY(), panel.getX(), panel.getBottom(), 1.5f);

    g.setColour(juce::Colour(0xfff5ebd6));
    g.setFont(Roots96Ui::makePanelFont(12.5f, true));
    g.drawText("IR CABINET LOADER", irDrawerRect.getX() + 14, 16, 210, 22, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff1b1d23));
    g.fillRoundedRectangle(irCloseRect.toFloat(), 3.0f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(irCloseRect.toFloat(), 3.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.drawText("X", irCloseRect, juce::Justification::centred);

    auto* irEnRaw = audioProcessor.apvts.getRawParameterValue("ir_en");
    const bool irOn = irEnRaw != nullptr && irEnRaw->load() > 0.5f;
    drawToggleSwitch(g, irEnableRect.toFloat(), "CAB IR", irOn, accent);

    g.setColour(juce::Colour(0xff13151a));
    g.fillRoundedRectangle(static_cast<float>(irDrawerRect.getX() + 14), 104.0f,
                           static_cast<float>(irDrawerRect.getWidth() - 28), 34.0f, 3.0f);
    g.setColour(juce::Colour(0x28ffffff));
    g.drawRoundedRectangle(static_cast<float>(irDrawerRect.getX() + 14), 104.0f,
                           static_cast<float>(irDrawerRect.getWidth() - 28), 34.0f, 3.0f, 1.0f);
    g.setColour(audioProcessor.hasImpulseResponse() ? accent : juce::Colour(0xff9c9587));
    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    g.drawFittedText(audioProcessor.getCurrentIrName(),
                     irDrawerRect.getX() + 20, 108, irDrawerRect.getWidth() - 40, 26,
                     juce::Justification::centredLeft, 1);

    auto drawBtn = [&](const juce::Rectangle<int>& r, const juce::String& txt, bool highlight) {
        g.setColour(highlight ? juce::Colour(0xff23262e) : juce::Colour(0xff16181e));
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(highlight ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
        g.setColour(highlight ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText(txt, r, juce::Justification::centred);
    };

    drawBtn(irLoadRect, "LOAD .WAV", true);
    drawBtn(irClearRect, "CLEAR", false);

    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    for (const auto& k : irKnobs) {
        if (k.slider && k.slider->isVisible()) {
            const auto lbl = k.bounds.withY(k.bounds.getY() - 17).withHeight(14);
            g.setColour(juce::Colour(0xffe6dfd0));
            g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
        }
    }

    g.setColour(juce::Colour(0xff8d877b));
    g.setFont(Roots96Ui::makePanelFont(8.5f));
    g.drawText(u8("Перетащи .wav в окно для быстрой загрузки"),
               irDrawerRect.getX() + 14, getHeight() - 30, irDrawerRect.getWidth() - 28, 18,
               juce::Justification::centredLeft);
}

void Roots96AudioProcessorEditor::paintChaosDrawer(juce::Graphics& g, juce::Colour accent) {
    if (chaosDrawerProgress <= 0.001f)
        return;

    const auto panel = chaosDrawerRect.toFloat();
    g.setColour(juce::Colour(0xff0d0e12));
    g.fillRect(panel);

    g.setColour(accent.withAlpha(0.75f));
    g.drawLine(panel.getRight(), panel.getY(), panel.getRight(), panel.getBottom(), 1.5f);

    g.setColour(juce::Colour(0xfff5ebd6));
    g.setFont(Roots96Ui::makePanelFont(12.5f, true));
    g.drawText("ROOTS CHAOS V1.1", chaosDrawerRect.getX() + 14, 16, 210, 22, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff1b1d23));
    g.fillRoundedRectangle(chaosCloseRect.toFloat(), 3.0f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(chaosCloseRect.toFloat(), 3.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.drawText("X", chaosCloseRect, juce::Justification::centred);

    auto drawTab = [&](const juce::Rectangle<int>& r, const juce::String& txt, bool active) {
        g.setColour(active ? juce::Colour(0xff23262e) : juce::Colour(0xff14161b));
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(active ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
        g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffb8b0a2));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText(txt, r, juce::Justification::centred);
    };

    drawTab(chaosTabChaosRect, "CHAOS", chaosDrawerTab == 0);
    drawTab(chaosTabTunerRect, "TUNER", chaosDrawerTab == 1);

    if (chaosDrawerTab == 0) {
        const auto& presets = getChaosPresets();
        const int safeIdx = juce::jlimit(0, static_cast<int>(presets.size()) - 1, chaosPresetIndex);
        const auto& pr = presets[static_cast<size_t>(safeIdx)];
        g.setColour(juce::Colour(0xff15171c));
        g.fillRoundedRectangle(chaosPresetRect.toFloat(), 3.0f);
        g.setColour(juce::Colour(0x44ffffff));
        g.drawRoundedRectangle(chaosPresetRect.toFloat(), 3.0f, 1.0f);
        g.setColour(juce::Colour(0xfffff6e5));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText("PRESET: " + juce::String(pr.name), chaosPresetRect.reduced(8, 0), juce::Justification::centredLeft);

        const bool enOn = getChoiceIndex("chaos_en", 0) > 0;
        drawToggleSwitch(g, chaosEnableRect.toFloat(), "CHAOS", enOn, accent);

        g.setColour(juce::Colour(0xff15171c));
        g.fillRoundedRectangle(chaosModeRect.toFloat(), 3.0f);
        g.setColour(chaosMomentaryMode ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(chaosModeRect.toFloat(), 3.0f, 1.0f);
        g.setColour(chaosMomentaryMode ? juce::Colour(0xfffff6e5) : juce::Colour(0xffe6dfd0));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText(chaosMomentaryMode ? "MODE: MOMENTARY" : "MODE: LATCH", chaosModeRect, juce::Justification::centred);

        const int curOct = getChoiceIndex("chaos_oct", 0);
        const char* octLabels[3] { "OCT OFF", "+1 OCT", "+2 OCT" };
        for (int i = 0; i < 3; ++i) {
            const auto r = chaosOctRects[static_cast<size_t>(i)];
            const bool sel = curOct == i;
            g.setColour(sel ? accent : juce::Colour(0xff17191f));
            g.fillRoundedRectangle(r.toFloat(), 3.0f);
            g.setColour(sel ? accent : juce::Colour(0x28ffffff));
            g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
            g.setColour(sel ? juce::Colour(0xff0b0c0e) : juce::Colour(0xffe6dfd0));
            g.setFont(Roots96Ui::makePanelFont(9.5f, true));
            g.drawText(octLabels[i], r, juce::Justification::centred);
        }

        g.setFont(Roots96Ui::makePanelFont(9.0f, true));
        for (const auto& k : chaosKnobs) {
            if (k.slider && k.slider->isVisible()) {
                const auto lbl = k.bounds.withY(k.bounds.getY() - 16).withHeight(14);
                g.setColour(juce::Colour(0xffe6dfd0));
                g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
            }
        }
    } else {
        const auto meterRect = juce::Rectangle<float>(static_cast<float>(chaosDrawerRect.getX() + 14), 100.0f,
                                                    static_cast<float>(chaosDrawerRect.getWidth() - 28), 235.0f);
        g.setColour(juce::Colour(0xff121419));
        g.fillRoundedRectangle(meterRect, 5.0f);
        g.setColour(juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(meterRect, 5.0f, 1.0f);

        g.setColour(juce::Colour(0xfffff6e5));
        g.setFont(Roots96Ui::makeBadgeFont(48.0f));
        g.drawText(detectedNote, meterRect.withHeight(110.0f).translated(0.0f, 18.0f), juce::Justification::centred);

        const juce::String hzText = detectedHz > 1.0f
            ? juce::String(detectedHz, 1) + " Hz"
            : "--.- Hz";
        g.setColour(accent);
        g.setFont(Roots96Ui::makePanelFont(13.0f, true));
        g.drawText(hzText, meterRect.withY(meterRect.getY() + 118.0f).withHeight(24.0f), juce::Justification::centred);

        const auto bar = meterRect.reduced(18.0f, 0.0f).withY(meterRect.getY() + 166.0f).withHeight(24.0f);
        g.setColour(juce::Colour(0xff090a0d));
        g.fillRoundedRectangle(bar, 3.0f);

        const float norm = (smoothedCents + 50.0f) / 100.0f;
        const float markerX = bar.getX() + juce::jlimit(0.0f, 1.0f, norm) * bar.getWidth();
        const bool inTune = detectedHz > 1.0f && std::abs(smoothedCents) < 4.0f;

        g.setColour(juce::Colour(0x44ffffff));
        g.drawVerticalLine(juce::roundToInt(bar.getCentreX()), bar.getY(), bar.getBottom());

        g.setColour(inTune ? juce::Colour(0xff38d977) : accent);
        g.fillRoundedRectangle(markerX - 4.0f, bar.getY() - 2.0f, 8.0f, bar.getHeight() + 4.0f, 2.0f);

        const char* refLabels[3] { "432 Hz", "440 Hz", "442 Hz" };
        for (int i = 0; i < 3; ++i) {
            const auto r = tunerRefRects[static_cast<size_t>(i)];
            const bool sel = tunerRefIdx == i;
            g.setColour(sel ? accent : juce::Colour(0xff17191f));
            g.fillRoundedRectangle(r.toFloat(), 3.0f);
            g.setColour(sel ? accent : juce::Colour(0x28ffffff));
            g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
            g.setColour(sel ? juce::Colour(0xff0b0c0e) : juce::Colour(0xffe6dfd0));
            g.setFont(Roots96Ui::makePanelFont(9.5f, true));
            g.drawText(refLabels[i], r, juce::Justification::centred);
        }
    }
}

void Roots96AudioProcessorEditor::paint(juce::Graphics& g) {
    const auto full = getLocalBounds().toFloat();

    if (backgroundSprite.isValid()) {
        g.drawImage(backgroundSprite, full, juce::RectanglePlacement::stretchToFit);
    } else {
        drawSpriteFallbackBackground(g);
    }

    const int channelIndex = getChoiceIndex("channel", 0);
    const juce::String channelName = [&]() -> juce::String {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->choices[juce::jlimit(0, p->choices.size() - 1, channelIndex)];
        }
        return "JUNGLE";
    }();

    const bool thallMode = (channelIndex == 2) || channelName.toUpperCase().contains("THALL")
                           || (getChoiceIndex("thall_en", 0) > 0);
    const bool rageMode  = !thallMode && isRageChannel(channelIndex, channelName);

    auto* powerRaw = audioProcessor.apvts.getRawParameterValue("power");
    const bool powerOn = powerRaw != nullptr
                             ? (powerRaw->load() >= 0.5f)
                             : ((!toggles.empty() && toggles[0].button) ? toggles[0].button->getToggleState() : true);
    const juce::Colour neutralAccent = !powerOn
                                           ? juce::Colour(0xff6b707a)
                                           : (thallMode ? juce::Colour(0xff4cc3ff) : juce::Colour(0xffd8ccb6));
    const juce::Colour ledAccent = powerOn
                                       ? (thallMode ? juce::Colour(0xff4cc3ff)
                                                    : (rageMode ? juce::Colour(0xffe05a47)
                                                                : juce::Colour(0xffe0b84c)))
                                       : juce::Colour(0xff6b707a);

    const juce::String boostCharText = [&]() -> juce::String {
        for (const auto& c : choices) {
            if (c.paramId == "boost_char" && c.combo != nullptr)
                return c.combo->getText();
        }
        return {};
    }();
    const juce::Colour boostLedColour = powerOn
                                          ? getBoostCharColour(boostCharText, ledAccent)
                                          : juce::Colour(0xff6b707a);

    const bool irActive = irDrawerProgress > 0.02f;
    const bool chaosActive = chaosDrawerProgress > 0.02f;

    auto drawDarkWoodPlate = [&](const juce::Rectangle<int>& rect, float woodOpacity, float /*veilAlpha*/) {
        if (rect.isEmpty())
            return;
        g.setColour(juce::Colour(0xff16181d));
        g.fillRect(rect);
        if (plateBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(juce::jmin(0.45f, woodOpacity));
            g.drawImage(plateBgSprite, rect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }
    };

    if (!headBannerRect.isEmpty()) {
        if (!rageMode && !thallMode && powerOn) {
            juce::ColourGradient metalGrad(juce::Colour(0xff6b6f76), 0.0f, static_cast<float>(headBannerRect.getY()),
                                           juce::Colour(0xff383b41), 0.0f, static_cast<float>(headBannerRect.getBottom()), false);
            g.setGradientFill(metalGrad);
            g.fillRect(headBannerRect);
            if (plateBgSprite.isValid()) {
                juce::Graphics::ScopedSaveState s(g);
                g.setOpacity(0.26f);
                g.drawImage(plateBgSprite, headBannerRect.toFloat(), juce::RectanglePlacement::stretchToFit);
            }
            g.setColour(juce::Colour(0x30ffffff));
            g.drawLine(static_cast<float>(headBannerRect.getX()), static_cast<float>(headBannerRect.getY() + 1),
                       static_cast<float>(headBannerRect.getRight()), static_cast<float>(headBannerRect.getY() + 1), 1.0f);
        } else {
            drawDarkWoodPlate(headBannerRect, 0.55f, rageMode ? 0.55f : 0.35f);
        }
        g.setColour(juce::Colour(0xcc000000));
        g.drawRect(headBannerRect.toFloat(), 1.2f);

        const auto chassis = headBannerRect.reduced(34, 34);
        g.setColour((!rageMode && !thallMode && powerOn) ? juce::Colour(0xaa1a1c21) : juce::Colour(0xff0b0c0f));
        g.fillRoundedRectangle(chassis.toFloat(), 4.0f);
        g.setColour((!rageMode && !thallMode && powerOn) ? juce::Colour(0x55ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(chassis.toFloat().reduced(0.6f), 4.0f, 1.0f);

        const int badgeFrame = getLogoFrameIndex(powerOn, rageMode, thallMode);

        if (logoBezelSprite.isValid()) {
            const auto bezelFrame = extractFrameSafe(logoBezelSprite, badgeFrame, 3);
            if (bezelFrame.isValid()) {
                g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                g.drawImageWithin(bezelFrame,
                                  chassis.getX(), chassis.getY(),
                                  chassis.getWidth(), chassis.getHeight(),
                                  juce::RectanglePlacement::centred);
            }
        }

        {
            juce::Graphics::ScopedSaveState clipState(g);
            g.reduceClipRegion(chassis.reduced(4, 4));
            const int ventPadY = 12;
            const int ventH = juce::jmax(12, chassis.getHeight() - ventPadY * 2);
            const int ventY = chassis.getY() + ventPadY;

            const int leftW = headBadgeRect.getX() - (chassis.getX() + 12);
            if (leftW >= 14) {
                const auto leftVent = juce::Rectangle<int>(chassis.getX() + 12, ventY, leftW, ventH);
                drawVentSlots(g, leftVent, (!rageMode && !thallMode && powerOn) ? juce::Colour(0xffe6dfd0) : juce::Colour(0xffffffff));
            }

            const int rightLimit = chassis.getRight() - 12;
            const int rightW = rightLimit - (headBadgeRect.getRight() + 12);
            if (rightW >= 14) {
                const auto rightVent = juce::Rectangle<int>(headBadgeRect.getRight() + 12, ventY, rightW, ventH);
                drawVentSlots(g, rightVent, (!rageMode && !thallMode && powerOn) ? juce::Colour(0xffe6dfd0) : juce::Colour(0xffffffff));
            }
        }

        if (!headBadgeRect.isEmpty()) {
            if (logoSprite.isValid()) {
                const auto logoFrame = extractFrameSafe(logoSprite, badgeFrame, 3);
                if (logoFrame.isValid()) {
                    auto target = headBadgeRect.toFloat();
                    const float aspect = static_cast<float>(logoFrame.getWidth()) /
                                         static_cast<float>(juce::jmax(1, logoFrame.getHeight()));
                    const float fittedW = juce::jmin(target.getWidth(), target.getHeight() * aspect);
                    const float fittedH = fittedW / aspect;
                    target = juce::Rectangle<float>(
                        std::round(target.getCentreX() - fittedW * 0.5f),
                        std::round(target.getCentreY() - fittedH * 0.5f),
                        std::round(fittedW),
                        std::round(fittedH));

                    g.setColour(juce::Colour(0xff101114));
                    g.fillRoundedRectangle(target.expanded(3.0f, 2.0f), 4.0f);

                    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                    g.setOpacity(1.0f);
                    g.drawImage(logoFrame, target, juce::RectanglePlacement::stretchToFit);

                    g.setColour(powerOn ? ledAccent.withAlpha(0.85f) : juce::Colour(0x55ffffff));
                    g.drawRoundedRectangle(target.reduced(0.5f), 4.0f, 1.4f);
                }
            } else {
                const auto badgeFloat = headBadgeRect.toFloat();
                g.setColour(juce::Colour(0xff15171c));
                g.fillRoundedRectangle(badgeFloat, 4.0f);
                g.setColour(ledAccent.withAlpha(0.75f));
                g.drawRoundedRectangle(badgeFloat.reduced(0.8f), 4.0f, 1.0f);
                g.setColour(juce::Colour(0xffcbbd9f));
                g.setFont(Roots96Ui::makePanelFont(10.0f, true));
                g.drawText("CUSTOM SHOP", badgeFloat.getX(), badgeFloat.getY() + 8.0f,
                           badgeFloat.getWidth(), 16.0f, juce::Justification::centred);
                g.setColour(juce::Colour(0xfffff7e8));
                g.setFont(Roots96Ui::makeBadgeFont(38.0f));
                g.drawText("ROOTS-96", badgeFloat.toNearestInt(), juce::Justification::centred);
            }
        }

        if (!presetPanelRect.isEmpty()
            && (!irActive || !presetPanelRect.intersects(irDrawerRect))
            && (!chaosActive || !presetPanelRect.intersects(chaosDrawerRect))) {
            const auto pf = presetPanelRect.toFloat();
            g.setColour(juce::Colour(0xf40e1014));
            g.fillRoundedRectangle(pf, 4.0f);
            g.setColour(juce::Colour(0x28ffffff));
            g.drawRoundedRectangle(pf.reduced(0.6f), 4.0f, 1.0f);
            g.setColour(juce::Colour(0xffcbbd9f));
            g.setFont(Roots96Ui::makePanelFont(8.5f, true));
            g.drawText("PRESET", presetPanelRect.getX() + 8, presetPanelRect.getY() + 4,
                       120, 12, juce::Justification::centredLeft);
        }
    }

    if (!stripBarRect.isEmpty()) {
        g.setColour(juce::Colour(0xf80b0c0f));
        g.fillRect(stripBarRect);
        g.setColour(juce::Colour(0x24ffffff));
        g.drawRect(stripBarRect.toFloat(), 1.0f);

        if (!chaosButtonRect.isEmpty()) {
            const bool chaosOn = getChoiceIndex("chaos_en", 0) > 0;
            const bool active = chaosDrawerOpen || chaosOn;
            g.setColour(active ? juce::Colour(0xff1e2128) : juce::Colour(0xff131519));
            g.fillRoundedRectangle(chaosButtonRect.toFloat(), 2.0f);
            g.setColour(active ? juce::Colour(0x66ffffff) : juce::Colour(0x24ffffff));
            g.drawRoundedRectangle(chaosButtonRect.toFloat().reduced(0.6f), 2.0f, 1.0f);
            g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
            g.setFont(Roots96Ui::makePanelFont(9.0f, true));
            g.drawText(chaosOn ? "ROOTS-96" : "CHAOS", chaosButtonRect, juce::Justification::centred);
        }

        if (!toggles.empty())
            drawToggleSwitch(g, toggles[0].bounds.toFloat(), "PWR", powerOn, ledAccent);

        for (const auto& c : choices) {
            if (c.combo == nullptr)
                continue;
            const auto r = c.bounds.toFloat();
            const int idx = c.combo->getSelectedItemIndex();
            const bool isToggle = isToggleEffectParam(c.paramId);

            if (isToggle) {
                const bool active = idx > 0;
                const juce::Colour led = (c.paramId == "boost_en") ? boostLedColour : ledAccent;
                drawToggleSwitch(g, r, c.label, active, led);
            } else {
                const bool isChannel = c.paramId == "channel";
                const bool active = isChannel ? true : (idx > 0);
                const juce::Colour channelLed = powerOn
                    ? (thallMode ? juce::Colour(0xff4cc3ff)
                                 : (rageMode ? juce::Colour(0xffe34b3d) : juce::Colour(0xffffc84a)))
                    : juce::Colour(0xff555963);
                g.setColour(active ? juce::Colour(0xff1a1c22) : juce::Colour(0xff131519));
                g.fillRoundedRectangle(r, 2.0f);
                g.setColour(isChannel ? channelLed.withAlpha(powerOn ? 0.95f : 0.35f)
                                      : (active ? juce::Colour(0x55ffffff) : juce::Colour(0x24ffffff)));
                g.drawRoundedRectangle(r.reduced(0.6f), 2.0f, isChannel ? 1.2f : 1.0f);
                if (isChannel) {
                    const auto led = juce::Rectangle<float>(r.getX() + 10.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
                    if (powerOn) {
                        g.setColour(channelLed.withAlpha(0.24f));
                        g.fillEllipse(led.expanded(5.0f));
                    }
                    g.setColour(powerOn ? channelLed : juce::Colour(0xff34373f));
                    g.fillEllipse(led);
                    g.setColour(juce::Colour(0x88ffffff));
                    g.fillEllipse(led.reduced(2.0f).translated(-1.0f, -1.0f));
                    g.setColour(juce::Colour(0xfffff2dc));
                    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
                    g.drawFittedText(c.label + ": " + c.combo->getText().toUpperCase(),
                                     r.withTrimmedLeft(24.0f).reduced(3.0f, 1.0f).toNearestInt(),
                                     juce::Justification::centred, 1);
                } else {
                    g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
                    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
                    g.drawFittedText(c.label + ": " + c.combo->getText().toUpperCase(),
                                     r.reduced(4.0f, 1.0f).toNearestInt(), juce::Justification::centred, 1);
                }
            }
        }

        if (!irButtonRect.isEmpty()) {
            const bool irOn = getChoiceIndex("ir_en", 0) > 0;
            const bool active = irDrawerOpen || irOn;
            g.setColour(active ? juce::Colour(0xff1e2128) : juce::Colour(0xff131519));
            g.fillRoundedRectangle(irButtonRect.toFloat(), 2.0f);
            g.setColour(active ? juce::Colour(0x66ffffff) : juce::Colour(0x24ffffff));
            g.drawRoundedRectangle(irButtonRect.toFloat().reduced(0.6f), 2.0f, 1.0f);
            g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
            g.setFont(Roots96Ui::makePanelFont(9.0f, true));
            g.drawText(irOn ? "IR: ON" : "IR", irButtonRect, juce::Justification::centred);
        }
    }

    auto drawSection = [&](const juce::Rectangle<int>& rect, const juce::String& title) {
        if (rect.isEmpty())
            return;
        drawDarkWoodPlate(rect, 0.35f, 0.0f);
        g.setColour(juce::Colour(0x22ffffff));
        g.drawRect(rect.toFloat(), 1.0f);
        g.setColour(juce::Colour(0xffcbbd9f));
        g.setFont(Roots96Ui::makePanelFont(10.0f, true));
        g.drawText(title, rect.getX() + 14, rect.getY() + 7, rect.getWidth() - 28, 16,
                   juce::Justification::centredLeft);
    };

    drawSection(preampSectionRect, "01 // PREAMP & VOICING");
    drawSection(dynamicsSectionRect, "02 // DYNAMICS, AUTO-WAH & DYNAMIC PITCH");

    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
    for (const auto& k : knobs) {
        if ((irActive && k.bounds.intersects(irDrawerRect))
            || (chaosActive && k.bounds.intersects(chaosDrawerRect)))
            continue;
        const auto lbl = k.bounds.withY(k.bounds.getY() - 18).withHeight(14);
        g.setColour(juce::Colour(0xffe6dfd0));
        g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
    }

    if (irActive || chaosActive) {
        g.setColour(juce::Colours::black.withAlpha(0.50f * juce::jmax(irDrawerProgress, chaosDrawerProgress)));
        g.fillRect(getLocalBounds());
    }

    paintChaosDrawer(g, neutralAccent);
    paintIrDrawer(g, neutralAccent);
}

void Roots96AudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(14);

    const int bannerH = juce::jlimit(168, 240, area.getHeight() / 3 + 12);
    headBannerRect = area.removeFromTop(bannerH);

    const int presetW = 360;
    const int presetH = 48;
    const int presetX = headBannerRect.getCentreX() - presetW / 2;
    const int presetY = headBannerRect.getY() + 18;
    presetPanelRect = juce::Rectangle<int>(presetX, presetY, presetW, presetH);

    const int btnW = 62;
    const int gapBtn = 6;
    const int comboW = juce::jmax(120, presetW - 16 - (btnW + gapBtn) * 3);
    presetBox.setBounds(presetX + 8, presetY + 18, comboW, 24);
    applyPresetButton.setBounds(presetBox.getRight() + gapBtn, presetY + 18, btnW, 24);
    savePresetButton.setBounds(applyPresetButton.getRight() + gapBtn, presetY + 18, btnW, 24);
    deletePresetButton.setBounds(savePresetButton.getRight() + gapBtn, presetY + 18, btnW, 24);

    const int badgeTop = presetPanelRect.getBottom() + 8;
    const int badgeBottom = headBannerRect.getBottom() - 18;
    const int badgeH = juce::jmax(72, badgeBottom - badgeTop);
    const int badgeW = juce::jmin(490, headBannerRect.getWidth() - 120);
    headBadgeRect = juce::Rectangle<int>(
        headBannerRect.getCentreX() - badgeW / 2,
        badgeTop + (badgeH - juce::jmin(badgeH, 104)) / 2,
        badgeW, juce::jmin(badgeH, 104));

    area.removeFromTop(6);

    stripBarRect = area.removeFromTop(66);
    auto stripInner = stripBarRect.reduced(12, 8);

    chaosButtonRect = stripInner.removeFromLeft(86);
    stripInner.removeFromLeft(8);

    irButtonRect = stripInner.removeFromRight(78);
    stripInner.removeFromRight(8);

    if (!toggles.empty()) {
        const auto pwrRect = stripInner.removeFromLeft(102).withTrimmedLeft(6);
        toggles[0].bounds = pwrRect;
    }

    stripInner.removeFromLeft(8);

    if (!choices.empty()) {
        const int colW = stripInner.getWidth() / static_cast<int>(choices.size());
        for (size_t i = 0; i < choices.size(); ++i) {
            const auto r = juce::Rectangle<int>(
                stripInner.getX() + static_cast<int>(i) * colW + 3,
                stripInner.getY(),
                juce::jmax(84, colW - 6),
                stripInner.getHeight());
            choices[i].bounds = r;
        }
    }

    area.removeFromTop(8);

    const int gap = 8;
    const int secH = juce::jmax(136, (area.getHeight() - gap) / 2);
    preampSectionRect   = area.removeFromTop(secH);
    area.removeFromTop(gap);
    dynamicsSectionRect = area;

    auto layoutRow = [](const juce::Rectangle<int>& sec,
                        std::vector<KnobSlot>& list,
                        size_t startIdx, size_t count) {
        if (sec.isEmpty() || startIdx >= list.size())
            return;
        const size_t endIdx = juce::jmin(list.size(), startIdx + count);
        const int n = static_cast<int>(endIdx - startIdx);
        if (n <= 0)
            return;

        const auto rowRect = sec.reduced(12, 0).withTrimmedTop(36).withTrimmedBottom(6);
        const int cellW = rowRect.getWidth() / n;

        for (int i = 0; i < n; ++i) {
            const auto& slot = list[startIdx + static_cast<size_t>(i)];
            const auto r = juce::Rectangle<int>(
                rowRect.getX() + i * cellW + 2,
                rowRect.getY() + 18,
                juce::jmax(48, cellW - 4),
                juce::jmax(62, rowRect.getHeight() - 20));
            list[startIdx + static_cast<size_t>(i)].bounds = r;
            if (slot.slider)
                slot.slider->setBounds(r);
        }
    };

    layoutRow(preampSectionRect, knobs, 0, 12);
    layoutRow(dynamicsSectionRect, knobs, 12, knobs.size() - 12);

    layoutDrawers();
}
