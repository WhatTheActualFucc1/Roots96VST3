#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <memory>

class Roots96AudioProcessor : public juce::AudioProcessor {
public:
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
    void clearImpulseResponse();
    bool hasImpulseResponse() const noexcept { return irLoaded.load(); }
    juce::String getCurrentIrName() const;
    juce::File getCurrentIrFile() const;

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

        static constexpr int octBufSize = 8192;
        static constexpr int psBufSize  = 8192;
        std::array<float, octBufSize> octBuf {};
        std::array<float, psBufSize>  psBuf {};
        int octWrite = 0;
        float octPhase = 0.0f;
        int psWrite = 0;
        float psPhase = 0.0f;
    };

    void resetDspState();
    void updateIrFilters();
    void applyIrStage(juce::AudioBuffer<float>& buffer);

    double currentSampleRate = 48000.0;
    juce::uint32 currentBlockSize = 512;

    std::array<ChannelState, 2> chState;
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
