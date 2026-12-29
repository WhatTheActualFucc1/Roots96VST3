#pragma once

#include <array>
#include <memory>
#include <vector>

#include <JuceHeader.h>
#include "PluginProcessor.h"

class Roots96AudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer {
public:
    explicit Roots96AudioProcessorEditor(Roots96AudioProcessor&);
    ~Roots96AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    struct KnobSlot {
        juce::String paramId;
        juce::String label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    struct ToggleSlot {
        juce::String paramId;
        juce::String label;
        std::unique_ptr<juce::ToggleButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    struct ChoiceSlot {
        juce::String paramId;
        juce::String label;
        std::unique_ptr<juce::ComboBox> box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    void loadSprites();
    void buildControls();
    void layoutDrawers();
    void drawInnerButtonRing(juce::Graphics& g,
                             const juce::Rectangle<float>& circle,
                             float diam,
                             bool active,
                             juce::Colour accent) const;

    Roots96AudioProcessor& audioProcessor;

    // Основные секции корпуса
    juce::Rectangle<int> headBannerRect;
    juce::Rectangle<int> headBadgeRect;
    juce::Rectangle<int> presetPanelRect;
    juce::Rectangle<int> stripBarRect;
    juce::Rectangle<int> preampSectionRect;
    juce::Rectangle<int> dynamicsSectionRect;

    // Кнопки шторок и VU-метр в секции 02
    juce::Rectangle<int> irButtonRect;
    juce::Rectangle<int> chaosButtonRect;
    juce::Rectangle<int> irDrawerRect;
    juce::Rectangle<int> chaosDrawerRect;
    juce::Rectangle<int> vuMeterRect;
    juce::Rectangle<int> vuIrButtonRect;
    juce::Rectangle<int> vuChaosButtonRect;

    bool irActive = false;
    bool chaosActive = false;

    // Пресеты
    juce::ComboBox presetBox;
    juce::TextButton applyPresetButton;
    juce::TextButton savePresetButton;
    juce::TextButton deletePresetButton;
    juce::Rectangle<int> presetLoadLabelRect;
    juce::Rectangle<int> presetSaveLabelRect;
    juce::Rectangle<int> presetDelLabelRect;
    std::unique_ptr<juce::AlertWindow> savePresetDialog;

    // Контролы
    std::vector<KnobSlot> knobs;
    std::vector<ToggleSlot> toggles;
    std::vector<ChoiceSlot> choices;

    // Спрайты
    juce::Image geminiChassisSprite;
    std::array<juce::Image, 4> geminiButtonSprites;
    juce::Image vuDialSprite;
    juce::Image vuNeedleSprite;
    juce::Image vuGlassSprite;
    juce::Image vuFrameSprite;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
