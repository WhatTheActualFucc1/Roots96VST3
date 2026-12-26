#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace {
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    auto add010 = [&](const char* id, const char* name, float def) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            id, name, juce::NormalisableRange<float>(0.0f, 10.0f, 0.1f), def));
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

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "channel", "CHANNEL", juce::StringArray{"JUNGLE", "RAGE"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "boost_en", "BOOST ENABLE", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "boost_char", "BOOST CHARACTER",
        juce::StringArray{"TUBE SCREAMER", "GRIND BOOSTER", "BRUTAL BOOST", "PRECISION DRIVE"}, 3));
    add010("boost_drv", "BOOST DRIVE", 4.0f);
    add010("boost_lvl", "BOOST LEVEL", 4.5f);
    add010("boost_tone", "BOOST TONE", 5.5f);
    add010("amp_sag", "AMP SAG", 4.5f);
    add010("air", "AIR", 4.5f);
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "atk_step", "PRECISION ATTACK", juce::StringArray{"1", "2", "3", "4", "5", "6"}, 2));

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
        "wah_en", "WAH ENABLE", juce::StringArray{"OFF", "ON"}, 0));
    add010("wah_sens", "WAH SENS", 6.5f);
    add010("wah_peak", "WAH PEAK", 7.0f);
    add010("wah_mix", "WAH MIX", 8.0f);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "oct_en", "OCTAVE", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "ps_en", "PITCH ENABLE", juce::StringArray{"OFF", "ON"}, 0));
    add010("ps_sens", "PITCH SENS", 7.0f);
    add010("ps_depth", "PITCH DEPTH", 6.5f);

    return { params.begin(), params.end() };
}
} // namespace

Roots96AudioProcessor::Roots96AudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", makeLayout()) {}

void Roots96AudioProcessor::prepareToPlay(double sampleRate, int) {
    dsp.prepare(sampleRate);
}

void Roots96AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    Roots96Params p;
    auto loadF = [&](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    auto loadI = [&](const char* id) { return static_cast<int>(std::lround(loadF(id))); };
    auto loadB = [&](const char* id) { return loadF(id) >= 0.5f ? 1 : 0; };

    p.grind = loadF("grind");
    p.thump = loadF("thump");
    p.bite = loadF("bite");
    p.clank = loadF("clank");
    p.midRoar = loadF("mid_roar");
    p.tight = loadF("tight");
    p.preampGain = loadF("preamp_gain");
    p.inputTrim = loadF("input_trim");
    p.headroom = loadF("headroom");
    p.bass = loadF("bass");
    p.mid = loadF("mid");
    p.treble = loadF("treble");
    p.presence = loadF("presence");
    p.lowMidCut = loadF("low_mid_cut");
    p.gateThresh = loadF("gate_thr");
    p.gateRelease = loadF("gate_rel");
    p.output = loadF("output");

    p.channel = loadI("channel");
    p.boostEnable = loadI("boost_en");
    p.boostCharacter = loadI("boost_char");
    p.boostDrive = loadF("boost_drv");
    p.boostLevel = loadF("boost_lvl");
    p.boostTone = loadF("boost_tone");
    p.ampSag = loadF("amp_sag");
    p.air = loadF("air");
    p.precisionAttack = loadI("atk_step");
    p.power = loadB("power");

    p.wahEnable = loadI("wah_en");
    p.wahSens = loadF("wah_sens");
    p.wahPeak = loadF("wah_peak");
    p.wahMix = loadF("wah_mix");
    p.octaveEnable = loadI("oct_en");
    p.pitchEnable = loadI("ps_en");
    p.pitchSens = loadF("ps_sens");
    p.pitchDepth = loadF("ps_depth");

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    dsp.processBlock(L, R, buffer.getNumSamples(), p);
}

juce::AudioProcessorEditor* Roots96AudioProcessor::createEditor() {
    return new Roots96AudioProcessorEditor(*this);
}

void Roots96AudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void Roots96AudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Roots96AudioProcessor();
}
