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
