#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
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

    explicit Roots96AudioProcessorEditor(Roots96AudioProcessor& p);
    ~Roots96AudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void timerCallback() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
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

    Roots96AudioProcessor& audioProcessor;

    std::vector<KnobSlot> knobs;
    std::vector<ChoiceSlot> choices;
    std::vector<ToggleSlot> toggles;
    std::vector<IrKnob> irKnobs;

    juce::ComboBox presetBox;
    juce::TextButton applyPresetButton;

    juce::Rectangle<int> headBannerRect;
    juce::Rectangle<int> headBadgeRect;
    juce::Rectangle<int> presetPanelRect;
    juce::Rectangle<int> stripBarRect;
    juce::Rectangle<int> preampSectionRect;
    juce::Rectangle<int> dynamicsSectionRect;

    bool irDrawerOpen = false;
    float irDrawerProgress = 0.0f;
    juce::Rectangle<int> irButtonRect;
    juce::Rectangle<int> irDrawerRect;
    juce::Rectangle<int> irCloseRect;
    juce::Rectangle<int> irEnableRect;
    juce::Rectangle<int> irLoadRect;
    juce::Rectangle<int> irClearRect;
    std::unique_ptr<juce::FileChooser> irFileChooser;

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
    void buildPresetBar();
    void loadSprites();
    void configureTooltips();
    void addToggle(const char* paramId, const char* label);

    void setParamValue(const char* paramId, float plainValue);
    void setChoiceIndex(const char* paramId, int index);
    void applyFactoryPreset(int presetIndex);

    bool isToggleEffectParam(const juce::String& paramId) const noexcept;
    bool isRageChannel(int channelIndex, const juce::String& channelName) const;
    juce::Colour getChannelColour(int channelIndex, const juce::String& channelName) const;
    juce::Colour getBoostCharColour(const juce::String& charName, juce::Colour fallback) const;

    void drawToggleSwitch(juce::Graphics& g, const juce::Rectangle<float>& bounds,
                          const juce::String& label, bool isOn, juce::Colour ledColour) const;
    void drawVentSlots(juce::Graphics& g, const juce::Rectangle<int>& area, juce::Colour tint) const;
    void drawSpriteFallbackBackground(juce::Graphics& g) const;

    void layoutIrDrawer();
    void paintIrDrawer(juce::Graphics& g, juce::Colour accent);
    void openIrFileDialog();
    bool handleIrDrawerMouseDown(const juce::MouseEvent& event);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
