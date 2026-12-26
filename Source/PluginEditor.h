#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <vector>
#include "PluginProcessor.h"

class SpriteLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    SpriteLookAndFeel(const juce::Image& knobImg, const juce::Image& toggleImg)
        : knobSprite(knobImg), toggleSprite(toggleImg) {}

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override {
        if (!knobSprite.isValid()) {
            juce::LookAndFeel_V4::drawRotarySlider(g, x, y, width, height,
                                                   sliderPosProportional, rotaryStartAngle,
                                                   rotaryEndAngle, slider);
            return;
        }

        const float size = static_cast<float>(juce::jmin(width, height));
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(juce::AffineTransform::rotation(angle, cx, cy));
        g.drawImage(knobSprite,
                    juce::Rectangle<float>(cx - size * 0.5f, cy - size * 0.5f, size, size),
                    juce::RectanglePlacement::centred);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override {
        if (!toggleSprite.isValid()) {
            juce::LookAndFeel_V4::drawComboBox(g, width, height, isButtonDown,
                                               buttonX, buttonY, buttonW, buttonH, box);
            return;
        }

        const bool isActive = isButtonDown || box.getSelectedId() > 1;
        const juce::Rectangle<float> dst(0.0f, 0.0f,
                                         static_cast<float>(width),
                                         static_cast<float>(height));

        if (toggleSprite.getWidth() >= toggleSprite.getHeight() * 2) {
            const int frameW = toggleSprite.getWidth() / 2;
            const int srcX = isActive ? frameW : 0;
            const juce::Image frame = toggleSprite.getClippedImage(
                juce::Rectangle<int>(srcX, 0, frameW, toggleSprite.getHeight()));
            g.drawImage(frame, dst, juce::RectanglePlacement::stretchToFit);
        } else {
            g.drawImage(toggleSprite, dst, juce::RectanglePlacement::stretchToFit);
            if (isActive) {
                g.setColour(juce::Colour(0x33ffe0b2));
                g.fillRoundedRectangle(dst.reduced(1.0f), 4.0f);
            }
        }

        const float arrowX = static_cast<float>(width) - 18.0f;
        const float arrowY = static_cast<float>(height) * 0.5f;
        juce::Path arrow;
        arrow.addTriangle(arrowX - 4.0f, arrowY - 2.5f,
                          arrowX + 4.0f, arrowY - 2.5f,
                          arrowX, arrowY + 3.0f);
        g.setColour(juce::Colour(0xfff2ece1));
        g.fillPath(arrow);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override {
        if (!toggleSprite.isValid()) {
            juce::LookAndFeel_V4::drawButtonBackground(g, button, backgroundColour,
                                                       shouldDrawButtonAsHighlighted,
                                                       shouldDrawButtonAsDown);
            return;
        }

        const bool isActive = button.getToggleState() || shouldDrawButtonAsDown;
        const juce::Rectangle<float> dst = button.getLocalBounds().toFloat();

        if (toggleSprite.getWidth() >= toggleSprite.getHeight() * 2) {
            const int frameW = toggleSprite.getWidth() / 2;
            const int srcX = isActive ? frameW : 0;
            const juce::Image frame = toggleSprite.getClippedImage(
                juce::Rectangle<int>(srcX, 0, frameW, toggleSprite.getHeight()));
            g.drawImage(frame, dst, juce::RectanglePlacement::stretchToFit);
        } else {
            g.drawImage(toggleSprite, dst, juce::RectanglePlacement::stretchToFit);
            if (isActive) {
                g.setColour(juce::Colour(0x38ffe0b2));
                g.fillRoundedRectangle(dst.reduced(1.0f), 4.0f);
            }
        }

        if (shouldDrawButtonAsHighlighted && !isActive) {
            g.setColour(juce::Colour(0x1affffff));
            g.fillRoundedRectangle(dst.reduced(1.0f), 4.0f);
        }
    }

private:
    const juce::Image& knobSprite;
    const juce::Image& toggleSprite;
};

class Roots96AudioProcessorEditor final : public juce::AudioProcessorEditor {
public:
    explicit Roots96AudioProcessorEditor(Roots96AudioProcessor&);
    ~Roots96AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct KnobSlot {
        juce::String paramId;
        juce::String label;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct ChoiceSlot {
        juce::String paramId;
        juce::String label;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    struct ToggleSlot {
        juce::String paramId;
        juce::String label;
        juce::Rectangle<int> bounds;
        std::unique_ptr<juce::ToggleButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    Roots96AudioProcessor& audioProcessor;

    juce::Image backgroundSprite;
    juce::Image knobSprite;
    juce::Image toggleSprite;
    std::unique_ptr<SpriteLookAndFeel> spriteLookAndFeel;

    std::vector<KnobSlot> knobs;
    std::vector<ChoiceSlot> choices;
    std::vector<ToggleSlot> toggles;

    void loadSprites();
    void buildControls();
    void addToggle(const char* paramId, const char* label);
    void drawSpriteFallbackBackground(juce::Graphics& g) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
