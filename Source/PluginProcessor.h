#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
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
    void updateIrFilters();
    void applyIrStage(juce::AudioBuffer<float>& buffer);

    double currentSampleRate = 44100.0;
    juce::uint32 currentBlockSize = 512;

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
