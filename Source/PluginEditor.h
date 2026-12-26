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

inline juce::Font makePanelFont(float height, bool bold = false) {
    const juce::StringArray preferred { "Bahnschrift", "Consolas", "Arial" };
    for (const auto& name : preferred) {
        if (juce::Font::findFonts().contains(name) || name == "Arial") {
            return juce::Font(juce::FontOptions(name, height, bold ? juce::Font::bold : juce::Font::plain));
        }
    }
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace Roots96Ui

class SpriteLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    SpriteLookAndFeel(juce::Image knobImg, juce::Image toggleImg)
        : knobSprite(std::move(knobImg)), toggleSprite(std::move(toggleImg)) {}

    void setAccentColour(juce::Colour c) noexcept { accentColour = c; }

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

        const bool isActive = isButtonDown || box.getSelectedId() > 1;
        const juce::Rectangle<float> dst(0.0f, 0.0f,
                                         static_cast<float>(width),
                                         static_cast<float>(height));

        if (toggleSprite.isValid()) {
            if (toggleSprite.getWidth() >= toggleSprite.getHeight() * 2) {
                const int frameW = toggleSprite.getWidth() / 2;
                const juce::Image frame = toggleSprite.getClippedImage(
                    juce::Rectangle<int>(isActive ? frameW : 0, 0, frameW, toggleSprite.getHeight()));
                g.drawImage(frame, dst, juce::RectanglePlacement::stretchToFit);
            } else {
                g.drawImage(toggleSprite, dst, juce::RectanglePlacement::stretchToFit);
            }
        } else {
            g.setColour(juce::Colour(0xff18191d));
            g.fillRoundedRectangle(dst, 3.0f);
        }

        g.setColour(isActive ? accentColour.withAlpha(0.95f) : juce::Colour(0x99d7b36a));
        g.drawRoundedRectangle(dst.reduced(0.75f), 3.0f, 1.2f);

        const float arrowX = static_cast<float>(width) - 13.0f;
        const float arrowY = static_cast<float>(height) * 0.5f;
        juce::Path arrow;
        arrow.addTriangle(arrowX - 3.5f, arrowY - 2.0f,
                          arrowX + 3.5f, arrowY - 2.0f,
                          arrowX, arrowY + 2.5f);
        g.setColour(isActive ? accentColour : juce::Colour(0xfff2ece1));
        g.fillPath(arrow);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override {
        juce::ignoreUnused(backgroundColour);

        const bool isActive = button.getToggleState() || shouldDrawButtonAsDown;
        const juce::Rectangle<float> dst = button.getLocalBounds().toFloat();

        if (toggleSprite.isValid()) {
            if (toggleSprite.getWidth() >= toggleSprite.getHeight() * 2) {
                const int frameW = toggleSprite.getWidth() / 2;
                const juce::Image frame = toggleSprite.getClippedImage(
                    juce::Rectangle<int>(isActive ? frameW : 0, 0, frameW, toggleSprite.getHeight()));
                g.drawImage(frame, dst, juce::RectanglePlacement::stretchToFit);
            } else {
                g.drawImage(toggleSprite, dst, juce::RectanglePlacement::stretchToFit);
            }
        } else {
            g.setColour(isActive ? juce::Colour(0xff2c2416) : juce::Colour(0xff17181c));
            g.fillRoundedRectangle(dst, 3.0f);
        }

        g.setColour(isActive ? accentColour : juce::Colour(0x88d7b36a));
        g.drawRoundedRectangle(dst.reduced(0.75f), 3.0f, 1.2f);

        if (shouldDrawButtonAsHighlighted && !isActive) {
            g.setColour(juce::Colour(0x18ffffff));
            g.fillRoundedRectangle(dst.reduced(1.0f), 3.0f);
        }
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override {
        return Roots96Ui::makePanelFont(11.0f, true);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int) override {
        return Roots96Ui::makePanelFont(11.0f, true);
    }

private:
    juce::Image knobSprite;
    juce::Image toggleSprite;
    juce::Colour accentColour { 0xffe0b84c };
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

    Roots96AudioProcessor& audioProcessor;
    juce::TooltipWindow tooltipWindow { this, 300 };

    juce::ComboBox presetBox;
    juce::TextButton applyPresetButton { "LOAD" };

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
    void buildPresetBar();
    void applyFactoryPreset(int presetIndex);
    void setParamValue(const char* paramId, float plainValue);
    void setChoiceIndex(const char* paramId, int index);
    void addToggle(const char* paramId, const char* label);
    void configureTooltips();
    bool isRageChannel(int channelIndex, const juce::String& channelName) const;
    juce::Colour getChannelColour(int channelIndex, const juce::String& channelName) const;
    void drawVentSlots(juce::Graphics& g, const juce::Rectangle<int>& area, juce::Colour tint) const;
    void drawSpriteFallbackBackground(juce::Graphics& g) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Roots96AudioProcessorEditor)
};
