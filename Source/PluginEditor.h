#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <vector>
#include "PluginProcessor.h"

namespace Roots96Ui {
inline juce::Image extractStripFrame(const juce::Image& strip, int frameIndex, int preferredFrames = 0) {
    if (!strip.isValid())
        return {};

    const int w = strip.getWidth();
    const int h = strip.getHeight();
    if (w <= 0 || h <= 0)
        return {};

    if (h > w) {
        const int frames = preferredFrames > 0 ? preferredFrames : (h / w);
        if (frames > 1 && (h % frames) == 0) {
            const int frameH = h / frames;
            const int idx = juce::jlimit(0, frames - 1, frameIndex);
            return strip.getClippedImage(juce::Rectangle<int>(0, idx * frameH, w, frameH));
        }
        const int fallbackFrameH = w;
        const int maxIdx = juce::jmax(0, (h / juce::jmax(1, fallbackFrameH)) - 1);
        const int idx = juce::jlimit(0, maxIdx, frameIndex);
        return strip.getClippedImage(juce::Rectangle<int>(0, idx * fallbackFrameH, w, fallbackFrameH));
    }

    if (w > h) {
        const int frames = preferredFrames > 0 ? preferredFrames : (w / h);
        if (frames > 1 && (w % frames) == 0) {
            const int frameW = w / frames;
            const int idx = juce::jlimit(0, frames - 1, frameIndex);
            return strip.getClippedImage(juce::Rectangle<int>(idx * frameW, 0, frameW, h));
        }
    }

    return strip;
}

inline juce::Image extractVerticalFrames(const juce::Image& strip, int totalFrames, int frameIndex) {
    if (!strip.isValid() || totalFrames <= 1)
        return strip;

    const int w = strip.getWidth();
    const int h = strip.getHeight();
    if (w <= 0 || h < totalFrames)
        return strip;

    const int frameH = h / totalFrames;
    const int idx = juce::jlimit(0, totalFrames - 1, frameIndex);
    return strip.getClippedImage(juce::Rectangle<int>(0, idx * frameH, w, frameH));
}
} // namespace Roots96Ui

class SpriteLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    SpriteLookAndFeel(juce::Image knobImg, juce::Image toggleImg)
        : knobSprite(std::move(knobImg)), toggleSprite(std::move(toggleImg)) {}

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override {
        juce::ignoreUnused(slider);

        if (!knobSprite.isValid()) {
            juce::LookAndFeel_V4::drawRotarySlider(g, x, y, width, height,
                                                   sliderPosProportional, rotaryStartAngle,
                                                   rotaryEndAngle, slider);
            return;
        }

        const float clampedPos = juce::jlimit(0.0f, 1.0f, sliderPosProportional);
        const int w = knobSprite.getWidth();
        const int h = knobSprite.getHeight();
        const float size = static_cast<float>(juce::jmin(width, height));
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;

        if (h > w && w > 0) {
            const int approxFrames = juce::jmax(2, h / w);
            const int frameIndex = juce::roundToInt(clampedPos * static_cast<float>(approxFrames - 1));
            const juce::Image frame = Roots96Ui::extractStripFrame(knobSprite, frameIndex, approxFrames);

            if (frame.isValid()) {
                g.drawImage(frame,
                            juce::Rectangle<float>(cx - size * 0.5f, cy - size * 0.5f, size, size),
                            juce::RectanglePlacement::centred);
                return;
            }
        }

        const float angle = rotaryStartAngle + clampedPos * (rotaryEndAngle - rotaryStartAngle);
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(juce::AffineTransform::rotation(angle, cx, cy));
        g.drawImage(knobSprite,
                    juce::Rectangle<float>(cx - size * 0.5f, cy - size * 0.5f, size, size),
                    juce::RectanglePlacement::centred);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override {
        juce::ignoreUnused(buttonX, buttonY, buttonW, buttonH);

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
                g.fillRoundedRectangle(dst.reduced(1.0f), 3.0f);
            }
        }

        const float arrowX = static_cast<float>(width) - 14.0f;
        const float arrowY = static_cast<float>(height) * 0.5f;
        juce::Path arrow;
        arrow.addTriangle(arrowX - 3.5f, arrowY - 2.0f,
                          arrowX + 3.5f, arrowY - 2.0f,
                          arrowX, arrowY + 2.5f);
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
                g.fillRoundedRectangle(dst.reduced(1.0f), 3.0f);
            }
        }

        if (shouldDrawButtonAsHighlighted && !isActive) {
            g.setColour(juce::Colour(0x1affffff));
            g.fillRoundedRectangle(dst.reduced(1.0f), 3.0f);
        }
    }

private:
    juce::Image knobSprite;
    juce::Image toggleSprite;
};

class Roots96AudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         private juce::Timer {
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

    juce::TooltipWindow tooltipWindow { this, 350 };

    juce::Image backgroundSprite;
    juce::Image knobSprite;
    juce::Image toggleSprite;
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
    std::unique_ptr<SpriteLookAndFeel> spriteLookAndFeel;

    std::vector<KnobSlot> knobs;
    std::vector<ChoiceSlot> choices;
    std::vector<ToggleSlot> toggles;

    juce::Rectangle<int> headBannerRect;
    juce::Rectangle<int> headBadgeRect;
    juce::Rectangle<int> stripBarRect;
    juce::Rectangle<int> preampSectionRect;
    juce::Rectangle<int> dynamicsSectionRect;

    int lastChannelIndex = -1;
    bool lastPowerState = true;

    void timerCallback() override;
    void loadSprites();
    void buildControls();
    void addToggle(const char* paramId, const char* label);
    void configureTooltips();
    juce::Colour getChannelColour(int channelIndex) const;
    void drawSpriteFallbackBackground(juce::Graphics& g) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
