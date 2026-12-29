#include "PluginProcessor.h"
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
      apvts(*this, nullptr, "Parameters", createParameterLayout()) {
    irDelayBuffer.setSize(2, 192000);
    irDelayBuffer.clear();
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

juce::AudioProcessorValueTreeState::ParameterLayout Roots96AudioProcessor::createParameterLayout() {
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

float Roots96AudioProcessor::getParam(const char* id, float fallback) const noexcept {
    auto* raw = apvts.getRawParameterValue(id);
    return raw != nullptr ? raw->load() : fallback;
}

int Roots96AudioProcessor::getChoiceParam(const char* id, int fallback) const noexcept {
    auto* raw = apvts.getRawParameterValue(id);
    return raw != nullptr ? juce::roundToInt(raw->load()) : fallback;
}

void Roots96AudioProcessor::resetDspStates() {
    hpStateL = hpStateR = 0.0f;
    lpStateL = lpStateR = 0.0f;
    bassStateL = bassStateR = 0.0f;
    midStateL = midStateR = 0.0f;
    trebleStateL = trebleStateR = 0.0f;
    presenceStateL = presenceStateR = 0.0f;
    lowMidStateL = lowMidStateR = 0.0f;
    cabLpL = cabLpR = 0.0f;
    cabHpL = cabHpR = 0.0f;

    wahEnv = 0.0f;
    wahBpL = wahBpR = 0.0f;
    wahLpL = wahLpR = 0.0f;

    octSubFlip = false;
    octPrevSample = 0.0f;
    octPhase = 0.0f;

    phaserPhase = 0.0f;
    flangerPhase = 0.0f;
    std::fill(flangerLineL.begin(), flangerLineL.end(), 0.0f);
    std::fill(flangerLineR.begin(), flangerLineR.end(), 0.0f);
    flangerWriteIdx = 0;

    chaosPhase = 0.0f;
    chaosEnv = 0.0f;
    chaosNoiseState = 0.0f;

    gateEnv = 0.0f;
    sagEnv = 0.0f;

    revLpL = revLpR = 0.0f;
    shimLpL = shimLpR = 0.0f;
    std::fill(revLineL.begin(), revLineL.end(), 0.0f);
    std::fill(revLineR.begin(), revLineR.end(), 0.0f);
    revWriteIdx = 0;

    std::fill(dlyLineL.begin(), dlyLineL.end(), 0.0f);
    std::fill(dlyLineR.begin(), dlyLineR.end(), 0.0f);
    dlyWriteIdx = 0;
    dlyLpL = dlyLpR = 0.0f;
}

void Roots96AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = sampleRate > 1000.0 ? sampleRate : 44100.0;

    const int maxDelaySamples = juce::jmax(1, static_cast<int>(currentSampleRate * 2.0) + 16);
    flangerLineL.assign(static_cast<size_t>(maxDelaySamples), 0.0f);
    flangerLineR.assign(static_cast<size_t>(maxDelaySamples), 0.0f);
    revLineL.assign(static_cast<size_t>(maxDelaySamples), 0.0f);
    revLineR.assign(static_cast<size_t>(maxDelaySamples), 0.0f);
    dlyLineL.assign(static_cast<size_t>(maxDelaySamples), 0.0f);
    dlyLineR.assign(static_cast<size_t>(maxDelaySamples), 0.0f);

    irDelayBuffer.setSize(2, maxDelaySamples, false, true, true);
    irReadPos = 0;
    irWritePos = 0;

    std::fill(tunerBuffer.begin(), tunerBuffer.end(), 0.0f);
    tunerWritePos = 0;

    resetDspStates();
}

void Roots96AudioProcessor::releaseResources() {}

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

void Roots96AudioProcessor::loadImpulseResponse(const juce::File& file) {
    if (!file.existsAsFile())
        return;

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr)
        return;

    const int numSamples = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, 131072));
    if (numSamples <= 0)
        return;

    const juce::SpinLock::ScopedLockType lock(irLock);
    irDataL.assign(static_cast<size_t>(numSamples), 0.0f);
    irDataR.assign(static_cast<size_t>(numSamples), 0.0f);

    juce::AudioBuffer<float> temp(juce::jmax(1, static_cast<int>(reader->numChannels)), numSamples);
    reader->read(&temp, 0, numSamples, 0, true, true);

    float peak = 0.0001f;
    for (int ch = 0; ch < temp.getNumChannels(); ++ch) {
        const float* p = temp.getReadPointer(ch);
        for (int i = 0; i < numSamples; ++i)
            peak = juce::jmax(peak, std::abs(p[i]));
    }
    const float norm = 0.75f / peak;

    const float* lSrc = temp.getReadPointer(0);
    const float* rSrc = temp.getNumChannels() > 1 ? temp.getReadPointer(1) : lSrc;
    for (int i = 0; i < numSamples; ++i) {
        irDataL[static_cast<size_t>(i)] = lSrc[i] * norm;
        irDataR[static_cast<size_t>(i)] = rSrc[i] * norm;
    }

    currentIrName = file.getFileName();
    setChoiceIndex("ir_en", 1);
}

void Roots96AudioProcessor::clearImpulseResponse() {
    const juce::SpinLock::ScopedLockType lock(irLock);
    irDataL.clear();
    irDataR.clear();
    currentIrName = "NO IR LOADED";
}

bool Roots96AudioProcessor::hasImpulseResponse() const noexcept {
    const juce::SpinLock::ScopedLockType lock(irLock);
    return !irDataL.empty();
}

juce::String Roots96AudioProcessor::getCurrentIrName() const {
    const juce::SpinLock::ScopedLockType lock(irLock);
    return currentIrName;
}

void Roots96AudioProcessor::setChoiceIndex(const char* paramId, int index) {
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(paramId))) {
        const int clamped = juce::jlimit(0, choice->choices.size() - 1, index);
        const float norm = choice->convertTo0to1(static_cast<float>(clamped));
        choice->beginChangeGesture();
        choice->setValueNotifyingHost(norm);
        choice->endChangeGesture();
    }
}

void Roots96AudioProcessor::copyTunerSamples(float* dest, int maxSamples) const noexcept {
    if (dest == nullptr || maxSamples <= 0)
        return;
    const int n = juce::jmin(maxSamples, static_cast<int>(tunerBuffer.size()));
    const int start = (tunerWritePos - n + static_cast<int>(tunerBuffer.size()))
                      % static_cast<int>(tunerBuffer.size());
    for (int i = 0; i < n; ++i) {
        const int idx = (start + i) % static_cast<int>(tunerBuffer.size());
        dest[i] = tunerBuffer[static_cast<size_t>(idx)];
    }
}

void Roots96AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const float sr = static_cast<float>(currentSampleRate);
    const bool powerOn = getChoiceParam("power", 1) > 0;

    if (!powerOn) {
        for (int i = 0; i < numSamples; ++i) {
            const float inL = buffer.getSample(0, i);
            const float inR = numChannels > 1 ? buffer.getSample(1, i) : inL;
            const int tIdx = tunerWritePos % static_cast<int>(tunerBuffer.size());
            tunerBuffer[static_cast<size_t>(tIdx)] = 0.5f * (inL + inR);
            tunerWritePos = (tunerWritePos + 1) % static_cast<int>(tunerBuffer.size());
            writeStereoSample(buffer, i, inL, inR);
        }
        return;
    }

    const int channelIdx = getChoiceParam("channel", 0);
    const bool thallMode = (channelIdx == 2) || (getChoiceParam("thall_en", 0) > 0);
    const bool rageMode = !thallMode && (channelIdx == 1);

    const float trim01 = clamp01(getParam("input_trim", 5.0f) * 0.1f);
    const float gain01 = clamp01(getParam("preamp_gain", 6.5f) * 0.1f);
    const float headroom01 = clamp01(getParam("headroom", 4.5f) * 0.1f);
    const float grind01 = clamp01(getParam("grind", 6.5f) * 0.1f);
    const float thump01 = clamp01(getParam("thump", 6.0f) * 0.1f);
    const float bite01 = clamp01(getParam("bite", 5.5f) * 0.1f);
    const float clank01 = clamp01(getParam("clank", 5.0f) * 0.1f);
    const float roar01 = clamp01(getParam("mid_roar", 4.5f) * 0.1f);
    const float tight01 = clamp01(getParam("tight", 5.5f) * 0.1f);
    const float sag01 = clamp01(getParam("amp_sag", 4.5f) * 0.1f);
    const float air01 = clamp01(getParam("air", 4.5f) * 0.1f);
    const float out01 = clamp01(getParam("output", 5.5f) * 0.1f);

    const float bass01 = clamp01(getParam("bass", 6.0f) * 0.1f);
    const float mid01 = clamp01(getParam("mid", 4.0f) * 0.1f);
    const float treb01 = clamp01(getParam("treble", 6.0f) * 0.1f);
    const float pres01 = clamp01(getParam("presence", 6.0f) * 0.1f);
    const float lowMidCut01 = clamp01(getParam("low_mid_cut", 5.5f) * 0.1f);
    const float gateThr01 = clamp01(getParam("gate_thr", 3.5f) * 0.1f);
    const float gateRel01 = clamp01(getParam("gate_rel", 2.5f) * 0.1f);

    const bool boostEn = getChoiceParam("boost_en", 1) > 0;
    const int boostChar = getChoiceParam("boost_char", 3);
    const bool fuzzEn = (boostChar == 4) || (getChoiceParam("boost_fuzz", 0) > 0);
    const int atkStep = getChoiceParam("atk_step", 2);
    const float boostDrv01 = clamp01(getParam("boost_drv", 4.0f) * 0.1f);
    const float boostLvl01 = clamp01(getParam("boost_lvl", 4.5f) * 0.1f);
    const float boostTone01 = clamp01(getParam("boost_tone", 10.0f) * 0.1f);

    const bool wahEn = getChoiceParam("wah_en", 0) > 0;
    const float wahSens01 = clamp01(getParam("wah_sens", 6.5f) * 0.1f);
    const float wahPeak01 = clamp01(getParam("wah_peak", 7.0f) * 0.1f);
    const float wahMix01 = clamp01(getParam("wah_mix", 8.0f) * 0.1f);

    const bool octEn = getChoiceParam("oct_en", 0) > 0;
    const bool psEn = getChoiceParam("ps_en", 0) > 0;
    const float psSens01 = clamp01(getParam("ps_sens", 7.0f) * 0.1f);
    const float psDepth01 = clamp01(getParam("ps_depth", 6.5f) * 0.1f);

    const bool chaosEn = getChoiceParam("chaos_en", 0) > 0;
    const float chaosPanic01 = clamp01(getParam("chaos_panic", 0.0f) * 0.1f);
    const float chaosAmt01 = clamp01(getParam("chaos_amount", 0.0f) * 0.1f);
    const float chaosSpd01 = clamp01(getParam("chaos_speed", 2.5f) * 0.1f);
    const float chaosRise01 = clamp01(getParam("chaos_rise", 1.0f) * 0.1f);
    const int chaosOct = getChoiceParam("chaos_oct", 0);
    const float chaosMix = clamp01(getParam("chaos_mix", 100.0f) * 0.01f);
    const float chaosOutGain = dbToGain(getParam("chaos_out", 0.0f));

    const bool phaserEn = getChoiceParam("prefx_phaser_en", 0) > 0;
    const float phaserRate01 = clamp01(getParam("prefx_phaser_rate", 2.2f) * 0.1f);
    const float phaserFb01 = clamp01(getParam("prefx_phaser_fb", 5.5f) * 0.1f);
    const float phaserMix01 = clamp01(getParam("prefx_phaser_mix", 5.5f) * 0.1f);

    const bool flangerEn = getChoiceParam("prefx_flanger_en", 0) > 0;
    const float flangerRate01 = clamp01(getParam("prefx_flanger_rate", 1.8f) * 0.1f);
    const float flangerFb01 = clamp01(getParam("prefx_flanger_fb", 5.0f) * 0.1f);
    const float flangerMix01 = clamp01(getParam("prefx_flanger_mix", 4.5f) * 0.1f);

    const bool irEn = getChoiceParam("ir_en", 0) > 0;
    const float irMix01 = clamp01(getParam("ir_mix", 10.0f) * 0.1f);
    const float irTrimGain = dbToGain((getParam("ir_trim", 5.0f) - 5.0f) * 2.4f);

    const bool revEn = getChoiceParam("postfx_rev_en", 0) > 0;
    const float revMix01 = clamp01(getParam("postfx_rev_mix", 2.5f) * 0.1f);
    const bool shimEn = getChoiceParam("postfx_shimmer_en", 0) > 0;
    const float shimMix01 = clamp01(getParam("postfx_shimmer_mix", 3.5f) * 0.1f);
    const bool dlyEn = getChoiceParam("postfx_dly_en", 0) > 0;
    const float dlyMs = juce::jlimit(40.0f, 1200.0f, getParam("postfx_dly_time", 380.0f));
    const float dlyFb01 = clamp01(getParam("postfx_dly_fb", 4.2f) * 0.1f);
    const float dlyAnalog01 = clamp01(getParam("postfx_dly_analog", 5.0f) * 0.1f);
    const float dlyMix01 = clamp01(getParam("postfx_dly_mix", 2.8f) * 0.1f);

    const float inGain = dbToGain((trim01 - 0.5f) * 24.0f);
    const float masterOutGain = dbToGain((out01 - 0.5f) * 24.0f) * 0.85f;
    const float gateThresh = gateThr01 * 0.08f;
    const float gateRelCoeff = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, sr * (0.01f + gateRel01 * 0.25f)));

    const float hpFreq = 45.0f + tight01 * 180.0f + (thallMode ? 25.0f : 0.0f);
    const float hpCoeff = 1.0f - std::exp(-kTwoPi * hpFreq / sr);

    const float lpFreq = 5200.0f + air01 * 11000.0f + pres01 * 2500.0f;
    const float lpCoeff = 1.0f - std::exp(-kTwoPi * lpFreq / sr);

    const float bassCoeff = 1.0f - std::exp(-kTwoPi * 120.0f / sr);
    const float lowMidCoeff = 1.0f - std::exp(-kTwoPi * 360.0f / sr);
    const float midCoeff = 1.0f - std::exp(-kTwoPi * 950.0f / sr);
    const float trebCoeff = 1.0f - std::exp(-kTwoPi * 3400.0f / sr);

    const float atkShape = 0.6f + static_cast<float>(atkStep) * 0.35f;
    const float baseDrive = (1.2f + gain01 * 9.5f)
                            * (rageMode ? 1.25f : (thallMode ? 1.35f : 1.0f))
                            * (1.0f + headroom01 * 0.35f);

    const float phaserInc = (0.15f + phaserRate01 * 5.5f) / sr;
    const float flangerInc = (0.12f + flangerRate01 * 4.5f) / sr;
    const float chaosInc = (0.25f + chaosSpd01 * 18.0f) / sr;

    const int flangerCap = juce::jmax(1, static_cast<int>(flangerLineL.size()));
    const int revCap = juce::jmax(1, static_cast<int>(revLineL.size()));
    const int dlyCap = juce::jmax(1, static_cast<int>(dlyLineL.size()));
    const int dlySamples = juce::jlimit(1, dlyCap - 2, juce::roundToInt((dlyMs * 0.001f) * sr));
    const int irDelayCap = juce::jmax(1, irDelayBuffer.getNumSamples());

    const juce::SpinLock::ScopedLockType irScopedLock(irLock);
    const bool hasIr = !irDataL.empty() && irDataL.size() == irDataR.size();
    const int irLen = hasIr ? static_cast<int>(irDataL.size()) : 0;

    for (int i = 0; i < numSamples; ++i) {
        float xL = buffer.getSample(0, i) * inGain;
        float xR = (numChannels > 1 ? buffer.getSample(1, i) : xL) * inGain;

        const int tIdx = tunerWritePos % static_cast<int>(tunerBuffer.size());
        tunerBuffer[static_cast<size_t>(tIdx)] = 0.5f * (xL + xR);
        tunerWritePos = (tunerWritePos + 1) % static_cast<int>(tunerBuffer.size());

        // Gate
        const float absPeak = juce::jmax(std::abs(xL), std::abs(xR));
        const float targetGate = absPeak > gateThresh ? 1.0f : 0.0f;
        if (targetGate > gateEnv)
            gateEnv += (targetGate - gateEnv) * 0.25f;
        else
            gateEnv += (targetGate - gateEnv) * gateRelCoeff;

        xL *= gateEnv;
        xR *= gateEnv;

        // Pre-FX: Phaser & Flanger
        phaserPhase += phaserInc;
        if (phaserPhase >= 1.0f) phaserPhase -= 1.0f;
        if (phaserEn && phaserMix01 > 0.001f) {
            const float phMod = 0.5f + 0.5f * std::sin(kTwoPi * phaserPhase);
            const float phWetL = softSat(xL + phMod * phaserFb01 * 0.6f * xL, 1.0f + phaserFb01 * 2.5f);
            const float phWetR = softSat(xR - phMod * phaserFb01 * 0.6f * xR, 1.0f + phaserFb01 * 2.5f);
            xL = xL * (1.0f - phaserMix01) + phWetL * phaserMix01;
            xR = xR * (1.0f - phaserMix01) + phWetR * phaserMix01;
        }

        flangerPhase += flangerInc;
        if (flangerPhase >= 1.0f) flangerPhase -= 1.0f;
        const float flMod = 0.5f + 0.5f * std::sin(kTwoPi * flangerPhase);
        const float flDelaySamp = 12.0f + flMod * (sr * 0.0045f);
        const int flReadIdx = (flangerWriteIdx - juce::roundToInt(flDelaySamp) + flangerCap) % flangerCap;
        const float flDelayedL = flangerLineL[static_cast<size_t>(flReadIdx)];
        const float flDelayedR = flangerLineR[static_cast<size_t>(flReadIdx)];
        flangerLineL[static_cast<size_t>(flangerWriteIdx)] = softSat(xL + flDelayedL * flangerFb01 * 0.65f, 1.5f);
        flangerLineR[static_cast<size_t>(flangerWriteIdx)] = softSat(xR + flDelayedR * flangerFb01 * 0.65f, 1.5f);
        flangerWriteIdx = (flangerWriteIdx + 1) % flangerCap;
        if (flangerEn && flangerMix01 > 0.001f) {
            xL = xL * (1.0f - flangerMix01) + (xL * 0.65f + flDelayedL * 0.65f) * flangerMix01;
            xR = xR * (1.0f - flangerMix01) + (xR * 0.65f + flDelayedR * 0.65f) * flangerMix01;
        }

        // Boost & Fuzz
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

        // Auto-Wah
        const float monoIn = 0.5f * (xL + xR);
        const float envTarget = std::abs(monoIn) * (1.0f + wahSens01 * 6.0f);
        wahEnv += (envTarget - wahEnv) * 0.02f;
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

        // Sub-octave & Pitch shift
        if (octEn) {
            if (octPrevSample <= 0.0f && monoIn > 0.0f)
                octSubFlip = !octSubFlip;
            octPrevSample = monoIn;
            const float sub = (octSubFlip ? 0.45f : -0.45f) * clamp01(std::abs(monoIn) * 4.0f);
            xL += sub * 0.55f;
            xR += sub * 0.55f;
        }

        if (psEn && psDepth01 > 0.001f) {
            const float psRate = (140.0f + psSens01 * 420.0f) / sr;
            octPhase += psRate;
            if (octPhase >= 1.0f) octPhase -= 1.0f;
            const float sh = std::sin(kTwoPi * octPhase) * clamp01(std::abs(monoIn) * 3.5f) * psDepth01 * 0.35f;
            xL += sh;
            xR += sh;
        }

        // Chaos modulation
        chaosPhase += chaosInc;
        if (chaosPhase >= 1.0f) chaosPhase -= 1.0f;
        const float chaosTargetEnv = clamp01(std::abs(monoIn) * (1.5f + chaosRise01 * 5.0f));
        chaosEnv += (chaosTargetEnv - chaosEnv) * (0.002f + chaosRise01 * 0.03f);

        if (chaosEn && (chaosAmt01 > 0.001f || chaosPanic01 > 0.001f || chaosOct > 0)) {
            const float lfo = std::sin(kTwoPi * chaosPhase);
            const float modAmt = chaosAmt01 * 0.65f + chaosPanic01 * 0.85f;
            float cL = softSat(xL * (1.0f + modAmt * 3.0f), 1.5f + chaosPanic01 * 6.0f);
            float cR = softSat(xR * (1.0f + modAmt * 3.0f), 1.5f + chaosPanic01 * 6.0f);
            if (chaosOct > 0) {
                const float octMul = chaosOct == 1 ? 2.0f : 3.0f;
                const float octTone = std::sin(kTwoPi * chaosPhase * octMul * 40.0f) * chaosEnv * 0.3f;
                cL += octTone;
                cR -= octTone;
            }
            const float effMix = clamp01(chaosMix * (0.25f + 0.75f * modAmt));
            xL = xL * (1.0f - effMix) + cL * effMix * chaosOutGain;
            xR = xR * (1.0f - effMix) + cR * effMix * chaosOutGain;
        }

        // Sag & Preamp saturation
        const float levelForSag = 0.5f * (std::abs(xL) + std::abs(xR));
        sagEnv += (levelForSag - sagEnv) * 0.004f;
        const float sagScale = 1.0f - sag01 * clamp01(sagEnv * 1.4f) * 0.45f;

        const float grindBoost = 1.0f + grind01 * 1.6f;
        const float clankBoost = 1.0f + clank01 * 1.2f;
        const float biteBoost = 1.0f + bite01 * 1.3f;

        float ampL = softSat(xL * baseDrive * sagScale * grindBoost, 2.2f + grind01 * 4.5f);
        float ampR = softSat(xR * baseDrive * sagScale * grindBoost, 2.2f + grind01 * 4.5f);

        hpStateL += hpCoeff * (ampL - hpStateL);
        hpStateR += hpCoeff * (ampR - hpStateR);
        ampL -= hpStateL;
        ampR -= hpStateR;

        // Tone stack & Voicing
        bassStateL += bassCoeff * (ampL - bassStateL);
        bassStateR += bassCoeff * (ampR - bassStateR);
        lowMidStateL += lowMidCoeff * (ampL - lowMidStateL);
        lowMidStateR += lowMidCoeff * (ampR - lowMidStateR);
        midStateL += midCoeff * (ampL - midStateL);
        midStateR += midCoeff * (ampR - midStateR);
        trebleStateL += trebCoeff * (ampL - trebleStateL);
        trebleStateR += trebCoeff * (ampR - trebleStateR);

        const float bassGain = (bass01 - 0.5f) * 1.4f + thump01 * 0.45f;
        const float lowMidCutGain = lowMidCut01 * 0.65f;
        const float midGain = (mid01 - 0.5f) * 1.3f + roar01 * 0.6f;
        const float trebGain = (treb01 - 0.5f) * 1.3f + biteBoost * 0.25f;
        const float presGain = (pres01 - 0.5f) * 1.2f + clankBoost * 0.25f;

        float eqL = ampL
                    + bassStateL * bassGain
                    - lowMidStateL * lowMidCutGain
                    + (midStateL - lowMidStateL) * midGain
                    + (ampL - trebStateL) * trebGain
                    + (ampL - midStateL) * presGain;

        float eqR = ampR
                    + bassStateR * bassGain
                    - lowMidStateR * lowMidCutGain
                    + (midStateR - lowMidStateR) * midGain
                    + (ampR - trebStateR) * trebGain
                    + (ampR - midStateR) * presGain;

        lpStateL += lpCoeff * (eqL - lpStateL);
        lpStateR += lpCoeff * (eqR - lpStateR);
        eqL = lpStateL;
        eqR = lpStateR;

        // Impulse Response (convolution with stored IR)
        float cabL = eqL;
        float cabR = eqR;
        if (irEn && hasIr && irMix01 > 0.001f) {
            irDelayBuffer.setSample(0, irWritePos, eqL);
            irDelayBuffer.setSample(1, irWritePos, eqR);

            const int taps = juce::jmin(irLen, 512);
            double convL = 0.0;
            double convR = 0.0;
            for (int k = 0; k < taps; ++k) {
                const int idx = (irWritePos - k + irDelayCap) % irDelayCap;
                const float sL = irDelayBuffer.getSample(0, idx);
                const float sR = irDelayBuffer.getSample(1, idx);
                convL += static_cast<double>(sL) * static_cast<double>(irDataL[static_cast<size_t>(k)]);
                convR += static_cast<double>(sR) * static_cast<double>(irDataR[static_cast<size_t>(k)]);
            }

            irWritePos = (irWritePos + 1) % irDelayCap;

            const float irOutL = static_cast<float>(convL) * irTrimGain;
            const float irOutR = static_cast<float>(convR) * irTrimGain;
            cabL = eqL * (1.0f - irMix01) + irOutL * irMix01;
            cabR = eqR * (1.0f - irMix01) + irOutR * irMix01;
        }

        // Post-FX: Room Reverb, Shimmer, Delay
        float postL = cabL;
        float postR = cabR;

        if (revEn && revMix01 > 0.001f) {
            const int tap1 = (revWriteIdx - juce::jmin(revCap - 1, static_cast<int>(sr * 0.037f)) + revCap) % revCap;
            const int tap2 = (revWriteIdx - juce::jmin(revCap - 1, static_cast<int>(sr * 0.061f)) + revCap) % revCap;
            const float fbL = revLineL[static_cast<size_t>(tap1)] * 0.55f + revLineR[static_cast<size_t>(tap2)] * 0.25f;
            const float fbR = revLineR[static_cast<size_t>(tap1)] * 0.55f + revLineL[static_cast<size_t>(tap2)] * 0.25f;
            revLpL += 0.22f * (fbL - revLpL);
            revLpR += 0.22f * (fbR - revLpR);
            revLineL[static_cast<size_t>(revWriteIdx)] = postL + revLpL * 0.45f;
            revLineR[static_cast<size_t>(revWriteIdx)] = postR + revLpR * 0.45f;
            postL += revLpL * revMix01 * 0.65f;
            postR += revLpR * revMix01 * 0.65f;
        }

        if (shimEn && shimMix01 > 0.001f) {
            const int shTap = (revWriteIdx - juce::jmin(revCap - 1, static_cast<int>(sr * 0.083f)) + revCap) % revCap;
            const float shSrcL = revLineL[static_cast<size_t>(shTap)];
            const float shSrcR = revLineR[static_cast<size_t>(shTap)];
            shimLpL += 0.35f * (shSrcL - shimLpL);
            shimLpR += 0.35f * (shSrcR - shimLpR);
            const float shHighL = softSat(shimLpL * 1.8f, 2.0f) * 0.6f;
            const float shHighR = softSat(shimLpR * 1.8f, 2.0f) * 0.6f;
            postL += shHighL * shimMix01 * 0.55f;
            postR += shHighR * shimMix01 * 0.55f;
        }
        revWriteIdx = (revWriteIdx + 1) % revCap;

        if (dlyEn && dlyMix01 > 0.001f) {
            const int readIdx = (dlyWriteIdx - dlySamples + dlyCap) % dlyCap;
            float dL = dlyLineL[static_cast<size_t>(readIdx)];
            float dR = dlyLineR[static_cast<size_t>(readIdx)];
            const float dLpCoeff = 0.75f - dlyAnalog01 * 0.55f;
            dlyLpL += dLpCoeff * (dL - dlyLpL);
            dlyLpR += dLpCoeff * (dR - dlyLpR);
            dL = softSat(dlyLpL, 1.0f + dlyAnalog01 * 2.5f);
            dR = softSat(dlyLpR, 1.0f + dlyAnalog01 * 2.5f);

            const float fbAmt = juce::jlimit(0.0f, 0.88f, dlyFb01 * 0.85f);
            dlyLineL[static_cast<size_t>(dlyWriteIdx)] = postL + dL * fbAmt;
            dlyLineR[static_cast<size_t>(dlyWriteIdx)] = postR + dR * fbAmt;
            dlyWriteIdx = (dlyWriteIdx + 1) % dlyCap;

            postL = postL * (1.0f - dlyMix01 * 0.35f) + dL * dlyMix01 * 0.75f;
            postR = postR * (1.0f - dlyMix01 * 0.35f) + dR * dlyMix01 * 0.75f;
        }

        writeStereoSample(buffer, i, postL * masterOutGain, postR * masterOutGain);
    }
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
