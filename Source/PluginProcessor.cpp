#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;

float softSat(float x) noexcept {
    return std::tanh(x);
}

template <size_t N>
float readInterp(const std::array<float, N>& buf, float readPos) noexcept {
    constexpr int mask = static_cast<int>(N) - 1;
    const int i0 = static_cast<int>(std::floor(readPos));
    const float frac = readPos - static_cast<float>(i0);
    const float s0 = buf[static_cast<size_t>(i0 & mask)];
    const float s1 = buf[static_cast<size_t>((i0 + 1) & mask)];
    return s0 + (s1 - s0) * frac;
}
} // namespace

Roots96AudioProcessor::Roots96AudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", buildParameterLayout()) {}

Roots96AudioProcessor::~Roots96AudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout Roots96AudioProcessor::buildParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto add010 = [&](const char* id, const char* name, float defVal) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id, 1}, name,
            juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), defVal));
    };

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"power", 1}, "POWER", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"channel", 1}, "CHANNEL", juce::StringArray{"JUNGLE", "RAGE", "THALL"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_en", 1}, "BOOST", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_char", 1}, "BOOST CHAR",
        juce::StringArray{"PRECISION", "TS", "GRIND", "BRUTAL", "FUZZ"}, 3));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"atk_step", 1}, "ATTACK",
        juce::StringArray{"SOFT", "MED", "TIGHT", "RAZOR", "THALL"}, 2));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"wah_en", 1}, "AUTO-WAH", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"oct_en", 1}, "SUB OCT", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ps_en", 1}, "PITCH", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"thall_en", 1}, "THALL MODE", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_fuzz", 1}, "BOOST FUZZ", juce::StringArray{"OFF", "ON"}, 0));

    add010("input_trim", "INPUT TRIM", 5.0f);
    add010("preamp_gain", "GAIN", 6.5f);
    add010("headroom", "HEADROOM", 4.5f);
    add010("grind", "GRIND", 6.5f);
    add010("thump", "THUMP", 6.0f);
    add010("bite", "BITE", 5.5f);
    add010("clank", "CLANK", 5.0f);
    add010("mid_roar", "MID ROAR", 4.5f);
    add010("tight", "TIGHT", 5.5f);
    add010("amp_sag", "SAG", 4.5f);
    add010("air", "AIR", 4.5f);
    add010("output", "OUTPUT", 5.5f);

    add010("bass", "BASS", 6.0f);
    add010("mid", "MID", 4.0f);
    add010("treble", "TREBLE", 6.0f);
    add010("presence", "PRESENCE", 6.0f);
    add010("low_mid_cut", "LOW MID CUT", 5.5f);
    add010("gate_thr", "GATE THR", 3.5f);
    add010("gate_rel", "GATE REL", 2.5f);

    add010("boost_drv", "BOOST DRV", 4.0f);
    add010("boost_lvl", "BOOST LVL", 4.5f);
    add010("boost_tone", "BOOST TONE", 10.0f);
    add010("wah_sens", "WAH SENS", 6.5f);
    add010("wah_peak", "WAH PEAK", 7.0f);
    add010("wah_mix", "WAH MIX", 8.0f);
    add010("ps_sens", "PS SENS", 7.0f);
    add010("ps_depth", "PS DEPTH", 6.5f);

    // Pre-FX (Borland Phaser & Flanger)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"prefx_phaser_en", 1}, "PHASER", juce::StringArray{"OFF", "ON"}, 0));
    add010("prefx_phaser_rate", "PHASER RATE", 2.2f);
    add010("prefx_phaser_depth", "PHASER DEPTH", 6.5f);
    add010("prefx_phaser_fb", "PHASER RES", 5.5f);
    add010("prefx_phaser_mix", "PHASER MIX", 5.5f);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"prefx_flanger_en", 1}, "FLANGER", juce::StringArray{"OFF", "ON"}, 0));
    add010("prefx_flanger_rate", "FLANGER RATE", 1.8f);
    add010("prefx_flanger_depth", "FLANGER DEPTH", 6.0f);
    add010("prefx_flanger_fb", "FLANGER FB", 5.0f);
    add010("prefx_flanger_mix", "FLANGER MIX", 4.5f);

    // Chaos & Tuner
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chaos_en", 1}, "CHAOS", juce::StringArray{"OFF", "ON"}, 0));
    add010("chaos_panic", "CHAOS PANIC", 0.0f);
    add010("chaos_amount", "CHAOS AMT", 0.0f);
    add010("chaos_speed", "CHAOS SPD", 2.5f);
    add010("chaos_rise", "CHAOS RISE", 1.0f);
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chaos_oct", 1}, "CHAOS OCT", juce::StringArray{"OFF", "+1 OCT", "+2 OCT"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_mix", 1}, "CHAOS MIX",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_out", 1}, "CHAOS OUT",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));

    // IR Loader
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ir_en", 1}, "IR CAB", juce::StringArray{"OFF", "ON"}, 0));
    add010("ir_mix", "IR MIX", 10.0f);
    add010("ir_trim", "IR TRIM", 5.0f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_hpf", 1}, "IR HPF",
        juce::NormalisableRange<float>(20.0f, 400.0f, 1.0f), 75.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_lpf", 1}, "IR LPF",
        juce::NormalisableRange<float>(2500.0f, 18000.0f, 10.0f), 11500.0f));

    // Post-FX (Room Reverb + Shimmer + Stereo H-Delay)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"postfx_rev_en", 1}, "ROOM REVERB", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"postfx_shimmer_en", 1}, "SHIMMER", juce::StringArray{"OFF", "ON"}, 0));
    add010("postfx_rev_size", "ROOM SIZE", 5.5f);
    add010("postfx_rev_decay", "ROOM DECAY", 5.0f);
    add010("postfx_rev_damp", "ROOM DAMP", 5.5f);
    add010("postfx_rev_mix", "ROOM MIX", 2.5f);
    add010("postfx_shimmer_mix", "SHIMMER MIX", 3.5f);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"postfx_dly_en", 1}, "H-DELAY", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"postfx_dly_time", 1}, "DELAY TIME MS",
        juce::NormalisableRange<float>(40.0f, 1200.0f, 1.0f, 0.5f), 380.0f));
    add010("postfx_dly_fb", "DELAY FEEDBACK", 4.2f);
    add010("postfx_dly_analog", "H-DELAY ANALOG", 5.0f);
    add010("postfx_dly_spread", "H-DELAY SPREAD", 6.5f);
    add010("postfx_dly_mix", "DELAY MIX", 2.8f);

    return { params.begin(), params.end() };
}

void Roots96AudioProcessor::resetDspState() {
    preFxState = PreFxState {};
    postFxState = PostFxState {};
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

    juce::dsp::ProcessSpec spec { currentSampleRate, static_cast<juce::uint32>(currentBlockSize), 2 };
    inputGain.prepare(spec);
    outputGain.prepare(spec);
    inputGain.setRampDurationSeconds(0.02);
    outputGain.setRampDurationSeconds(0.02);

    resetDspState();
}

void Roots96AudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool Roots96AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& mainIn = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;
    return mainIn == mainOut && (mainIn == juce::AudioChannelSet::mono()
                                 || mainIn == juce::AudioChannelSet::stereo());
}
#endif

void Roots96AudioProcessor::loadImpulseResponse(const juce::File& file) {
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr)
        return;

    const int maxLen = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, 131072));
    if (maxLen <= 0)
        return;

    juce::AudioBuffer<float> tmp(static_cast<int>(reader->numChannels), maxLen);
    reader->read(&tmp, 0, maxLen, 0, true, true);

    std::vector<float> bufL(static_cast<size_t>(maxLen), 0.0f);
    std::vector<float> bufR(static_cast<size_t>(maxLen), 0.0f);
    const float* l = tmp.getReadPointer(0);
    const float* r = tmp.getNumChannels() > 1 ? tmp.getReadPointer(1) : l;

    float peak = 1.0e-4f;
    for (int i = 0; i < maxLen; ++i) {
        bufL[static_cast<size_t>(i)] = l[i];
        bufR[static_cast<size_t>(i)] = r[i];
        peak = std::max(peak, std::max(std::abs(l[i]), std::abs(r[i])));
    }
    const float scale = 0.85f / peak;
    for (int i = 0; i < maxLen; ++i) {
        bufL[static_cast<size_t>(i)] *= scale;
        bufR[static_cast<size_t>(i)] *= scale;
    }

    {
        const juce::SpinLock::ScopedLockType lock(irLock);
        irBufferL = std::move(bufL);
        irBufferR = std::move(bufR);
        irReadPos = 0;
        currentIrName = file.getFileName();
        irLoaded.store(true);
    }
}

void Roots96AudioProcessor::clearImpulseResponse() {
    const juce::SpinLock::ScopedLockType lock(irLock);
    irBufferL.clear();
    irBufferR.clear();
    irReadPos = 0;
    currentIrName = "NO IR LOADED";
    irLoaded.store(false);
}

bool Roots96AudioProcessor::hasImpulseResponse() const noexcept {
    return irLoaded.load();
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
    int wr = tunerWritePos.load();
    for (int i = 0; i < n; ++i) {
        const int idx = (wr - n + i + ringSize * 4) % ringSize;
        dest[i] = tunerRing[static_cast<size_t>(idx)];
    }
}

void Roots96AudioProcessor::applyPreFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const bool phaserOn = loadF("prefx_phaser_en", 0.0f) >= 0.5f;
    const bool flangerOn = loadF("prefx_flanger_en", 0.0f) >= 0.5f;
    if (!phaserOn && !flangerOn)
        return;

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);

    const float pRate  = 0.12f + std::pow(juce::jlimit(0.0f, 1.0f, loadF("prefx_phaser_rate", 2.2f) * 0.1f), 1.6f) * 4.5f;
    const float pDepth = juce::jlimit(0.0f, 1.0f, loadF("prefx_phaser_depth", 6.5f) * 0.1f);
    const float pFb    = juce::jlimit(0.0f, 0.82f, loadF("prefx_phaser_fb", 5.5f) * 0.082f);
    const float pMix   = juce::jlimit(0.0f, 1.0f, loadF("prefx_phaser_mix", 5.5f) * 0.1f);

    const float fRate  = 0.08f + std::pow(juce::jlimit(0.0f, 1.0f, loadF("prefx_flanger_rate", 1.8f) * 0.1f), 1.5f) * 3.8f;
    const float fDepth = juce::jlimit(0.0f, 1.0f, loadF("prefx_flanger_depth", 6.0f) * 0.1f);
    const float fFb    = juce::jlimit(0.0f, 0.85f, loadF("prefx_flanger_fb", 5.0f) * 0.085f);
    const float fMix   = juce::jlimit(0.0f, 1.0f, loadF("prefx_flanger_mix", 4.5f) * 0.1f);

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    auto& st = preFxState;

    auto stepAllpass = [](float in, float coeff, float& z) noexcept {
        const float y = -coeff * in + z;
        z = in + coeff * y + 1.0e-18f;
        return y;
    };

    for (int i = 0; i < numSamples; ++i) {
        float xL = ch0[i];
        float xR = ch1 != nullptr ? ch1[i] : xL;

        if (phaserOn) {
            st.phaserPhase += pRate / sr;
            if (st.phaserPhase >= 1.0f) st.phaserPhase -= 1.0f;
            const float lfoL = 0.5f + 0.5f * std::sin(2.0f * kPi * st.phaserPhase);
            const float lfoR = 0.5f + 0.5f * std::sin(2.0f * kPi * st.phaserPhase + 0.55f);

            const float fL = 180.0f * std::pow(14.0f, lfoL * pDepth);
            const float fR = 180.0f * std::pow(14.0f, lfoR * pDepth);
            const float tL = std::tan(kPi * std::min(fL, sr * 0.42f) / sr);
            const float tR = std::tan(kPi * std::min(fR, sr * 0.42f) / sr);
            const float cL = (tL - 1.0f) / (tL + 1.0f);
            const float cR = (tR - 1.0f) / (tR + 1.0f);

            float yL = softSat(xL + st.phaserFbL * pFb);
            float yR = softSat(xR + st.phaserFbR * pFb);
            for (int k = 0; k < 6; ++k) {
                yL = stepAllpass(yL, cL, st.phaserApL[static_cast<size_t>(k)]);
                yR = stepAllpass(yR, cR, st.phaserApR[static_cast<size_t>(k)]);
            }
            st.phaserFbL = yL;
            st.phaserFbR = yR;

            xL = xL * (1.0f - pMix) + yL * pMix;
            xR = xR * (1.0f - pMix) + yR * pMix;
        }

        if (flangerOn) {
            st.flangerPhase += fRate / sr;
            if (st.flangerPhase >= 1.0f) st.flangerPhase -= 1.0f;
            const float lfoL = 0.5f + 0.5f * std::sin(2.0f * kPi * st.flangerPhase);
            const float lfoR = 0.5f + 0.5f * std::sin(2.0f * kPi * st.flangerPhase + 0.35f);

            const float baseSamp = 0.0014f * sr;
            const float modSamp  = 0.0046f * sr * fDepth;
            const float dL = juce::jlimit(2.0f, static_cast<float>(PreFxState::kDelayBufSize - 4), baseSamp + lfoL * modSamp);
            const float dR = juce::jlimit(2.0f, static_cast<float>(PreFxState::kDelayBufSize - 4), baseSamp + lfoR * modSamp);

            st.flangerBufL[static_cast<size_t>(st.flangerWr)] = softSat(xL + st.flangerFbL * fFb);
            st.flangerBufR[static_cast<size_t>(st.flangerWr)] = softSat(xR + st.flangerFbR * fFb);

            auto readFl = [&](const std::array<float, PreFxState::kDelayBufSize>& buf, float d) noexcept {
                const int i0 = static_cast<int>(d);
                const float frac = d - static_cast<float>(i0);
                const float s0 = buf[static_cast<size_t>((st.flangerWr - i0) & PreFxState::kDelayMask)];
                const float s1 = buf[static_cast<size_t>((st.flangerWr - i0 - 1) & PreFxState::kDelayMask)];
                return s0 + (s1 - s0) * frac;
            };

            const float fOutL = readFl(st.flangerBufL, dL);
            const float fOutR = readFl(st.flangerBufR, dR);
            st.flangerFbL = fOutL;
            st.flangerFbR = fOutR;
            st.flangerWr = (st.flangerWr + 1) & PreFxState::kDelayMask;

            xL = xL * (1.0f - fMix) + fOutL * fMix;
            xR = xR * (1.0f - fMix) + fOutR * fMix;
        }

        ch0[i] = xL;
        if (ch1 != nullptr)
            ch1[i] = xR;
    }
}

void Roots96AudioProcessor::applyChaosStage(juce::AudioBuffer<float>& buffer) {
    auto* chaosRaw = apvts.getRawParameterValue("chaos_en");
    if (chaosRaw == nullptr || chaosRaw->load() < 0.5f)
        return;

    const float amt = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("chaos_amount") ? apvts.getRawParameterValue("chaos_amount")->load() : 0.0f) * 0.1f);
    const float spd = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("chaos_speed") ? apvts.getRawParameterValue("chaos_speed")->load() : 2.5f) * 0.1f);
    const float mix = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("chaos_mix") ? apvts.getRawParameterValue("chaos_mix")->load() : 100.0f) * 0.01f);
    const float outDb = apvts.getRawParameterValue("chaos_out") ? apvts.getRawParameterValue("chaos_out")->load() : 0.0f;
    const float outGain = juce::Decibels::decibelsToGain(outDb);
    const int octMode = apvts.getRawParameterValue("chaos_oct") ? juce::roundToInt(apvts.getRawParameterValue("chaos_oct")->load()) : 0;

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);
    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    constexpr int mask = static_cast<int>(chaosDelayL.size()) - 1;
    const float pitchRatio = octMode == 2 ? 4.0f : (octMode == 1 ? 2.0f : 1.0f);

    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const float dryL = ch0[i];
        const float dryR = ch1 != nullptr ? ch1[i] : dryL;
        const float envIn = std::max(std::abs(dryL), std::abs(dryR));
        chaosEnv = chaosEnv * 0.999f + envIn * 0.001f;

        chaosPhase += (0.5f + spd * 14.0f) / sr;
        if (chaosPhase >= 1.0f) chaosPhase -= 1.0f;

        chaosDelayL[static_cast<size_t>(chaosDelayWr)] = dryL;
        chaosDelayR[static_cast<size_t>(chaosDelayWr)] = dryR;

        const float mod = std::sin(2.0f * kPi * chaosPhase) * amt * 450.0f;
        const float dL = readInterp(chaosDelayL, static_cast<float>(chaosDelayWr) - (180.0f + mod));
        const float dR = readInterp(chaosDelayR, static_cast<float>(chaosDelayWr) - (220.0f - mod));

        float wetL = softSat((dryL * 0.6f + dL * 0.8f) * (1.0f + amt * 2.5f));
        float wetR = softSat((dryR * 0.6f + dR * 0.8f) * (1.0f + amt * 2.5f));

        if (octMode > 0) {
            chaosPitchPhase += (pitchRatio - 1.0f) / 1024.0f;
            while (chaosPitchPhase >= 1.0f) chaosPitchPhase -= 1.0f;
            const float pTap = readInterp(chaosDelayL, static_cast<float>(chaosDelayWr) - chaosPitchPhase * 1024.0f);
            wetL += pTap * 0.35f * chaosEnv * 4.0f;
            wetR += pTap * 0.35f * chaosEnv * 4.0f;
        }

        chaosDelayWr = (chaosDelayWr + 1) & mask;

        ch0[i] = (dryL * (1.0f - mix) + wetL * mix) * outGain;
        if (ch1 != nullptr)
            ch1[i] = (dryR * (1.0f - mix) + wetR * mix) * outGain;
    }
}

void Roots96AudioProcessor::applyIrStage(juce::AudioBuffer<float>& buffer) {
    auto* irEn = apvts.getRawParameterValue("ir_en");
    if (irEn == nullptr || irEn->load() < 0.5f || !irLoaded.load())
        return;

    const float mix = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("ir_mix") ? apvts.getRawParameterValue("ir_mix")->load() : 10.0f) * 0.1f);
    const float trim = 0.25f + juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("ir_trim") ? apvts.getRawParameterValue("ir_trim")->load() : 5.0f) * 0.1f) * 1.5f;

    const juce::SpinLock::ScopedLockType lock(irLock);
    const int irLen = static_cast<int>(irBufferL.size());
    if (irLen <= 0)
        return;

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const float dryL = ch0[i];
        const float dryR = ch1 != nullptr ? ch1[i] : dryL;

        const float irL = irBufferL[static_cast<size_t>(irReadPos)] * trim;
        const float irR = irBufferR[static_cast<size_t>(irReadPos)] * trim;
        irReadPos = (irReadPos + 1) % irLen;

        const float cabL = dryL * 0.55f + irL * 0.65f;
        const float cabR = dryR * 0.55f + irR * 0.65f;

        ch0[i] = dryL * (1.0f - mix) + cabL * mix;
        if (ch1 != nullptr)
            ch1[i] = dryR * (1.0f - mix) + cabR * mix;
    }
}

void Roots96AudioProcessor::applyPostFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const bool revOn     = loadF("postfx_rev_en", 0.0f) >= 0.5f;
    const bool shimmerOn = loadF("postfx_shimmer_en", 0.0f) >= 0.5f;
    const bool dlyOn     = loadF("postfx_dly_en", 0.0f) >= 0.5f;
    if (!revOn && !dlyOn)
        return;

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);

    const float revSize    = 0.65f + juce::jlimit(0.0f, 1.0f, loadF("postfx_rev_size", 5.5f) * 0.1f) * 0.75f;
    const float revDecay   = 0.45f + juce::jlimit(0.0f, 1.0f, loadF("postfx_rev_decay", 5.0f) * 0.1f) * 0.42f;
    const float revDamp    = juce::jlimit(0.0f, 0.85f, loadF("postfx_rev_damp", 5.5f) * 0.085f);
    const float revMix     = juce::jlimit(0.0f, 0.85f, loadF("postfx_rev_mix", 2.5f) * 0.085f);
    const float shimMix    = juce::jlimit(0.0f, 0.9f, loadF("postfx_shimmer_mix", 3.5f) * 0.09f);

    const float dlyMs      = juce::jlimit(40.0f, 1200.0f, loadF("postfx_dly_time", 380.0f));
    const float dlyFb      = juce::jlimit(0.0f, 0.86f, loadF("postfx_dly_fb", 4.2f) * 0.086f);
    const float dlyAnalog  = juce::jlimit(0.0f, 1.0f, loadF("postfx_dly_analog", 5.0f) * 0.1f);
    const float dlySpread  = juce::jlimit(0.0f, 1.0f, loadF("postfx_dly_spread", 6.5f) * 0.1f);
    const float dlyMix     = juce::jlimit(0.0f, 0.85f, loadF("postfx_dly_mix", 2.8f) * 0.085f);

    const float dlyLpC = std::exp(-2.0f * kPi * (5800.0f - dlyAnalog * 2600.0f) / sr);
    const float dlyHpC = std::exp(-2.0f * kPi * (140.0f + dlyAnalog * 90.0f) / sr);
    const float shimLpC = std::exp(-2.0f * kPi * 6400.0f / sr);

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    auto& st = postFxState;

    constexpr int shimWin = 2048;
    const float shimRate = (1.0f - 2.0f) / static_cast<float>(shimWin);

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = ch0[i];
        const float dryR = ch1 != nullptr ? ch1[i] : dryL;

        float revOutL = 0.0f;
        float revOutR = 0.0f;
        if (revOn) {
            float sumL = 0.0f;
            float sumR = 0.0f;
            for (int k = 0; k < 4; ++k) {
                const int lenL = juce::jlimit(64, 2000, static_cast<int>(PostFxState::kCombLenL[static_cast<size_t>(k)] * revSize));
                const int lenR = juce::jlimit(64, 2000, static_cast<int>(PostFxState::kCombLenR[static_cast<size_t>(k)] * revSize));

                const int rIdxL = (st.combIdxL[static_cast<size_t>(k)] - lenL + 2048) & 2047;
                const int rIdxR = (st.combIdxR[static_cast<size_t>(k)] - lenR + 2048) & 2047;

                const float cOutL = st.combL[static_cast<size_t>(k)][static_cast<size_t>(rIdxL)];
                const float cOutR = st.combR[static_cast<size_t>(k)][static_cast<size_t>(rIdxR)];

                st.revLpL = st.revLpL * revDamp + cOutL * (1.0f - revDamp);
                st.revLpR = st.revLpR * revDamp + cOutR * (1.0f - revDamp);

                st.combL[static_cast<size_t>(k)][static_cast<size_t>(st.combIdxL[static_cast<size_t>(k)])] = dryL + st.revLpL * revDecay;
                st.combR[static_cast<size_t>(k)][static_cast<size_t>(st.combIdxR[static_cast<size_t>(k)])] = dryR + st.revLpR * revDecay;

                st.combIdxL[static_cast<size_t>(k)] = (st.combIdxL[static_cast<size_t>(k)] + 1) & 2047;
                st.combIdxR[static_cast<size_t>(k)] = (st.combIdxR[static_cast<size_t>(k)] + 1) & 2047;

                sumL += cOutL;
                sumR += cOutR;
            }

            float shimL = 0.0f;
            float shimR = 0.0f;
            if (shimmerOn) {
                st.shimBufL[static_cast<size_t>(st.shimWr)] = sumL * 0.25f;
                st.shimBufR[static_cast<size_t>(st.shimWr)] = sumR * 0.25f;

                const float ph1 = st.shimPhase;
                float ph2 = ph1 + 0.5f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                const float w1 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph1));
                const float w2 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph2));

                const float sL = readInterp(st.shimBufL, static_cast<float>(st.shimWr) - ph1 * shimWin) * w1
                               + readInterp(st.shimBufL, static_cast<float>(st.shimWr) - ph2 * shimWin) * w2;
                const float sR = readInterp(st.shimBufR, static_cast<float>(st.shimWr) - ph1 * shimWin) * w1
                               + readInterp(st.shimBufR, static_cast<float>(st.shimWr) - ph2 * shimWin) * w2;

                st.shimLpL = st.shimLpL * shimLpC + sL * (1.0f - shimLpC);
                st.shimLpR = st.shimLpR * shimLpC + sR * (1.0f - shimLpC);
                shimL = st.shimLpL * shimMix;
                shimR = st.shimLpR * shimMix;

                st.shimPhase += shimRate;
                while (st.shimPhase < 0.0f) st.shimPhase += 1.0f;
                while (st.shimPhase >= 1.0f) st.shimPhase -= 1.0f;
                st.shimWr = (st.shimWr + 1) & PostFxState::kShimmerMask;
            }

            revOutL = sumL * 0.28f + shimL;
            revOutR = sumR * 0.28f + shimR;
        }

        float dlyOutL = 0.0f;
        float dlyOutR = 0.0f;
        if (dlyOn) {
            st.dlyModPhase += (0.45f + dlyAnalog * 1.1f) / sr;
            if (st.dlyModPhase >= 1.0f) st.dlyModPhase -= 1.0f;
            const float wobble = std::sin(2.0f * kPi * st.dlyModPhase) * dlyAnalog * 18.0f;

            const float baseSamp = (dlyMs * 0.001f) * sr;
            const float dSampL = juce::jlimit(16.0f, static_cast<float>(PostFxState::kDelayBufSize - 8), baseSamp + wobble);
            const float dSampR = juce::jlimit(16.0f, static_cast<float>(PostFxState::kDelayBufSize - 8),
                                              baseSamp * (1.0f + 0.25f * dlySpread) - wobble);

            auto readDly = [&](const std::array<float, PostFxState::kDelayBufSize>& buf, float d) noexcept {
                const int i0 = static_cast<int>(d);
                const float frac = d - static_cast<float>(i0);
                const float s0 = buf[static_cast<size_t>((st.dlyWr - i0) & PostFxState::kDelayMask)];
                const float s1 = buf[static_cast<size_t>((st.dlyWr - i0 - 1) & PostFxState::kDelayMask)];
                return s0 + (s1 - s0) * frac;
            };

            float tapL = readDly(st.dlyL, dSampL);
            float tapR = readDly(st.dlyR, dSampR);

            st.dlyHpL = st.dlyHpL * dlyHpC + tapL * (1.0f - dlyHpC);
            st.dlyHpR = st.dlyHpR * dlyHpC + tapR * (1.0f - dlyHpC);
            tapL -= st.dlyHpL;
            tapR -= st.dlyHpR;

            st.dlyLpL = st.dlyLpL * dlyLpC + tapL * (1.0f - dlyLpC);
            st.dlyLpR = st.dlyLpR * dlyLpC + tapR * (1.0f - dlyLpC);
            tapL = softSat(st.dlyLpL * (1.0f + dlyAnalog * 0.45f));
            tapR = softSat(st.dlyLpR * (1.0f + dlyAnalog * 0.45f));

            const float cross = 0.22f * dlySpread;
            const float fbInL = dryL + (tapL * (1.0f - cross) + tapR * cross) * dlyFb;
            const float fbInR = dryR + (tapR * (1.0f - cross) + tapL * cross) * dlyFb;

            st.dlyL[static_cast<size_t>(st.dlyWr)] = fbInL;
            st.dlyR[static_cast<size_t>(st.dlyWr)] = fbInR;
            st.dlyWr = (st.dlyWr + 1) & PostFxState::kDelayMask;

            const float mid = 0.5f * (tapL + tapR);
            const float side = 0.5f * (tapL - tapR) * (0.4f + dlySpread * 1.1f);
            dlyOutL = mid + side;
            dlyOutR = mid - side;
        }

        const float outL = dryL + revOutL * revMix + dlyOutL * dlyMix;
        const float outR = dryR + revOutR * revMix + dlyOutR * dlyMix;
        ch0[i] = std::isfinite(outL) ? juce::jlimit(-4.0f, 4.0f, outL) : 0.0f;
        if (ch1 != nullptr)
            ch1[i] = std::isfinite(outR) ? juce::jlimit(-4.0f, 4.0f, outR) : 0.0f;
    }
}

void Roots96AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const float trimGain = juce::Decibels::decibelsToGain((loadF("input_trim", 5.0f) - 5.0f) * 3.0f);
    inputGain.setGain(trimGain);
    juce::dsp::AudioBlock<float> block(buffer);
    inputGain.process(juce::dsp::ProcessContextReplacing<float>(block));

    // Запись в кольцевой буфер тюнера
    {
        const float* r0 = buffer.getReadPointer(0);
        int wr = tunerWritePos.load();
        const int ringSize = static_cast<int>(tunerRing.size());
        for (int i = 0; i < numSamples; ++i) {
            tunerRing[static_cast<size_t>(wr)] = r0[i];
            wr = (wr + 1) % ringSize;
        }
        tunerWritePos.store(wr);
    }

    const bool powerOn = loadF("power", 1.0f) >= 0.5f;
    if (!powerOn) {
        applyPreFxStage(buffer);
        applyChaosStage(buffer);
        applyIrStage(buffer);
        applyPostFxStage(buffer);
        return;
    }

    // 1. Pre-FX (Borland Phaser & Flanger) до преампа
    applyPreFxStage(buffer);

    // 2. Gate + Boost + Preamp/Voicing
    const int chanIdx = juce::roundToInt(loadF("channel", 0.0f));
    const bool boostOn = loadF("boost_en", 1.0f) >= 0.5f;
    const int boostChar = juce::roundToInt(loadF("boost_char", 3.0f));
    const float boostDrv = 1.0f + loadF("boost_drv", 4.0f) * 0.45f;
    const float boostLvl = 0.5f + loadF("boost_lvl", 4.5f) * 0.14f;
    const float boostTone = loadF("boost_tone", 10.0f) * 0.1f;

    const float gain01 = juce::jlimit(0.0f, 1.0f, loadF("preamp_gain", 6.5f) * 0.1f);
    const float chanBoost = chanIdx == 2 ? 1.35f : (chanIdx == 1 ? 1.22f : 1.0f);
    const float drive = (1.2f + std::pow(gain01, 1.35f) * 14.0f) * chanBoost;

    const float gateThr = 0.001f + std::pow(juce::jlimit(0.0f, 1.0f, loadF("gate_thr", 3.5f) * 0.1f), 2.0f) * 0.08f;
    const float gateRel = 1.0f - (0.0002f + (1.0f - juce::jlimit(0.0f, 1.0f, loadF("gate_rel", 2.5f) * 0.1f)) * 0.002f);

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);
    const float lpC = std::exp(-2.0f * kPi * (5200.0f + loadF("air", 4.5f) * 650.0f) / sr);
    const float hpC = std::exp(-2.0f * kPi * (55.0f + loadF("tight", 5.5f) * 18.0f) / sr);

    const float eqBass = 0.6f + loadF("bass", 6.0f) * 0.12f;
    const float eqMid  = 0.55f + loadF("mid", 4.0f) * 0.12f;
    const float eqTreb = 0.65f + loadF("treble", 6.0f) * 0.13f;

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    for (int i = 0; i < numSamples; ++i) {
        float xL = ch0[i];
        float xR = ch1 != nullptr ? ch1[i] : xL;

        const float level = std::max(std::abs(xL), std::abs(xR));
        if (level > gateEnv)
            gateEnv = gateEnv * 0.7f + level * 0.3f;
        else
            gateEnv *= gateRel;

        const float gateGain = gateEnv < gateThr ? juce::jlimit(0.0f, 1.0f, gateEnv / std::max(1.0e-5f, gateThr)) : 1.0f;
        xL *= gateGain;
        xR *= gateGain;

        if (boostOn) {
            const float charScale = boostChar == 4 ? 1.55f : (boostChar == 3 ? 1.3f : 1.0f);
            xL = softSat(xL * boostDrv * charScale) * boostLvl * (0.7f + 0.3f * boostTone);
            xR = softSat(xR * boostDrv * charScale) * boostLvl * (0.7f + 0.3f * boostTone);
        }

        // Auto-wah (если включён)
        if (loadF("wah_en", 0.0f) >= 0.5f) {
            const float sens = 0.002f + loadF("wah_sens", 6.5f) * 0.004f;
            wahEnv = wahEnv * 0.995f + std::max(std::abs(xL), std::abs(xR)) * sens;
            const float freq = 350.0f + juce::jlimit(0.0f, 1.0f, wahEnv) * 2400.0f;
            const float f = 2.0f * std::sin(kPi * std::min(freq, sr * 0.35f) / sr);
            const float q = 0.15f + (1.0f - loadF("wah_peak", 7.0f) * 0.08f) * 0.4f;
            wahBpL += f * (xL - wahLpL - q * wahBpL);
            wahLpL += f * wahBpL;
            wahBpR += f * (xR - wahLpR - q * wahBpR);
            wahLpR += f * wahBpR;
            const float wMix = loadF("wah_mix", 8.0f) * 0.1f;
            xL = xL * (1.0f - wMix) + wahBpL * wMix;
            xR = xR * (1.0f - wMix) + wahBpR * wMix;
        }

        xL = softSat(xL * drive);
        xR = softSat(xR * drive);

        ampHpL = ampHpL * hpC + xL * (1.0f - hpC);
        ampHpR = ampHpR * hpC + xR * (1.0f - hpC);
        xL -= ampHpL * 0.55f;
        xR -= ampHpR * 0.55f;

        ampLpL = ampLpL * lpC + xL * (1.0f - lpC);
        ampLpR = ampLpR * lpC + xR * (1.0f - lpC);
        xL = ampLpL * eqMid + (xL - ampLpL) * eqTreb;
        xR = ampLpR * eqMid + (xR - ampLpR) * eqTreb;
        xL += ampHpL * eqBass * 0.45f;
        xR += ampHpR * eqBass * 0.45f;

        ch0[i] = xL;
        if (ch1 != nullptr)
            ch1[i] = xR;
    }

    // 3. Chaos, IR и Post-FX (Room Reverb + Shimmer + Stereo H-Delay)
    applyChaosStage(buffer);
    applyIrStage(buffer);
    applyPostFxStage(buffer);

    const float outGain = juce::Decibels::decibelsToGain((loadF("output", 5.5f) - 5.5f) * 3.0f);
    outputGain.setGain(outGain);
    outputGain.process(juce::dsp::ProcessContextReplacing<float>(block));
}

juce::AudioProcessorEditor* Roots96AudioProcessor::createEditor() {
    return new Roots96AudioProcessorEditor(*this);
}

bool Roots96AudioProcessor::hasEditor() const {
    return true;
}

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
    return 1.5;
}

int Roots96AudioProcessor::getNumPrograms() {
    return 1;
}

int Roots96AudioProcessor::getCurrentProgram() {
    return 0;
}

void Roots96AudioProcessor::setCurrentProgram(int) {}

const juce::String Roots96AudioProcessor::getProgramName(int) {
    return {};
}

void Roots96AudioProcessor::changeProgramName(int, const juce::String&) {}

void Roots96AudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void Roots96AudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Roots96AudioProcessor();
}
