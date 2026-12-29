#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <vector>

class Roots96AudioProcessor : public juce::AudioProcessor {
public:
    Roots96AudioProcessor();
    ~Roots96AudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void loadImpulseResponse(const juce::File& file);
    void clearImpulseResponse();
    bool hasImpulseResponse() const noexcept;
    juce::String getCurrentIrName() const;

    double getSampleRateForUi() const noexcept { return currentSampleRate; }
    void copyTunerSamples(float* dest, int numSamples) const noexcept;

    juce::AudioProcessorValueTreeState apvts;

private:
    struct PreFxState {
        static constexpr int kDelayBufSize = 4096;
        static constexpr int kDelayMask = kDelayBufSize - 1;

        std::array<float, 6> phaserApL {};
        std::array<float, 6> phaserApR {};
        float phaserFbL = 0.0f;
        float phaserFbR = 0.0f;
        float phaserPhase = 0.0f;

        std::array<float, kDelayBufSize> flangerBufL {};
        std::array<float, kDelayBufSize> flangerBufR {};
        int flangerWr = 0;
        float flangerFbL = 0.0f;
        float flangerFbR = 0.0f;
        float flangerPhase = 0.0f;
    };

    struct PostFxState {
        static constexpr int kDelayBufSize = 131072;
        static constexpr int kDelayMask = kDelayBufSize - 1;
        static constexpr int kShimmerBufSize = 16384;
        static constexpr int kShimmerMask = kShimmerBufSize - 1;

        std::array<float, kDelayBufSize> dlyL {};
        std::array<float, kDelayBufSize> dlyR {};
        int dlyWr = 0;
        float dlyLpL = 0.0f;
        float dlyLpR = 0.0f;
        float dlyHpL = 0.0f;
        float dlyHpR = 0.0f;
        float dlyModPhase = 0.0f;

        static constexpr std::array<int, 4> kCombLenL { 1117, 1357, 1601, 1847 };
        static constexpr std::array<int, 4> kCombLenR { 1181, 1423, 1669, 1913 };
        std::array<std::array<float, 2048>, 4> combL {};
        std::array<std::array<float, 2048>, 4> combR {};
        std::array<int, 4> combIdxL {};
        std::array<int, 4> combIdxR {};
        float revLpL = 0.0f, revLpR = 0.0f;

        std::array<float, kShimmerBufSize> shimBufL {};
        std::array<float, kShimmerBufSize> shimBufR {};
        int shimWr = 0;
        float shimPhase = 0.0f;
        float shimLpL = 0.0f, shimLpR = 0.0f;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout buildParameterLayout();
    void resetDspState();
    void applyPreFxStage(juce::AudioBuffer<float>& buffer);
    void applyChaosStage(juce::AudioBuffer<float>& buffer);
    void applyIrStage(juce::AudioBuffer<float>& buffer);
    void applyPostFxStage(juce::AudioBuffer<float>& buffer);
    void loadImpulseResponseFromMemory(const void* data, int dataSize, const juce::String& displayName);
    void loadImpulseResponseFromReader(juce::AudioFormatReader& reader, const juce::String& displayName);

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;

    juce::dsp::Gain<float> inputGain;
    juce::dsp::Gain<float> outputGain;

    std::vector<float> irBufferL;
    std::vector<float> irBufferR;
    int irReadPos = 0;
    std::atomic<bool> irLoaded { false };
    juce::String currentIrName { "NO IR LOADED" };
    mutable juce::SpinLock irLock;

    std::array<float, 8192> tunerRing {};
    std::atomic<int> tunerWritePos { 0 };

    PreFxState preFxState;
    PostFxState postFxState;

    float chaosPhase = 0.0f;
    float chaosEnv = 0.0f;
    float chaosPitchPhase = 0.0f;
    std::array<float, 16384> chaosDelayL {};
    std::array<float, 16384> chaosDelayR {};
    int chaosDelayWr = 0;

    float gateEnv = 0.0f;
    float wahEnv = 0.0f;
    float wahBpL = 0.0f, wahBpR = 0.0f;
    float wahLpL = 0.0f, wahLpR = 0.0f;
    float ampLpL = 0.0f, ampLpR = 0.0f;
    float ampHpL = 0.0f, ampHpR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessor)
};
