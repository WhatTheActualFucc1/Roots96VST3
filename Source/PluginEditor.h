#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <array>
#include <memory>
#include <vector>

namespace Roots96Ui {
juce::Font makePanelFont(float height, bool bold = false);
juce::Font makeBadgeFont(float height);
juce::Image extractStripFrame(const juce::Image& strip, int frameIndex, int totalFrames = -1);
} // namespace Roots96Ui

class Roots96AudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer,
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
        float boostTone = 10.0f;
        float wahSens = 6.5f;
        float wahPeak = 7.0f;
        float wahMix = 8.0f;
        float psSens = 7.0f;
        float psDepth = 6.5f;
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

    explicit Roots96AudioProcessorEditor(Roots96AudioProcessor&);
    ~Roots96AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    class SpriteLookAndFeel : public juce::LookAndFeel_V4 {
    public:
        SpriteLookAndFeel(juce::Image knob, juce::Image button);

        void setAccentColour(juce::Colour c) noexcept { accentColour = c; }
        juce::Colour getAccentColour() const noexcept { return accentColour; }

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
        const char* paramId = nullptr;
        juce::String label;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct ChoiceSlot {
        const char* paramId = nullptr;
        juce::String label;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    struct ToggleSlot {
        const char* paramId = nullptr;
        juce::String label;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::ToggleButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    struct IrKnob {
        const char* paramId = nullptr;
        juce::String label;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct ChaosKnob {
        const char* paramId = nullptr;
        juce::String label;
        float minVal = 0.0f;
        float maxVal = 10.0f;
        float defaultVal = 0.0f;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;

    void loadSprites();
    void buildControls();
    void buildIrDrawerControls();
    void buildChaosDrawerControls();
    void addToggle(const char* paramId, const char* label);
    void configureTooltips();

    void buildPresetBar();
    void loadUserPresets();
    void saveUserPresets() const;
    juce::File getUserPresetsFile() const;
    void refreshPresetBox(int selectId = -1);
    void applyPresetByIndex(int presetIndex);
    void openSavePresetDialog();
    void deleteSelectedUserPreset();

    void applyChaosPreset(int idx);
    void updateTunerFromAudio();

    float getParamPlainValue(const char* paramId, float fallback) const noexcept;
    int getChoiceIndex(const char* paramId, int fallback) const noexcept;
    void setParamValue(const char* paramId, float plainValue);
    void setChoiceIndex(const char* paramId, int index);

    bool isRageChannel(int channelIndex, const juce::String& channelName) const;
    juce::Colour getChannelColour(int channelIndex, const juce::String& channelName) const;
    juce::Colour getBoostCharColour(const juce::String& charName, juce::Colour fallback) const;
    bool isToggleEffectParam(const juce::String& paramId) const noexcept;

    void drawToggleSwitch(juce::Graphics& g, const juce::Rectangle<float>& bounds,
                          const juce::String& label, bool isOn, juce::Colour ledColour) const;
    void drawVentSlots(juce::Graphics& g, const juce::Rectangle<int>& area, juce::Colour tint) const;
    void drawSpriteFallbackBackground(juce::Graphics& g) const;

    void layoutDrawers();
    void paintIrDrawer(juce::Graphics& g, juce::Colour accent);
    void paintChaosDrawer(juce::Graphics& g, juce::Colour accent);
    bool handleDrawersMouseDown(const juce::MouseEvent& event);
    void openIrFileDialog();

    Roots96AudioProcessor& audioProcessor;

    std::unique_ptr<SpriteLookAndFeel> spriteLookAndFeel;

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

    std::vector<KnobSlot> knobs;
    std::vector<ChoiceSlot> choices;
    std::vector<ToggleSlot> toggles;
    std::vector<IrKnob> irKnobs;
    std::vector<ChaosKnob> chaosKnobs;

    juce::ComboBox presetBox;
    juce::TextButton applyPresetButton;
    juce::TextButton savePresetButton;
    juce::TextButton deletePresetButton;
    std::vector<UserPreset> userPresets;
    std::unique_ptr<juce::AlertWindow> savePresetDialog;

    juce::Rectangle<int> headBannerRect;
    juce::Rectangle<int> headBadgeRect;
    juce::Rectangle<int> presetPanelRect;
    juce::Rectangle<int> stripBarRect;
    juce::Rectangle<int> preampSectionRect;
    juce::Rectangle<int> dynamicsSectionRect;

    juce::Rectangle<int> chaosButtonRect;
    juce::Rectangle<int> irButtonRect;

    bool irDrawerOpen = false;
    bool chaosDrawerOpen = false;
    float irDrawerProgress = 0.0f;
    float chaosDrawerProgress = 0.0f;
    int chaosDrawerTab = 0; // 0 = CHAOS, 1 = TUNER, 2 = PRE-FX

    juce::Rectangle<int> irDrawerRect;
    juce::Rectangle<int> irCloseRect;
    juce::Rectangle<int> irEnableRect;
    juce::Rectangle<int> irLoadRect;
    juce::Rectangle<int> irClearRect;
    juce::Rectangle<int> postRevEnableRect;
    juce::Rectangle<int> postShimEnableRect;
    juce::Rectangle<int> postDlyEnableRect;

    juce::Rectangle<int> chaosDrawerRect;
    juce::Rectangle<int> chaosCloseRect;
    juce::Rectangle<int> chaosTabChaosRect;
    juce::Rectangle<int> chaosTabTunerRect;
    juce::Rectangle<int> chaosTabPreFxRect;
    juce::Rectangle<int> chaosPresetRect;
    juce::Rectangle<int> chaosEnableRect;
    juce::Rectangle<int> chaosModeRect;
    std::array<juce::Rectangle<int>, 3> chaosOctRects {};
    std::array<juce::Rectangle<int>, 3> tunerRefRects {};
    juce::Rectangle<int> preFxPhaserEnRect;
    juce::Rectangle<int> preFxFlangerEnRect;

    int chaosPresetIndex = 0;
    bool chaosMomentaryMode = false;
    bool chaosMomOctActive = false;
    bool chaosMomPwrActive = false;

    int tunerRefIdx = 1;
    float detectedHz = 0.0f;
    float smoothedCents = 0.0f;
    juce::String detectedNote { "--" };
    std::array<float, 4096> tunerScratch {};

    int lastChannelIndex = -1;
    bool lastPowerState = true;

    std::unique_ptr<juce::FileChooser> irFileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
