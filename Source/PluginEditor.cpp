#include "PluginEditor.h"
#include <array>
#include <cmath>
#include <initializer_list>

#if ROOTS96_HAS_BINARY_ASSETS
#if defined(__has_include)
#if __has_include("BinaryData.h")
#include "BinaryData.h"
#elif __has_include("Roots96Assets/BinaryData.h")
#include "Roots96Assets/BinaryData.h"
#endif
#else
#include "BinaryData.h"
#endif
#endif

namespace Roots96Ui {
juce::Font makePanelFont(float height, bool bold) {
    auto opts = juce::FontOptions(height);
    if (bold)
        opts = opts.withStyle("Bold");
    return juce::Font(opts);
}

juce::Font makeBadgeFont(float height) {
    return juce::Font(juce::FontOptions(height).withStyle("Bold"));
}

juce::Image extractStripFrame(const juce::Image& strip, int frameIndex, int totalFrames) {
    if (!strip.isValid() || strip.getWidth() <= 0 || strip.getHeight() <= 0)
        return {};

    const int w = strip.getWidth();
    const int h = strip.getHeight();
    int frames = totalFrames;

    if (frames <= 0) {
        if (h > w && w > 0)
            frames = (h % 3 == 0) ? 3 : juce::jmax(1, h / w);
        else if (w > h && h > 0)
            frames = juce::jmax(1, w / h);
        else
            frames = 1;
    }

    const int idx = juce::jlimit(0, frames - 1, frameIndex);

    if (h >= w && frames > 1) {
        const int frameH = h / frames;
        const int y = juce::jlimit(0, h - frameH, idx * frameH);
        return strip.getClippedImage(juce::Rectangle<int>(0, y, w, frameH));
    }

    if (w > h && frames > 1) {
        const int frameW = w / frames;
        const int x = juce::jlimit(0, w - frameW, idx * frameW);
        return strip.getClippedImage(juce::Rectangle<int>(x, 0, frameW, h));
    }

    return strip;
}
} // namespace Roots96Ui

Roots96AudioProcessorEditor::SpriteLookAndFeel::SpriteLookAndFeel(juce::Image knob,
                                                                 juce::Image button)
    : knobStrip(std::move(knob)), buttonStrip(std::move(button)) {}

void Roots96AudioProcessorEditor::SpriteLookAndFeel::drawRotarySlider(
    juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
    float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider) {
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
    const float diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const auto knobRect = juce::Rectangle<float>(bounds.getCentreX() - diameter * 0.5f,
                                                 bounds.getCentreY() - diameter * 0.5f,
                                                 diameter, diameter);

    if (knobStrip.isValid()) {
        const int w = knobStrip.getWidth();
        const int h = knobStrip.getHeight();
        const int frames = (h > w && w > 0) ? juce::jmax(1, h / w) : 1;
        const int frameIdx = juce::jlimit(0, frames - 1,
                                          juce::roundToInt(juce::jlimit(0.0f, 1.0f, sliderPos) * (frames - 1)));
        const auto frame = Roots96Ui::extractStripFrame(knobStrip, frameIdx, frames);
        if (frame.isValid()) {
            g.drawImage(frame, knobRect, juce::RectanglePlacement::centred);
            g.setColour(accentColour.withAlpha(slider.isEnabled() ? 0.55f : 0.2f));
            g.drawEllipse(knobRect.reduced(1.5f), 1.2f);
            return;
        }
    }

    slider.getLookAndFeel().drawRotarySlider(g, x, y, width, height, sliderPos,
                                            rotaryStartAngle, rotaryEndAngle, slider);
    juce::ignoreUnused(accentColour);
}

void Roots96AudioProcessorEditor::SpriteLookAndFeel::drawButtonBackground(
    juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    const auto r = button.getLocalBounds().toFloat();
    if (buttonStrip.isValid()) {
        const int frame = shouldDrawButtonAsDown ? 2 : (shouldDrawButtonAsHighlighted ? 1 : 0);
        const auto img = Roots96Ui::extractStripFrame(buttonStrip, frame, 3);
        if (img.isValid()) {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.setOpacity(1.0f);
            g.drawImage(img, r, juce::RectanglePlacement::stretchToFit);
            g.setColour(shouldDrawButtonAsDown ? juce::Colour(0x66ffffff) : juce::Colour(0x2effffff));
            g.drawRoundedRectangle(r.reduced(0.6f), 3.0f, 1.0f);
            return;
        }
    }

    const juce::Colour base = backgroundColour.isTransparent() ? juce::Colour(0xff1b1e26) : backgroundColour;
    g.setColour(shouldDrawButtonAsDown ? base.brighter(0.18f) : base);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0x78ffffff) : juce::Colour(0x30ffffff));
    g.drawRoundedRectangle(r.reduced(0.6f), 3.0f, 1.0f);
}

void Roots96AudioProcessorEditor::SpriteLookAndFeel::drawButtonText(
    juce::Graphics& g, juce::TextButton& button,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    auto r = button.getLocalBounds().reduced(3, 2);
    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    const juce::Colour txtCol = shouldDrawButtonAsDown
                                  ? juce::Colour(0xffffffff)
                                  : (shouldDrawButtonAsHighlighted ? juce::Colour(0xfffff6e5)
                                                                   : juce::Colour(0xffe6dfd0));
    g.setColour(juce::Colour(0xcc000000));
    g.drawFittedText(button.getButtonText(), r.translated(0, 1), juce::Justification::centred, 1);
    g.setColour(txtCol);
    g.drawFittedText(button.getButtonText(), r, juce::Justification::centred, 1);
}

namespace {
juce::String normalizeResourceKey(const juce::String& s) {
    return s.toLowerCase().removeCharacters("_- .");
}

#if ROOTS96_HAS_BINARY_ASSETS
const char* resolveBinaryResourceName(const char* requestedName) {
    if (requestedName == nullptr || *requestedName == '\0')
        return nullptr;

    int unusedSize = 0;
    if (Roots96BinaryData::getNamedResource(requestedName, unusedSize) != nullptr)
        return requestedName;

    const juce::String targetKey = normalizeResourceKey(juce::String(requestedName));

    for (int i = 0; i < Roots96BinaryData::namedResourceListSize; ++i) {
        const char* candidate = Roots96BinaryData::namedResourceList[i];
        if (candidate == nullptr)
            continue;

        if (normalizeResourceKey(juce::String(candidate)) == targetKey)
            return candidate;
    }

    for (int i = 0; i < Roots96BinaryData::namedResourceListSize; ++i) {
        const char* candidate = Roots96BinaryData::namedResourceList[i];
        if (candidate == nullptr)
            continue;

        const juce::String key = normalizeResourceKey(juce::String(candidate));
        if (key.contains(targetKey) || targetKey.contains(key))
            return candidate;
    }

    return nullptr;
}
#endif

juce::Image loadImageFromBinary(const char* resourceName) {
#if ROOTS96_HAS_BINARY_ASSETS
    const char* resolved = resolveBinaryResourceName(resourceName);
    if (resolved == nullptr)
        return {};

    int size = 0;
    const char* data = Roots96BinaryData::getNamedResource(resolved, size);
    if (data != nullptr && size > 0) {
        const juce::Image img = juce::ImageFileFormat::loadFrom(data, static_cast<size_t>(size));
        if (img.isValid())
            return img;
    }
#else
    juce::ignoreUnused(resourceName);
#endif
    return {};
}

juce::Image loadFirstValidImage(std::initializer_list<const char*> names) {
    for (const char* name : names) {
        juce::Image img = loadImageFromBinary(name);
        if (img.isValid())
            return img;
    }
    return {};
}

juce::String u8(const char* s) {
    return juce::String::fromUTF8(s);
}

const std::array<Roots96AudioProcessorEditor::FactoryPreset, 15>& getFactoryPresets() {
    static const std::array<Roots96AudioProcessorEditor::FactoryPreset, 15> presets {{
        { "Groove", 0, 1, 3, 2, 0, 0, 0, 0, 0,
          5.0f, 6.5f, 4.5f, 6.5f, 6.0f, 5.5f, 5.0f, 4.5f, 5.5f, 4.5f, 4.5f, 5.5f,
          6.0f, 4.0f, 6.0f, 6.0f, 5.5f, 3.5f, 2.5f,
          4.0f, 4.5f, 10.0f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Tight Riff", 0, 1, 3, 2, 0, 0, 0, 0, 0,
          5.5f, 7.2f, 4.0f, 7.6f, 7.2f, 6.4f, 6.8f, 6.0f, 7.4f, 3.8f, 5.0f, 5.5f,
          6.8f, 4.8f, 6.2f, 6.5f, 6.8f, 4.2f, 2.0f,
          5.2f, 5.5f, 10.0f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Drop Octave", 1, 1, 3, 3, 0, 1, 0, 0, 0,
          5.0f, 6.8f, 5.2f, 7.0f, 6.6f, 6.0f, 5.8f, 5.0f, 8.2f, 3.5f, 5.2f, 5.0f,
          5.4f, 3.6f, 6.5f, 6.8f, 7.5f, 4.8f, 1.8f,
          4.6f, 4.8f, 10.0f, 6.5f, 7.0f, 8.0f, 8.0f, 7.5f },

        { "Rage Wah", 1, 1, 0, 1, 1, 0, 1, 0, 0,
          5.2f, 7.8f, 4.2f, 7.8f, 5.2f, 7.2f, 5.5f, 7.0f, 5.0f, 4.8f, 5.8f, 5.2f,
          5.2f, 6.4f, 6.8f, 7.2f, 4.5f, 3.2f, 3.2f,
          5.8f, 5.2f, 10.0f, 7.4f, 8.6f, 8.5f, 8.5f, 7.0f },

        { "Fat Fuzz Thall", 2, 1, 4, 2, 0, 0, 0, 1, 1,
          5.4f, 7.5f, 4.6f, 7.4f, 6.8f, 6.2f, 5.6f, 6.0f, 6.8f, 4.2f, 5.2f, 5.5f,
          6.6f, 4.6f, 6.4f, 6.2f, 6.0f, 4.0f, 2.2f,
          6.5f, 5.2f, 10.0f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "KORN - BLIND RHYTHM", 1, 1, 3, 2, 0, 0, 0, 0, 0, 5.40f, 8.00f, 4.00f, 8.00f, 7.40f, 6.80f, 6.90f, 4.20f, 7.60f, 4.00f, 6.80f, 5.20f, 6.70f, 3.80f, 7.00f, 7.20f, 5.40f, 5.00f, 2.40f, 4.20f, 5.40f, 7.00f, 6.20f, 5.40f, 6.80f, 6.50f, 6.20f },
        { "KORN - BLIND LEAD", 1, 1, 3, 2, 0, 0, 0, 0, 0, 5.20f, 7.60f, 4.40f, 7.60f, 6.80f, 7.00f, 6.40f, 5.80f, 6.80f, 4.40f, 7.60f, 5.00f, 6.20f, 5.20f, 7.40f, 7.60f, 5.00f, 4.40f, 2.40f, 4.00f, 5.80f, 6.80f, 6.40f, 6.40f, 7.40f, 6.00f, 6.40f },
        { "LIMP BIZKIT - BREAK STUFF", 1, 1, 1, 2, 0, 0, 0, 0, 0, 5.60f, 7.60f, 4.20f, 7.40f, 7.00f, 6.80f, 6.60f, 5.40f, 7.00f, 4.40f, 5.80f, 5.30f, 6.80f, 4.50f, 6.40f, 6.30f, 5.00f, 5.20f, 2.60f, 5.00f, 5.60f, 6.80f, 6.80f, 5.80f, 6.40f, 6.80f, 6.20f },
        { "LIMP BIZKIT - FILTHY GROOVE", 1, 1, 4, 2, 0, 0, 0, 0, 1, 5.20f, 7.20f, 3.80f, 8.00f, 7.80f, 6.20f, 7.20f, 4.60f, 6.80f, 4.00f, 5.60f, 5.00f, 7.20f, 4.00f, 6.20f, 6.00f, 5.20f, 5.00f, 2.40f, 5.40f, 5.80f, 7.00f, 6.40f, 5.80f, 6.40f, 6.60f, 6.00f },
        { "DEFTONES - MY OWN SUMMER", 0, 1, 3, 2, 0, 0, 0, 0, 0, 5.20f, 7.00f, 5.00f, 7.00f, 7.20f, 5.80f, 5.80f, 5.80f, 6.80f, 5.00f, 5.20f, 5.40f, 6.40f, 4.80f, 6.00f, 5.60f, 5.80f, 4.20f, 3.00f, 4.40f, 5.60f, 6.60f, 5.60f, 5.60f, 6.00f, 6.20f, 6.40f },
        { "DEFTONES - MY OWN SUMMER WIDE", 0, 1, 3, 2, 0, 0, 0, 0, 0, 5.00f, 6.80f, 5.40f, 6.80f, 6.80f, 6.20f, 5.40f, 6.20f, 6.40f, 5.20f, 6.80f, 5.40f, 6.00f, 5.20f, 6.40f, 6.80f, 5.80f, 4.00f, 3.00f, 4.00f, 5.80f, 6.40f, 5.80f, 6.80f, 7.00f, 6.00f, 6.80f },
        { "LEAD - STARFALL", 1, 1, 3, 2, 0, 0, 0, 0, 0, 5.00f, 7.80f, 4.60f, 7.80f, 6.60f, 7.20f, 6.40f, 6.20f, 6.80f, 4.20f, 7.80f, 5.00f, 6.00f, 5.60f, 7.20f, 7.80f, 5.00f, 3.80f, 2.00f, 4.20f, 5.80f, 6.60f, 6.40f, 7.00f, 7.60f, 6.20f, 6.80f },
        { "LEAD - VORTEX ENGINE", 1, 1, 2, 2, 0, 0, 0, 0, 0, 5.00f, 7.20f, 4.00f, 7.60f, 6.80f, 6.80f, 7.00f, 5.20f, 6.80f, 4.20f, 7.20f, 5.00f, 6.40f, 4.80f, 6.80f, 7.20f, 5.20f, 4.20f, 2.20f, 5.00f, 5.80f, 6.80f, 6.00f, 6.40f, 7.00f, 6.40f, 6.80f },
        { "LEAD - FEEDBACK RIOT", 1, 1, 4, 2, 1, 1, 1, 0, 1, 5.20f, 7.40f, 3.80f, 8.20f, 7.00f, 6.40f, 7.80f, 4.80f, 6.60f, 3.80f, 7.00f, 4.80f, 6.80f, 4.20f, 6.80f, 7.00f, 5.00f, 4.00f, 2.00f, 5.20f, 5.80f, 7.00f, 6.40f, 6.00f, 7.20f, 6.80f, 6.80f },
        { "CLASSIC METAL LEAD", 1, 1, 0, 2, 0, 0, 0, 0, 0, 5.40f, 7.60f, 5.00f, 7.40f, 6.60f, 7.00f, 6.20f, 6.00f, 7.20f, 4.60f, 6.60f, 5.20f, 6.40f, 5.20f, 6.60f, 7.20f, 5.20f, 4.40f, 2.40f, 5.00f, 5.80f, 6.60f, 6.40f, 6.40f, 7.20f, 6.40f, 6.80f },
    }};
    return presets;
}

const std::array<Roots96AudioProcessorEditor::ChaosPreset, 5>& getChaosPresets() {
    static const std::array<Roots96AudioProcessorEditor::ChaosPreset, 5> presets {{
        { "INIT / CLEAN",     0.0f, 0.0f, 2.5f, 1.0f, 0, 100.0f,  0.0f, true },
        { "BREAKDOWN DIVE",   2.2f, 3.4f, 3.0f, 1.8f, 0,  65.0f, -0.5f, true },
        { "OCTAVE RISE",      0.8f, 0.6f, 2.0f, 5.5f, 1,  55.0f, -1.0f, true },
        { "DEATHCORE SHRIEK", 4.0f, 2.5f, 6.2f, 0.8f, 2,  45.0f, -2.0f, true },
        { "CHAOS WOBBLE",     6.8f, 7.5f, 5.0f, 3.2f, 1,  75.0f, -1.5f, true }
    }};
    return presets;
}

float detectPitchYin(const float* samples, int n, double sampleRate) {
    if (samples == nullptr || n < 512 || sampleRate <= 1000.0)
        return 0.0f;

    float rms = 0.0f;
    for (int i = 0; i < n; ++i)
        rms += samples[i] * samples[i];
    rms = std::sqrt(rms / static_cast<float>(n));
    if (rms < 0.008f)
        return 0.0f;

    const int minTau = juce::jmax(2, static_cast<int>(sampleRate / 1200.0));
    const int maxTau = juce::jmin(n / 2, static_cast<int>(sampleRate / 32.0));
    if (maxTau <= minTau + 2)
        return 0.0f;

    std::vector<float> diff(static_cast<size_t>(maxTau + 1), 0.0f);
    for (int tau = 1; tau <= maxTau; ++tau) {
        double sum = 0.0;
        const int limit = n - tau;
        for (int i = 0; i < limit; ++i) {
            const double d = static_cast<double>(samples[i] - samples[i + tau]);
            sum += d * d;
        }
        diff[static_cast<size_t>(tau)] = static_cast<float>(sum);
    }

    std::vector<float> cmnd(static_cast<size_t>(maxTau + 1), 1.0f);
    double runningSum = 0.0;
    for (int tau = 1; tau <= maxTau; ++tau) {
        runningSum += diff[static_cast<size_t>(tau)];
        cmnd[static_cast<size_t>(tau)] = runningSum > 1.0e-9
            ? diff[static_cast<size_t>(tau)] * static_cast<float>(tau) / static_cast<float>(runningSum)
            : 1.0f;
    }

    int bestTau = -1;
    const float threshold = 0.14f;
    for (int tau = minTau; tau < maxTau; ++tau) {
        if (cmnd[static_cast<size_t>(tau)] < threshold) {
            while (tau + 1 < maxTau && cmnd[static_cast<size_t>(tau + 1)] < cmnd[static_cast<size_t>(tau)])
                ++tau;
            bestTau = tau;
            break;
        }
    }

    if (bestTau < 0)
        return 0.0f;

    float betterTau = static_cast<float>(bestTau);
    if (bestTau > minTau && bestTau + 1 <= maxTau) {
        const float s0 = cmnd[static_cast<size_t>(bestTau - 1)];
        const float s1 = cmnd[static_cast<size_t>(bestTau)];
        const float s2 = cmnd[static_cast<size_t>(bestTau + 1)];
        const float denom = 2.0f * (s0 - 2.0f * s1 + s2);
        if (std::abs(denom) > 1.0e-6f)
            betterTau += (s0 - s2) / denom;
    }

    const float hz = static_cast<float>(sampleRate / static_cast<double>(betterTau));
    return (hz >= 32.0f && hz <= 1200.0f) ? hz : 0.0f;
}

int getLogoFrameIndex(bool powerOn, bool rageMode, bool thallMode) noexcept {
    if (!powerOn || thallMode)
        return 0;
    return rageMode ? 2 : 1;
}

juce::Image extractFrameSafe(const juce::Image& strip, int frameIndex, int frames = 3) {
    if (!strip.isValid() || frames <= 0)
        return {};

    const int w = strip.getWidth();
    const int h = strip.getHeight();
    const int idx = juce::jlimit(0, frames - 1, frameIndex);

    juce::Rectangle<int> src;
    if (frames > 1 && w > h * 1.2) {
        const int frameW = juce::jmax(1, w / frames);
        const int x = (idx == frames - 1) ? (w - frameW) : (idx * frameW);
        src = { juce::jlimit(0, w - frameW, x), 0, frameW, h };
    } else if (frames > 1) {
        const int frameH = juce::jmax(1, h / frames);
        const int y = (idx == frames - 1) ? (h - frameH) : (idx * frameH);
        src = { 0, juce::jlimit(0, h - frameH, y), w, frameH };
    } else {
        src = { 0, 0, w, h };
    }

    juce::Image out(juce::Image::ARGB, src.getWidth(), src.getHeight(), true);
    juce::Graphics og(out);
    og.drawImage(strip,
                 0, 0, out.getWidth(), out.getHeight(),
                 src.getX(), src.getY(), src.getWidth(), src.getHeight());
    return out;
}
} // namespace

Roots96AudioProcessorEditor::Roots96AudioProcessorEditor(Roots96AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    loadUserPresets();
    buildControls();
    buildIrDrawerControls();
    buildFxDrawerControls();
    buildChaosDrawerControls();
    buildPresetBar();
    loadSprites();
    configureTooltips();

    for (auto& t : toggles)
        if (t.button) t.button->setVisible(false);
    for (auto& c : choices)
        if (c.combo) c.combo->setVisible(false);
    for (auto& k : irKnobs)
        if (k.slider) k.slider->setVisible(false);
    for (auto& k : fxKnobs)
        if (k.slider) k.slider->setVisible(false);
    for (auto& k : chaosKnobs)
        if (k.slider) k.slider->setVisible(false);

    setResizable(true, true);
    setResizeLimits(1024, 580, 2100, 1200);
    setSize(1360, 740);

    startTimerHz(30);
}

Roots96AudioProcessorEditor::~Roots96AudioProcessorEditor() {
    stopTimer();
    savePresetDialog.reset();

    presetBox.setLookAndFeel(nullptr);
    applyPresetButton.setLookAndFeel(nullptr);
    savePresetButton.setLookAndFeel(nullptr);
    deletePresetButton.setLookAndFeel(nullptr);

    for (auto& k : knobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& k : irKnobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& k : fxKnobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& k : chaosKnobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& c : choices)
        if (c.combo) c.combo->setLookAndFeel(nullptr);
    for (auto& t : toggles)
        if (t.button) t.button->setLookAndFeel(nullptr);
}

bool Roots96AudioProcessorEditor::isToggleEffectParam(const juce::String& paramId) const noexcept {
    return paramId == "boost_en" || paramId == "wah_en" || paramId == "oct_en" || paramId == "ps_en";
}

juce::Colour Roots96AudioProcessorEditor::getBoostCharColour(const juce::String& charName,
                                                             juce::Colour fallback) const {
    const auto upper = charName.toUpperCase();
    if (upper.contains("FUZZ"))
        return juce::Colour(0xff4cc3ff);
    if (upper.contains("TUBE SCREAMER") || upper.contains("TS"))
        return juce::Colour(0xff6ee05a);
    if (upper.contains("GRIND"))
        return juce::Colour(0xffffb347);
    if (upper.contains("BRUTAL"))
        return juce::Colour(0xffff5252);
    if (upper.contains("PRECISION"))
        return juce::Colour(0xfff5d76e);
    return fallback;
}

juce::File Roots96AudioProcessorEditor::getUserPresetsFile() const {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Roots96")
        .getChildFile("presets.xml");
}

void Roots96AudioProcessorEditor::loadUserPresets() {
    userPresets.clear();
    const auto file = getUserPresetsFile();
    if (!file.existsAsFile())
        return;

    std::unique_ptr<juce::XmlElement> root(juce::XmlDocument::parse(file));
    if (root == nullptr || !root->hasTagName("ROOTS96_USER_PRESETS"))
        return;

    for (auto* elem : root->getChildIterator()) {
        if (!elem->hasTagName("Preset"))
            continue;

        UserPreset p;
        p.name = elem->getStringAttribute("name").trim();
        if (p.name.isEmpty())
            continue;

        p.channelIdx   = elem->getIntAttribute("channel", 0);
        p.boostEnIdx   = elem->getIntAttribute("boost_en", 1);
        p.boostCharIdx = elem->getIntAttribute("boost_char", 3);
        p.atkStepIdx   = elem->getIntAttribute("atk_step", 2);
        p.wahEnIdx     = elem->getIntAttribute("wah_en", 0);
        p.octEnIdx     = elem->getIntAttribute("oct_en", 0);
        p.psEnIdx      = elem->getIntAttribute("ps_en", 0);
        p.thallEnIdx   = elem->getIntAttribute("thall_en", p.channelIdx == 2 ? 1 : 0);
        p.boostFuzzIdx = elem->getIntAttribute("boost_fuzz", p.boostCharIdx == 4 ? 1 : 0);

        p.inputTrim    = static_cast<float>(elem->getDoubleAttribute("input_trim", 5.0));
        p.preampGain   = static_cast<float>(elem->getDoubleAttribute("preamp_gain", 6.5));
        p.headroom     = static_cast<float>(elem->getDoubleAttribute("headroom", 4.5));
        p.grind        = static_cast<float>(elem->getDoubleAttribute("grind", 6.5));
        p.thump        = static_cast<float>(elem->getDoubleAttribute("thump", 6.0));
        p.bite         = static_cast<float>(elem->getDoubleAttribute("bite", 5.5));
        p.clank        = static_cast<float>(elem->getDoubleAttribute("clank", 5.0));
        p.midRoar      = static_cast<float>(elem->getDoubleAttribute("mid_roar", 4.5));
        p.tight        = static_cast<float>(elem->getDoubleAttribute("tight", 5.5));
        p.ampSag       = static_cast<float>(elem->getDoubleAttribute("amp_sag", 4.5));
        p.air          = static_cast<float>(elem->getDoubleAttribute("air", 4.5));
        p.output       = static_cast<float>(elem->getDoubleAttribute("output", 5.5));

        p.bass         = static_cast<float>(elem->getDoubleAttribute("bass", 6.0));
        p.mid          = static_cast<float>(elem->getDoubleAttribute("mid", 4.0));
        p.treble       = static_cast<float>(elem->getDoubleAttribute("treble", 6.0));
        p.presence     = static_cast<float>(elem->getDoubleAttribute("presence", 6.0));
        p.lowMidCut    = static_cast<float>(elem->getDoubleAttribute("low_mid_cut", 5.5));
        p.gateThr      = static_cast<float>(elem->getDoubleAttribute("gate_thr", 3.5));
        p.gateRel      = static_cast<float>(elem->getDoubleAttribute("gate_rel", 2.5));

        p.boostDrv     = static_cast<float>(elem->getDoubleAttribute("boost_drv", 4.0));
        p.boostLvl     = static_cast<float>(elem->getDoubleAttribute("boost_lvl", 4.5));
        p.boostTone    = static_cast<float>(elem->getDoubleAttribute("boost_tone", 10.0));
        p.wahSens      = static_cast<float>(elem->getDoubleAttribute("wah_sens", 6.5));
        p.wahPeak      = static_cast<float>(elem->getDoubleAttribute("wah_peak", 7.0));
        p.wahMix       = static_cast<float>(elem->getDoubleAttribute("wah_mix", 8.0));
        p.psSens       = static_cast<float>(elem->getDoubleAttribute("ps_sens", 7.0));
        p.psDepth      = static_cast<float>(elem->getDoubleAttribute("ps_depth", 6.5));

        userPresets.push_back(std::move(p));
    }
}

void Roots96AudioProcessorEditor::saveUserPresets() const {
    const auto file = getUserPresetsFile();
    file.getParentDirectory().createDirectory();

    juce::XmlElement root("ROOTS96_USER_PRESETS");
    for (const auto& p : userPresets) {
        auto* elem = root.createNewChildElement("Preset");
        elem->setAttribute("name", p.name);
        elem->setAttribute("channel", p.channelIdx);
        elem->setAttribute("boost_en", p.boostEnIdx);
        elem->setAttribute("boost_char", p.boostCharIdx);
        elem->setAttribute("atk_step", p.atkStepIdx);
        elem->setAttribute("wah_en", p.wahEnIdx);
        elem->setAttribute("oct_en", p.octEnIdx);
        elem->setAttribute("ps_en", p.psEnIdx);
        elem->setAttribute("thall_en", p.thallEnIdx);
        elem->setAttribute("boost_fuzz", p.boostFuzzIdx);

        elem->setAttribute("input_trim", p.inputTrim);
        elem->setAttribute("preamp_gain", p.preampGain);
        elem->setAttribute("headroom", p.headroom);
        elem->setAttribute("grind", p.grind);
        elem->setAttribute("thump", p.thump);
        elem->setAttribute("bite", p.bite);
        elem->setAttribute("clank", p.clank);
        elem->setAttribute("mid_roar", p.midRoar);
        elem->setAttribute("tight", p.tight);
        elem->setAttribute("amp_sag", p.ampSag);
        elem->setAttribute("air", p.air);
        elem->setAttribute("output", p.output);

        elem->setAttribute("bass", p.bass);
        elem->setAttribute("mid", p.mid);
        elem->setAttribute("treble", p.treble);
        elem->setAttribute("presence", p.presence);
        elem->setAttribute("low_mid_cut", p.lowMidCut);
        elem->setAttribute("gate_thr", p.gateThr);
        elem->setAttribute("gate_rel", p.gateRel);

        elem->setAttribute("boost_drv", p.boostDrv);
        elem->setAttribute("boost_lvl", p.boostLvl);
        elem->setAttribute("boost_tone", p.boostTone);
        elem->setAttribute("wah_sens", p.wahSens);
        elem->setAttribute("wah_peak", p.wahPeak);
        elem->setAttribute("wah_mix", p.wahMix);
        elem->setAttribute("ps_sens", p.psSens);
        elem->setAttribute("ps_depth", p.psDepth);
    }

    root.writeTo(file);
}

void Roots96AudioProcessorEditor::refreshPresetBox(int selectId) {
    const auto& factory = getFactoryPresets();
    presetBox.clear(juce::dontSendNotification);

    int nextId = 1;
    for (const auto& p : factory)
        presetBox.addItem(p.name, nextId++);
    if (!userPresets.empty()) {
        presetBox.addSeparator();
        for (const auto& p : userPresets)
            presetBox.addItem(u8("[User] ") + p.name, nextId++);
    }

    const int maxId = static_cast<int>(factory.size() + userPresets.size());
    const int targetId = selectId > 0 ? juce::jmin(selectId, maxId) : 1;
    if (maxId > 0)
        presetBox.setSelectedId(targetId, juce::dontSendNotification);

    const int selectedIdx = presetBox.getSelectedId() - 1;
    deletePresetButton.setEnabled(selectedIdx >= static_cast<int>(factory.size()));
}

void Roots96AudioProcessorEditor::buildPresetBar() {
    presetBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff13151a));
    presetBox.setColour(juce::ComboBox::textColourId, juce::Colour(0xfff2e8d5));
    presetBox.setColour(juce::ComboBox::outlineColourId, juce::Colour(0x38ffffff));
    presetBox.setColour(juce::ComboBox::arrowColourId, juce::Colour(0xffcbbd9f));
    presetBox.setTooltip(u8("Заводские и пользовательские пресеты"));
    presetBox.onChange = [this]() {
        const int idx = presetBox.getSelectedId() - 1;
        const int factoryCount = static_cast<int>(getFactoryPresets().size());
        deletePresetButton.setEnabled(idx >= factoryCount);
    };
    addAndMakeVisible(presetBox);

    auto stylePresetBtn = [](juce::TextButton& btn, juce::Colour bg, juce::Colour fg, juce::Colour border) {
        btn.setColour(juce::TextButton::buttonColourId, bg);
        btn.setColour(juce::TextButton::buttonOnColourId, bg.brighter(0.15f));
        btn.setColour(juce::TextButton::textColourOffId, fg);
        btn.setColour(juce::TextButton::textColourOnId, fg);
        btn.setColour(juce::ComboBox::outlineColourId, border);
    };

    applyPresetButton.setButtonText("LOAD");
    stylePresetBtn(applyPresetButton, juce::Colour(0xff22262f), juce::Colour(0xfffff5e2), juce::Colour(0x55ffffff));
    applyPresetButton.onClick = [this]() {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            applyPresetByIndex(id - 1);
    };
    addAndMakeVisible(applyPresetButton);

    savePresetButton.setButtonText("SAVE");
    stylePresetBtn(savePresetButton, juce::Colour(0xff191c22), juce::Colour(0xffe2dac9), juce::Colour(0x38ffffff));
    savePresetButton.onClick = [this]() { openSavePresetDialog(); };
    addAndMakeVisible(savePresetButton);

    deletePresetButton.setButtonText("DEL");
    stylePresetBtn(deletePresetButton, juce::Colour(0xff241719), juce::Colour(0xffe5b8b8), juce::Colour(0x44e05a47));
    deletePresetButton.onClick = [this]() { deleteSelectedUserPreset(); };
    addAndMakeVisible(deletePresetButton);

    refreshPresetBox(1);
}

float Roots96AudioProcessorEditor::getParamPlainValue(const char* paramId, float fallback) const noexcept {
    auto* raw = audioProcessor.apvts.getRawParameterValue(paramId);
    return raw != nullptr ? raw->load() : fallback;
}

int Roots96AudioProcessorEditor::getChoiceIndex(const char* paramId, int fallback) const noexcept {
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
            audioProcessor.apvts.getParameter(paramId))) {
        return choice->getIndex();
    }
    return fallback;
}

void Roots96AudioProcessorEditor::setParamValue(const char* paramId, float plainValue) {
    if (auto* param = audioProcessor.apvts.getParameter(paramId)) {
        const float norm = param->convertTo0to1(plainValue);
        param->beginChangeGesture();
        param->setValueNotifyingHost(norm);
        param->endChangeGesture();
    }
}

void Roots96AudioProcessorEditor::setChoiceIndex(const char* paramId, int index) {
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
            audioProcessor.apvts.getParameter(paramId))) {
        const int clamped = juce::jlimit(0, choice->choices.size() - 1, index);
        const float norm = choice->convertTo0to1(static_cast<float>(clamped));
        choice->beginChangeGesture();
        choice->setValueNotifyingHost(norm);
        choice->endChangeGesture();
    }
}

void Roots96AudioProcessorEditor::applyPresetByIndex(int presetIndex) {
    const auto& factory = getFactoryPresets();
    const int factoryCount = static_cast<int>(factory.size());
    if (presetIndex < 0)
        return;

    auto applyValues = [&](int channelIdx, int boostEnIdx, int boostCharIdx, int atkStepIdx,
                           int wahEnIdx, int octEnIdx, int psEnIdx, int thallEnIdx, int boostFuzzIdx,
                           float inputTrim, float preampGain, float headroom, float grind,
                           float thump, float bite, float clank, float midRoar, float tight,
                           float ampSag, float air, float output,
                           float bass, float mid, float treble, float presence, float lowMidCut,
                           float gateThr, float gateRel,
                           float boostDrv, float boostLvl, float boostTone,
                           float wahSens, float wahPeak, float wahMix,
                           float psSens, float psDepth) {
        const int resolvedThall = (channelIdx == 2) ? 1 : thallEnIdx;
        const int resolvedFuzz  = (boostCharIdx == 4) ? 1 : boostFuzzIdx;

        setChoiceIndex("channel", channelIdx);
        setChoiceIndex("boost_en", boostEnIdx);
        setChoiceIndex("boost_char", boostCharIdx);
        setChoiceIndex("atk_step", atkStepIdx);
        setChoiceIndex("wah_en", wahEnIdx);
        setChoiceIndex("oct_en", octEnIdx);
        setChoiceIndex("ps_en", psEnIdx);
        setChoiceIndex("thall_en", resolvedThall);
        setChoiceIndex("boost_fuzz", resolvedFuzz);

        setParamValue("input_trim", inputTrim);
        setParamValue("preamp_gain", preampGain);
        setParamValue("headroom", headroom);
        setParamValue("grind", grind);
        setParamValue("thump", thump);
        setParamValue("bite", bite);
        setParamValue("clank", clank);
        setParamValue("mid_roar", midRoar);
        setParamValue("tight", tight);
        setParamValue("amp_sag", ampSag);
        setParamValue("air", air);
        setParamValue("output", output);

        setParamValue("bass", bass);
        setParamValue("mid", mid);
        setParamValue("treble", treble);
        setParamValue("presence", presence);
        setParamValue("low_mid_cut", lowMidCut);
        setParamValue("gate_thr", gateThr);
        setParamValue("gate_rel", gateRel);

        setParamValue("boost_drv", boostDrv);
        setParamValue("boost_lvl", boostLvl);
        setParamValue("boost_tone", boostTone);
        setParamValue("wah_sens", wahSens);
        setParamValue("wah_peak", wahPeak);
        setParamValue("wah_mix", wahMix);
        setParamValue("ps_sens", psSens);
        setParamValue("ps_depth", psDepth);
    };

    if (presetIndex < factoryCount) {
        const auto& pr = factory[static_cast<size_t>(presetIndex)];
        applyValues(pr.channelIdx, pr.boostEnIdx, pr.boostCharIdx, pr.atkStepIdx,
                    pr.wahEnIdx, pr.octEnIdx, pr.psEnIdx, pr.thallEnIdx, pr.boostFuzzIdx,
                    pr.inputTrim, pr.preampGain, pr.headroom, pr.grind,
                    pr.thump, pr.bite, pr.clank, pr.midRoar, pr.tight,
                    pr.ampSag, pr.air, pr.output,
                    pr.bass, pr.mid, pr.treble, pr.presence, pr.lowMidCut,
                    pr.gateThr, pr.gateRel,
                    pr.boostDrv, pr.boostLvl, pr.boostTone,
                    pr.wahSens, pr.wahPeak, pr.wahMix,
                    pr.psSens, pr.psDepth);
    } else {
        const size_t userIdx = static_cast<size_t>(presetIndex - factoryCount);
        if (userIdx >= userPresets.size())
            return;
        const auto& pr = userPresets[userIdx];
        applyValues(pr.channelIdx, pr.boostEnIdx, pr.boostCharIdx, pr.atkStepIdx,
                    pr.wahEnIdx, pr.octEnIdx, pr.psEnIdx, pr.thallEnIdx, pr.boostFuzzIdx,
                    pr.inputTrim, pr.preampGain, pr.headroom, pr.grind,
                    pr.thump, pr.bite, pr.clank, pr.midRoar, pr.tight,
                    pr.ampSag, pr.air, pr.output,
                    pr.bass, pr.mid, pr.treble, pr.presence, pr.lowMidCut,
                    pr.gateThr, pr.gateRel,
                    pr.boostDrv, pr.boostLvl, pr.boostTone,
                    pr.wahSens, pr.wahPeak, pr.wahMix,
                    pr.psSens, pr.psDepth);
    }

    // Extended factory presets: FX and CHAOS are stored as parameter states.
    // Indices 0-4 are the original factory presets and deliberately keep all added FX off.
    auto applyExtended = [this](int idx) {
        // Clear all added effect enables first so presets never inherit stale FX states.
        setChoiceIndex("prefx_phaser_en", 0);
        setChoiceIndex("prefx_flanger_en", 0);
        setChoiceIndex("postfx_rev_en", 0);
        setChoiceIndex("postfx_shimmer_en", 0);
        setChoiceIndex("postfx_dly_en", 0);
        setChoiceIndex("chaos_en", 0);
        setChoiceIndex("chaos_oct", 0);
        setParamValue("chaos_panic", 0.0f);
        setParamValue("chaos_amount", 0.0f);
        setParamValue("chaos_speed", 2.5f);
        setParamValue("chaos_rise", 1.0f);
        setParamValue("chaos_mix", 100.0f);
        setParamValue("chaos_out", 0.0f);

        auto fx = [this](int phEn, float phRate, float phFb, float phMix,
                         int flEn, float flRate, float flFb, float flMix,
                         int revEn, float revMix, int shimEn, float shimMix,
                         int dlyEn, float dlyTime, float dlyFb, float dlyAnalog, float dlyMix) {
            setChoiceIndex("prefx_phaser_en", phEn);
            setParamValue("prefx_phaser_rate", phRate);
            setParamValue("prefx_phaser_fb", phFb);
            setParamValue("prefx_phaser_mix", phMix);
            setChoiceIndex("prefx_flanger_en", flEn);
            setParamValue("prefx_flanger_rate", flRate);
            setParamValue("prefx_flanger_fb", flFb);
            setParamValue("prefx_flanger_mix", flMix);
            setChoiceIndex("postfx_rev_en", revEn);
            setParamValue("postfx_rev_mix", revMix);
            setChoiceIndex("postfx_shimmer_en", shimEn);
            setParamValue("postfx_shimmer_mix", shimMix);
            setChoiceIndex("postfx_dly_en", dlyEn);
            setParamValue("postfx_dly_time", dlyTime);
            setParamValue("postfx_dly_fb", dlyFb);
            setParamValue("postfx_dly_analog", dlyAnalog);
            setParamValue("postfx_dly_mix", dlyMix);
        };

        switch (idx) {
            case 5: // Korn - Blind rhythm: extra top-end without thinning the low-mid punch.
                fx(0, 2.2f, 5.5f, 5.0f, 0, 1.8f, 5.0f, 4.5f, 0, 1.5f, 0, 1.0f, 0, 380.0f, 4.2f, 5.0f, 2.0f);
                break;
            case 6: // Korn lead: controlled stereo space, long but clear repeats.
                fx(0, 2.2f, 5.5f, 5.0f, 0, 1.8f, 5.0f, 4.5f, 1, 2.0f, 0, 1.0f, 1, 460.0f, 4.0f, 3.0f, 2.8f);
                break;
            case 7: // Limp Bizkit - Break Stuff: dry, punchy groove.
                fx(0, 2.2f, 5.5f, 5.0f, 0, 1.8f, 5.0f, 4.5f, 0, 1.0f, 0, 1.0f, 0, 340.0f, 3.5f, 5.0f, 1.8f);
                break;
            case 8: // Limp Bizkit - dirtier/fuzzier variation.
                fx(0, 2.2f, 5.5f, 5.0f, 0, 1.8f, 5.0f, 4.5f, 0, 1.0f, 0, 1.0f, 0, 360.0f, 4.0f, 6.0f, 2.0f);
                break;
            case 9: // Deftones - My Own Summer: thick and mostly dry, tiny room.
                fx(0, 2.0f, 4.0f, 3.0f, 0, 1.4f, 4.0f, 3.0f, 1, 1.2f, 0, 1.0f, 0, 420.0f, 3.5f, 4.0f, 1.5f);
                break;
            case 10: // Deftones - more open/atmospheric companion.
                fx(1, 0.8f, 3.2f, 2.2f, 0, 1.4f, 4.0f, 3.0f, 1, 2.2f, 0, 1.0f, 1, 560.0f, 3.0f, 2.5f, 2.0f);
                break;
            case 11: // Experimental lead: wide shimmer cloud + dotted-feel delay.
                fx(1, 3.4f, 6.0f, 4.8f, 0, 1.8f, 4.5f, 3.0f, 1, 4.6f, 1, 6.8f, 1, 620.0f, 5.0f, 2.0f, 4.2f);
                setChoiceIndex("chaos_en", 1); setParamValue("chaos_amount", 1.4f);
                setParamValue("chaos_speed", 2.2f); setParamValue("chaos_rise", 2.8f);
                setChoiceIndex("chaos_oct", 1); setParamValue("chaos_mix", 28.0f); setParamValue("chaos_out", -1.0f);
                break;
            case 12: // Experimental lead: metallic flanger + analog delay.
                fx(0, 2.2f, 5.5f, 5.0f, 1, 0.65f, 7.2f, 6.8f, 1, 3.0f, 0, 1.0f, 1, 390.0f, 6.0f, 8.0f, 3.4f);
                setChoiceIndex("chaos_en", 1); setParamValue("chaos_amount", 2.8f);
                setParamValue("chaos_speed", 6.4f); setParamValue("chaos_rise", 1.2f);
                setChoiceIndex("chaos_oct", 0); setParamValue("chaos_mix", 18.0f); setParamValue("chaos_out", -1.5f);
                break;
            case 13: // Experimental lead: feedback/noise-like chaos with shimmer tail.
                fx(1, 5.8f, 8.0f, 6.8f, 1, 0.35f, 8.0f, 7.4f, 1, 4.0f, 1, 5.8f, 1, 740.0f, 7.2f, 7.0f, 4.6f);
                setChoiceIndex("chaos_en", 1); setParamValue("chaos_panic", 1.8f);
                setParamValue("chaos_amount", 6.4f); setParamValue("chaos_speed", 7.0f);
                setParamValue("chaos_rise", 4.0f); setChoiceIndex("chaos_oct", 2);
                setParamValue("chaos_mix", 38.0f); setParamValue("chaos_out", -2.0f);
                break;
            case 14: // Classic metal lead: focused boost, delay and room only.
                fx(0, 2.2f, 5.5f, 5.0f, 0, 1.8f, 5.0f, 4.5f, 1, 1.8f, 0, 1.0f, 1, 430.0f, 3.8f, 3.0f, 2.5f);
                break;
            default:
                break;
        }
    };
    if (presetIndex >= 5 && presetIndex <= 14)
        applyExtended(presetIndex);
    else if (presetIndex >= 0)
        applyExtended(-1); // Clear FX for legacy factory and user presets that do not store FX.

    repaint();
}

void Roots96AudioProcessorEditor::openSavePresetDialog() {
    savePresetDialog = std::make_unique<juce::AlertWindow>(
        u8("Сохранить пресет"),
        u8("Введите название пользовательского пресета:"),
        juce::MessageBoxIconType::NoIcon);

    savePresetDialog->addTextEditor("name", u8("My Tone"), u8("Название:"));
    savePresetDialog->addButton(u8("Сохранить"), 1, juce::KeyPress(juce::KeyPress::returnKey));
    savePresetDialog->addButton(u8("Отмена"), 0, juce::KeyPress(juce::KeyPress::escapeKey));

    juce::Component::SafePointer<Roots96AudioProcessorEditor> safeThis(this);
    savePresetDialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safeThis](int result) {
            if (safeThis == nullptr || safeThis->savePresetDialog == nullptr)
                return;

            if (result == 1) {
                juce::String name = safeThis->savePresetDialog->getTextEditorContents("name").trim();
                if (name.isEmpty())
                    name = u8("My Tone");

                UserPreset pr;
                pr.name         = name;
                pr.channelIdx   = safeThis->getChoiceIndex("channel", 0);
                pr.boostEnIdx   = safeThis->getChoiceIndex("boost_en", 1);
                pr.boostCharIdx = safeThis->getChoiceIndex("boost_char", 3);
                pr.atkStepIdx   = safeThis->getChoiceIndex("atk_step", 2);
                pr.wahEnIdx     = safeThis->getChoiceIndex("wah_en", 0);
                pr.octEnIdx     = safeThis->getChoiceIndex("oct_en", 0);
                pr.psEnIdx      = safeThis->getChoiceIndex("ps_en", 0);
                pr.thallEnIdx   = (pr.channelIdx == 2) ? 1 : safeThis->getChoiceIndex("thall_en", 0);
                pr.boostFuzzIdx = (pr.boostCharIdx == 4) ? 1 : safeThis->getChoiceIndex("boost_fuzz", 0);

                pr.inputTrim    = safeThis->getParamPlainValue("input_trim", 5.0f);
                pr.preampGain   = safeThis->getParamPlainValue("preamp_gain", 6.5f);
                pr.headroom     = safeThis->getParamPlainValue("headroom", 4.5f);
                pr.grind        = safeThis->getParamPlainValue("grind", 6.5f);
                pr.thump        = safeThis->getParamPlainValue("thump", 6.0f);
                pr.bite         = safeThis->getParamPlainValue("bite", 5.5f);
                pr.clank        = safeThis->getParamPlainValue("clank", 5.0f);
                pr.midRoar      = safeThis->getParamPlainValue("mid_roar", 4.5f);
                pr.tight        = safeThis->getParamPlainValue("tight", 5.5f);
                pr.ampSag       = safeThis->getParamPlainValue("amp_sag", 4.5f);
                pr.air          = safeThis->getParamPlainValue("air", 4.5f);
                pr.output       = safeThis->getParamPlainValue("output", 5.5f);

                pr.bass         = safeThis->getParamPlainValue("bass", 6.0f);
                pr.mid          = safeThis->getParamPlainValue("mid", 4.0f);
                pr.treble       = safeThis->getParamPlainValue("treble", 6.0f);
                pr.presence     = safeThis->getParamPlainValue("presence", 6.0f);
                pr.lowMidCut    = safeThis->getParamPlainValue("low_mid_cut", 5.5f);
                pr.gateThr      = safeThis->getParamPlainValue("gate_thr", 3.5f);
                pr.gateRel      = safeThis->getParamPlainValue("gate_rel", 2.5f);

                pr.boostDrv     = safeThis->getParamPlainValue("boost_drv", 4.0f);
                pr.boostLvl     = safeThis->getParamPlainValue("boost_lvl", 4.5f);
                pr.boostTone    = safeThis->getParamPlainValue("boost_tone", 10.0f);
                pr.wahSens      = safeThis->getParamPlainValue("wah_sens", 6.5f);
                pr.wahPeak      = safeThis->getParamPlainValue("wah_peak", 7.0f);
                pr.wahMix       = safeThis->getParamPlainValue("wah_mix", 8.0f);
                pr.psSens       = safeThis->getParamPlainValue("ps_sens", 7.0f);
                pr.psDepth      = safeThis->getParamPlainValue("ps_depth", 6.5f);

                size_t savedIdx = safeThis->userPresets.size();
                bool replaced = false;
                for (size_t i = 0; i < safeThis->userPresets.size(); ++i) {
                    if (safeThis->userPresets[i].name.equalsIgnoreCase(name)) {
                        safeThis->userPresets[i] = pr;
                        savedIdx = i;
                        replaced = true;
                        break;
                    }
                }
                if (!replaced)
                    safeThis->userPresets.push_back(std::move(pr));

                safeThis->saveUserPresets();
                const int newId = static_cast<int>(getFactoryPresets().size() + savedIdx + 1);
                safeThis->refreshPresetBox(newId);
            }

            safeThis->savePresetDialog.reset();
        }), true);
}

void Roots96AudioProcessorEditor::deleteSelectedUserPreset() {
    const int idx = presetBox.getSelectedId() - 1;
    const int factoryCount = static_cast<int>(getFactoryPresets().size());
    const int userIdx = idx - factoryCount;
    if (userIdx < 0 || userIdx >= static_cast<int>(userPresets.size()))
        return;

    userPresets.erase(userPresets.begin() + userIdx);
    saveUserPresets();
    refreshPresetBox(1);
}

void Roots96AudioProcessorEditor::applyChaosPreset(int idx) {
    const auto& list = getChaosPresets();
    const int count = static_cast<int>(list.size());
    if (count <= 0)
        return;

    chaosPresetIndex = ((idx % count) + count) % count;
    const auto& pr = list[static_cast<size_t>(chaosPresetIndex)];

    setParamValue("chaos_panic", pr.panic);
    setParamValue("chaos_amount", pr.chaos);
    setParamValue("chaos_speed", pr.speed);
    setParamValue("chaos_rise", pr.rise);
    setChoiceIndex("chaos_oct", pr.octave);
    setParamValue("chaos_mix", pr.dryWet);
    setParamValue("chaos_out", pr.outputDb);
    setChoiceIndex("chaos_en", pr.enabled ? 1 : 0);

    for (auto& k : chaosKnobs) {
        if (!k.slider || audioProcessor.apvts.getParameter(k.paramId) != nullptr)
            continue;
        const juce::String pid(k.paramId);
        if (pid == "chaos_panic")  k.slider->setValue(pr.panic, juce::sendNotificationSync);
        if (pid == "chaos_amount") k.slider->setValue(pr.chaos, juce::sendNotificationSync);
        if (pid == "chaos_speed")  k.slider->setValue(pr.speed, juce::sendNotificationSync);
        if (pid == "chaos_rise")   k.slider->setValue(pr.rise, juce::sendNotificationSync);
        if (pid == "chaos_mix")    k.slider->setValue(pr.dryWet, juce::sendNotificationSync);
        if (pid == "chaos_out")    k.slider->setValue(pr.outputDb, juce::sendNotificationSync);
    }

    repaint();
}

void Roots96AudioProcessorEditor::updateTunerFromAudio() {
    const int n = static_cast<int>(tunerScratch.size());
    audioProcessor.copyTunerSamples(tunerScratch.data(), n);
    const float hz = detectPitchYin(tunerScratch.data(), n, audioProcessor.getSampleRateForUi());

    if (hz <= 0.0f) {
        detectedHz *= 0.85f;
        if (detectedHz < 1.0f) {
            detectedHz = 0.0f;
            detectedNote = "--";
        }
        return;
    }

    detectedHz = detectedHz > 0.0f ? (detectedHz * 0.65f + hz * 0.35f) : hz;
    const float refHz = tunerRefIdx == 0 ? 432.0f : (tunerRefIdx == 2 ? 442.0f : 440.0f);
    const float midiExact = 69.0f + 12.0f * std::log2(detectedHz / refHz);
    const int midiNearest = juce::roundToInt(midiExact);
    const float cents = juce::jlimit(-50.0f, 50.0f, (midiExact - static_cast<float>(midiNearest)) * 100.0f);
    smoothedCents = smoothedCents * 0.6f + cents * 0.4f;

    static const char* kNotes[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int noteIdx = ((midiNearest % 12) + 12) % 12;
    const int octave = (midiNearest / 12) - 1;
    detectedNote = juce::String(kNotes[noteIdx]) + juce::String(octave);
}

void Roots96AudioProcessorEditor::timerCallback() {
    const int chIdx = getChoiceIndex("channel", 0);
    const juce::String chName = [&]() -> juce::String {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->choices[juce::jlimit(0, p->choices.size() - 1, chIdx)];
        }
        return "JUNGLE";
    }();
    const bool thallMode = (chIdx == 2) || chName.toUpperCase().contains("THALL")
                           || (getChoiceIndex("thall_en", 0) > 0);

    auto* powerRawTimer = audioProcessor.apvts.getRawParameterValue("power");
    const bool pwr = powerRawTimer != nullptr
                         ? (powerRawTimer->load() >= 0.5f)
                         : ((!toggles.empty() && toggles[0].button) ? toggles[0].button->getToggleState() : true);

    bool needsRepaint = false;
    if (chIdx != lastChannelIndex || pwr != lastPowerState) {
        lastChannelIndex = chIdx;
        lastPowerState = pwr;
        const juce::Colour channelAccent = !pwr
            ? juce::Colour(0xff6b707a)
            : (thallMode ? juce::Colour(0xff4cc3ff) : getChannelColour(chIdx, chName));
        if (spriteLookAndFeel)
            spriteLookAndFeel->setAccentColour(channelAccent);
        needsRepaint = true;
    }

    const float irTarget = irDrawerOpen ? 1.0f : 0.0f;
    const float chaosTarget = chaosDrawerOpen ? 1.0f : 0.0f;
    const float fxTarget = fxDrawerOpen ? 1.0f : 0.0f;
    bool drawerChanged = false;

    if (std::abs(irDrawerProgress - irTarget) > 0.002f) {
        irDrawerProgress += (irTarget - irDrawerProgress) * 0.28f;
        drawerChanged = true;
    } else if (irDrawerProgress != irTarget) {
        irDrawerProgress = irTarget;
        drawerChanged = true;
    }

    if (std::abs(chaosDrawerProgress - chaosTarget) > 0.002f) {
        chaosDrawerProgress += (chaosTarget - chaosDrawerProgress) * 0.28f;
        drawerChanged = true;
    } else if (chaosDrawerProgress != chaosTarget) {
        chaosDrawerProgress = chaosTarget;
        drawerChanged = true;
    }

    if (std::abs(fxDrawerProgress - fxTarget) > 0.002f) {
        fxDrawerProgress += (fxTarget - fxDrawerProgress) * 0.28f;
        drawerChanged = true;
    } else if (fxDrawerProgress != fxTarget) {
        fxDrawerProgress = fxTarget;
        drawerChanged = true;
    }

    if (drawerChanged) {
        layoutDrawers();
        needsRepaint = true;
    }

    if (chaosDrawerOpen && chaosDrawerTab == 1) {
        updateTunerFromAudio();
        needsRepaint = true;
    }

    if (needsRepaint)
        repaint();
}

bool Roots96AudioProcessorEditor::isRageChannel(int channelIndex, const juce::String& channelName) const {
    const auto upper = channelName.toUpperCase();
    if (upper.contains("THALL"))
        return false;
    if (upper.contains("RAGE"))
        return true;
    if (upper.contains("JUNGLE"))
        return false;
    return channelIndex == 1;
}

juce::Colour Roots96AudioProcessorEditor::getChannelColour(int channelIndex,
                                                           const juce::String& channelName) const {
    if (channelName.toUpperCase().contains("THALL") || channelIndex == 2)
        return juce::Colour(0xff4cc3ff);
    return isRageChannel(channelIndex, channelName)
               ? juce::Colour(0xffe05a47)
               : juce::Colour(0xffe0b84c);
}

void Roots96AudioProcessorEditor::loadSprites() {
    backgroundSprite   = loadFirstValidImage({ "roots96_panel_bg_png", "roots96_panel_bg" });
    plateBgSprite      = loadFirstValidImage({ "roots96_plate_bg_png", "roots96_plate_bg" });
    plateDarkBgSprite  = loadFirstValidImage({ "roots96_plate_dark_bg_png", "roots96_plate_dark_bg" });
    logoSprite         = loadFirstValidImage({ "logo_strip_png", "roots96_logo_strip_png" });
    logoBezelSprite    = loadFirstValidImage({ "roots96_logo_bezel_strip_png" });
    dividerStripSprite = loadFirstValidImage({ "roots96_divider_strip_png" });
    screwStripSprite   = loadFirstValidImage({ "roots96_screw_strip_png" });
    ledStripSprite     = loadFirstValidImage({ "roots96_led_strip_png" });
    badgeStripSprite   = loadFirstValidImage({ "badge_strip_png", "roots96_badge_strip_png" });
    atkFrameSprite     = loadFirstValidImage({ "roots96_atk_frame_png" });
    boostFrameSprite   = loadFirstValidImage({ "roots96_boost_frame_png" });
    meterFrameSprite   = loadFirstValidImage({ "roots96_meter_frame_strip_png" });
    statusFrameSprite  = loadFirstValidImage({ "roots96_status_frame_png" });
    glowStripSprite    = loadFirstValidImage({ "roots96_glow_strip_png" });

    knobSprite   = loadFirstValidImage({ "roots96_knob_strip_png", "knob_strip_png" });
    toggleSprite = loadFirstValidImage({ "roots96_btn_md_strip_png", "btn_md_strip_png" });

    if (knobSprite.isValid() || toggleSprite.isValid()) {
        spriteLookAndFeel = std::make_unique<SpriteLookAndFeel>(knobSprite, toggleSprite);
        spriteLookAndFeel->setAccentColour(juce::Colour(0xffe0b84c));

        if (knobSprite.isValid()) {
            for (auto& k : knobs)
                if (k.slider) k.slider->setLookAndFeel(spriteLookAndFeel.get());
            for (auto& k : irKnobs)
                if (k.slider) k.slider->setLookAndFeel(spriteLookAndFeel.get());
            for (auto& k : fxKnobs)
                if (k.slider) k.slider->setLookAndFeel(spriteLookAndFeel.get());
            for (auto& k : chaosKnobs)
                if (k.slider) k.slider->setLookAndFeel(spriteLookAndFeel.get());
        }
    }
}

void Roots96AudioProcessorEditor::addToggle(const char* paramId, const char* label) {
    ToggleSlot slot;
    slot.paramId = paramId;
    slot.label = label;

    slot.button = std::make_unique<juce::ToggleButton>(label);
    addChildComponent(*slot.button);
    slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.apvts, paramId, *slot.button);

    toggles.push_back(std::move(slot));
}

void Roots96AudioProcessorEditor::buildControls() {
    auto addKnob = [&](const char* paramId, const char* label) {
        KnobSlot slot;
        slot.paramId = paramId;
        slot.label = label;

        slot.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                       juce::Slider::TextBoxBelow);
        slot.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 15);
        slot.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        slot.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        slot.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        slot.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        slot.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        addAndMakeVisible(*slot.slider);
        slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.apvts, paramId, *slot.slider);

        knobs.push_back(std::move(slot));
    };

    auto addChoice = [&](const char* paramId, const char* label) {
        ChoiceSlot slot;
        slot.paramId = paramId;
        slot.label = label;

        slot.combo = std::make_unique<juce::ComboBox>();
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter(paramId))) {
            slot.combo->addItemList(param->choices, 1);
        }
        addChildComponent(*slot.combo);
        slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.apvts, paramId, *slot.combo);

        choices.push_back(std::move(slot));
    };

    addToggle("power", "PWR");

    addKnob("input_trim", "TRIM");
    addKnob("preamp_gain", "GAIN");
    addKnob("headroom", "HEADROOM");
    addKnob("grind", "GRIND");
    addKnob("thump", "THUMP");
    addKnob("bite", "BITE");
    addKnob("clank", "CLANK");
    addKnob("mid_roar", "ROAR");
    addKnob("tight", "TIGHT");
    addKnob("amp_sag", "SAG");
    addKnob("air", "AIR");
    addKnob("output", "OUT");

    addKnob("bass", "BASS");
    addKnob("mid", "MID");
    addKnob("treble", "TREB");
    addKnob("presence", "PRES");
    addKnob("low_mid_cut", "LOW MID");
    addKnob("gate_thr", "GATE THR");
    addKnob("gate_rel", "GATE REL");

    addKnob("boost_drv", "DRV");
    addKnob("boost_lvl", "LVL");
    addKnob("boost_tone", "TONE");
    addKnob("wah_sens", "SENS");
    addKnob("wah_peak", "PEAK");
    addKnob("wah_mix", "MIX");
    addKnob("ps_sens", "PS SENS");
    addKnob("ps_depth", "PS DEPTH");

    addChoice("channel", "CHAN");
    addChoice("boost_en", "BOOST");
    addChoice("boost_char", "CHAR");
    addChoice("atk_step", "ATK");
    addChoice("wah_en", "WAH");
    addChoice("oct_en", "OCT");
    addChoice("ps_en", "PITCH");
}

void Roots96AudioProcessorEditor::buildIrDrawerControls() {
    const struct { const char* paramId; const char* label; } defs[] {
        { "ir_mix", "MIX" },
        { "ir_trim", "TRIM" },
        { "ir_hpf",  "HPF" },
        { "ir_lpf",  "LPF" }
    };

    for (const auto& d : defs) {
        IrKnob k;
        k.paramId = d.paramId;
        k.label = d.label;

        k.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                  juce::Slider::TextBoxBelow);
        k.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 16);
        k.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        k.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        k.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        k.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        k.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        addChildComponent(*k.slider);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.apvts, d.paramId, *k.slider);

        irKnobs.push_back(std::move(k));
    }
}

void Roots96AudioProcessorEditor::buildFxDrawerControls() {
    const struct { const char* paramId; const char* label; } defs[] {
        { "prefx_phaser_rate", "PHASER RATE" },
        { "prefx_phaser_fb", "PHASER RES" },
        { "prefx_phaser_mix", "PHASER MIX" },
        { "prefx_flanger_rate", "FLANGER RATE" },
        { "prefx_flanger_fb", "FLANGER FB" },
        { "prefx_flanger_mix", "FLANGER MIX" },
        { "postfx_rev_mix", "ROOM MIX" },
        { "postfx_shimmer_mix", "SHIMMER MIX" },
        { "postfx_dly_time", "DELAY TIME" },
        { "postfx_dly_fb", "DELAY FB" },
        { "postfx_dly_analog", "ANALOG" },
        { "postfx_dly_mix", "DELAY MIX" }
    };

    for (const auto& d : defs) {
        FxKnob k;
        k.paramId = d.paramId;
        k.label = d.label;
        k.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                  juce::Slider::TextBoxBelow);
        k.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 16);
        k.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        k.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        k.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        k.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        k.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addChildComponent(*k.slider);
        if (audioProcessor.apvts.getParameter(d.paramId) != nullptr)
            k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, d.paramId, *k.slider);
        fxKnobs.push_back(std::move(k));
    }
}

void Roots96AudioProcessorEditor::buildChaosDrawerControls() {
    const struct {
        const char* paramId;
        const char* label;
        float minVal;
        float maxVal;
        float defaultVal;
    } defs[] {
        { "chaos_panic",  "PANIC",   0.0f,  10.0f,   0.0f },
        { "chaos_amount", "CHAOS",   0.0f,  10.0f,   0.0f },
        { "chaos_speed",  "SPEED",   0.0f,  10.0f,   2.5f },
        { "chaos_rise",   "RISE",    0.0f,  10.0f,   1.0f },
        { "chaos_mix",    "DRY/WET", 0.0f, 100.0f, 100.0f },
        { "chaos_out",    "OUTPUT", -12.0f,  12.0f,   0.0f }
    };

    for (const auto& d : defs) {
        ChaosKnob k;
        k.paramId = d.paramId;
        k.label = d.label;
        k.minVal = d.minVal;
        k.maxVal = d.maxVal;
        k.defaultVal = d.defaultVal;

        k.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                  juce::Slider::TextBoxBelow);
        k.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
        k.slider->setRange(k.minVal, k.maxVal, 0.01);
        k.slider->setValue(k.defaultVal, juce::dontSendNotification);
        k.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        k.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        k.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        k.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        k.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        addChildComponent(*k.slider);
        if (audioProcessor.apvts.getParameter(k.paramId) != nullptr) {
            k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, k.paramId, *k.slider);
        }

        chaosKnobs.push_back(std::move(k));
    }
}

void Roots96AudioProcessorEditor::configureTooltips() {
    auto tipForParam = [](const juce::String& id, const juce::String& fallback) -> juce::String {
        if (id == "power")       return u8("Питание / байпас");
        if (id == "channel")     return u8("Канал: Jungle / Rage / Thall");
        if (id == "input_trim")  return u8("Входной уровень");
        if (id == "preamp_gain") return u8("Гейн преампа");
        if (id == "output")      return u8("Выходной уровень");
        return fallback;
    };

    for (auto& k : knobs) {
        if (k.slider) {
            const auto range = k.slider->getRange();
            k.slider->setTooltip(k.label + ": " + tipForParam(k.paramId, k.label)
                                 + " (" + juce::String(range.getStart(), 1) + ".."
                                 + juce::String(range.getEnd(), 1) + ")");
        }
    }
}

void Roots96AudioProcessorEditor::openIrFileDialog() {
    irFileChooser = std::make_unique<juce::FileChooser>(
        u8("Выбрать импульс кабинета (.wav)"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.wav");

    const auto chooserFlags = juce::FileBrowserComponent::openMode
                            | juce::FileBrowserComponent::canSelectFiles;
    irFileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& fc) {
        const auto result = fc.getResult();
        if (result.existsAsFile()) {
            audioProcessor.loadImpulseResponse(result);
            repaint();
        }
    });
}

bool Roots96AudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files) {
    for (const auto& path : files)
        if (path.toLowerCase().endsWith(".wav"))
            return true;
    return false;
}

void Roots96AudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int) {
    for (const auto& path : files) {
        const juce::File f(path);
        if (f.existsAsFile() && f.hasFileExtension(".wav")) {
            audioProcessor.loadImpulseResponse(f);
            irDrawerOpen = true;
            chaosDrawerOpen = false;
            fxDrawerOpen = false;
            layoutDrawers();
            repaint();
            break;
        }
    }
}

bool Roots96AudioProcessorEditor::handleDrawersMouseDown(const juce::MouseEvent& event) {
    const auto pos = event.getPosition();

    if (chaosButtonRect.contains(pos)) {
        chaosDrawerOpen = !chaosDrawerOpen;
        if (chaosDrawerOpen) { irDrawerOpen = false; fxDrawerOpen = false; }
        layoutDrawers();
        repaint();
        return true;
    }

    if (fxButtonRect.contains(pos)) {
        fxDrawerOpen = !fxDrawerOpen;
        if (fxDrawerOpen) { irDrawerOpen = false; chaosDrawerOpen = false; }
        layoutDrawers();
        repaint();
        return true;
    }

    if (irButtonRect.contains(pos)) {
        irDrawerOpen = !irDrawerOpen;
        if (irDrawerOpen) { chaosDrawerOpen = false; fxDrawerOpen = false; }
        layoutDrawers();
        repaint();
        return true;
    }

    if (chaosDrawerProgress > 0.05f) {
        if (chaosDrawerRect.contains(pos)) {
            if (chaosCloseRect.contains(pos)) {
                chaosDrawerOpen = false;
                layoutDrawers();
                repaint();
                return true;
            }
            if (chaosTabChaosRect.contains(pos)) {
                chaosDrawerTab = 0;
                layoutDrawers();
                repaint();
                return true;
            }
            if (chaosTabTunerRect.contains(pos)) {
                chaosDrawerTab = 1;
                layoutDrawers();
                updateTunerFromAudio();
                repaint();
                return true;
            }

            if (chaosDrawerTab == 0) {
                if (chaosEnableRect.contains(pos)) {
                    if (chaosMomentaryMode) {
                        chaosMomPwrActive = true;
                        setChoiceIndex("chaos_en", 1);
                    } else {
                        const int next = getChoiceIndex("chaos_en", 0) > 0 ? 0 : 1;
                        setChoiceIndex("chaos_en", next);
                    }
                    repaint();
                    return true;
                }
                if (chaosModeRect.contains(pos)) {
                    chaosMomentaryMode = !chaosMomentaryMode;
                    chaosMomOctActive = false;
                    chaosMomPwrActive = false;
                    repaint();
                    return true;
                }
                if (chaosPresetRect.contains(pos)) {
                    applyChaosPreset(chaosPresetIndex + 1);
                    return true;
                }
                for (int i = 0; i < 3; ++i) {
                    if (chaosOctRects[static_cast<size_t>(i)].contains(pos)) {
                        if (chaosMomentaryMode) {
                            chaosMomOctActive = true;
                            setChoiceIndex("chaos_oct", i == 0 ? 1 : i);
                        } else {
                            setChoiceIndex("chaos_oct", i);
                        }
                        repaint();
                        return true;
                    }
                }
            } else {
                for (int i = 0; i < 3; ++i) {
                    if (tunerRefRects[static_cast<size_t>(i)].contains(pos)) {
                        tunerRefIdx = i;
                        repaint();
                        return true;
                    }
                }
            }
            return true;
        }
        chaosDrawerOpen = false;
        layoutDrawers();
        repaint();
        return true;
    }

    if (irDrawerProgress > 0.05f) {
        if (!irDrawerRect.contains(pos)) {
            irDrawerOpen = false;
            layoutDrawers();
            repaint();
            return true;
        }
        if (irCloseRect.contains(pos)) {
            irDrawerOpen = false;
            layoutDrawers();
            repaint();
            return true;
        }
        if (irLoadRect.contains(pos)) {
            openIrFileDialog();
            return true;
        }
        if (irClearRect.contains(pos)) {
            audioProcessor.clearImpulseResponse();
            repaint();
            return true;
        }
        if (irEnableRect.contains(pos)) {
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                    audioProcessor.apvts.getParameter("ir_en"))) {
                const int next = p->getIndex() == 0 ? 1 : 0;
                setChoiceIndex("ir_en", next);
                repaint();
            }
            return true;
        }
        return true;
    }

    if (fxDrawerProgress > 0.05f) {
        if (!fxDrawerRect.contains(pos) || fxCloseRect.contains(pos)) {
            fxDrawerOpen = false;
            layoutDrawers();
            repaint();
            return true;
        }
        const char* enableIds[5] { "prefx_phaser_en", "prefx_flanger_en", "postfx_rev_en", "postfx_shimmer_en", "postfx_dly_en" };
        for (size_t i = 0; i < fxEnableRects.size(); ++i) {
            if (fxEnableRects[i].contains(pos)) {
                setChoiceIndex(enableIds[i], getChoiceIndex(enableIds[i], 0) > 0 ? 0 : 1);
                repaint();
                return true;
            }
        }
        return true;
    }

    return false;
}

void Roots96AudioProcessorEditor::mouseDown(const juce::MouseEvent& event) {
    if (handleDrawersMouseDown(event))
        return;

    const auto pos = event.getPosition();

    if (!toggles.empty() && toggles[0].button != nullptr && toggles[0].bounds.contains(pos)) {
        auto* btn = toggles[0].button.get();
        btn->setToggleState(!btn->getToggleState(), juce::sendNotificationSync);
        repaint();
        return;
    }

    for (size_t cIdx = 0; cIdx < choices.size(); ++cIdx) {
        auto& slot = choices[cIdx];
        if (slot.combo == nullptr || !slot.bounds.contains(pos))
            continue;

        const int numItems = slot.combo->getNumItems();
        if (numItems <= 0)
            return;

        const juce::String paramId = slot.paramId;
        if (event.mods.isPopupMenu()) {
            juce::PopupMenu menu;
            for (int i = 0; i < numItems; ++i) {
                const int itemId = i + 1;
                menu.addItem(itemId, slot.combo->getItemText(i), true,
                             slot.combo->getSelectedItemIndex() == i);
            }

            const auto targetBounds = slot.bounds;
            juce::Component::SafePointer<Roots96AudioProcessorEditor> safeThis(this);
            menu.showMenuAsync(juce::PopupMenu::Options()
                                   .withTargetComponent(this)
                                   .withTargetScreenArea(localAreaToGlobal(targetBounds)),
                               [safeThis, paramId, cIdx](int resultId) {
                                   if (safeThis == nullptr || resultId <= 0)
                                       return;
                                   const int idx = resultId - 1;
                                   if (cIdx < safeThis->choices.size()
                                       && safeThis->choices[cIdx].combo != nullptr) {
                                       safeThis->choices[cIdx].combo->setSelectedItemIndex(
                                           idx, juce::sendNotificationSync);
                                   }
                                   safeThis->setChoiceIndex(paramId.toRawUTF8(), idx);
                                   if (paramId == "channel")
                                       safeThis->setChoiceIndex("thall_en", idx == 2 ? 1 : 0);
                                   if (paramId == "boost_char")
                                       safeThis->setChoiceIndex("boost_fuzz", idx == 4 ? 1 : 0);
                                   safeThis->repaint();
                               });
        } else if (isToggleEffectParam(paramId) && numItems == 2) {
            const int nextIdx = slot.combo->getSelectedItemIndex() == 0 ? 1 : 0;
            slot.combo->setSelectedItemIndex(nextIdx, juce::sendNotificationSync);
            setChoiceIndex(paramId.toRawUTF8(), nextIdx);
            repaint();
        } else {
            const int nextIdx = (slot.combo->getSelectedItemIndex() + 1) % numItems;
            slot.combo->setSelectedItemIndex(nextIdx, juce::sendNotificationSync);
            setChoiceIndex(paramId.toRawUTF8(), nextIdx);
            if (paramId == "channel")
                setChoiceIndex("thall_en", nextIdx == 2 ? 1 : 0);
            if (paramId == "boost_char")
                setChoiceIndex("boost_fuzz", nextIdx == 4 ? 1 : 0);
            repaint();
        }
        return;
    }
}

void Roots96AudioProcessorEditor::mouseUp(const juce::MouseEvent& event) {
    juce::ignoreUnused(event);
    if (chaosMomentaryMode && (chaosMomOctActive || chaosMomPwrActive)) {
        if (chaosMomPwrActive)
            setChoiceIndex("chaos_en", 0);
        chaosMomOctActive = false;
        chaosMomPwrActive = false;
        repaint();
    }
}

void Roots96AudioProcessorEditor::drawToggleSwitch(juce::Graphics& g,
                                                   const juce::Rectangle<float>& bounds,
                                                   const juce::String& label,
                                                   bool isOn,
                                                   juce::Colour ledColour) const {
    g.setColour(juce::Colour(0xff121317));
    g.fillRoundedRectangle(bounds, 2.0f);
    g.setColour(isOn ? juce::Colour(0x55ffffff) : juce::Colour(0x24ffffff));
    g.drawRoundedRectangle(bounds.reduced(0.6f), 2.0f, 1.0f);

    const float swW = 18.0f;
    const float swH = juce::jmin(34.0f, bounds.getHeight() - 10.0f);
    const juce::Rectangle<float> swRect(bounds.getX() + 6.0f,
                                        bounds.getCentreY() - swH * 0.5f,
                                        swW, swH);

    g.setColour(juce::Colour(0xff08090c));
    g.fillRoundedRectangle(swRect, 2.5f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(swRect.reduced(0.5f), 2.5f, 0.8f);

    const float leverH = swH * 0.44f;
    const float leverY = isOn ? (swRect.getY() + 2.0f) : (swRect.getBottom() - leverH - 2.0f);
    const juce::Rectangle<float> lever(swRect.getX() + 2.5f, leverY, swW - 5.0f, leverH);
    g.setColour(isOn ? juce::Colour(0xffe6dfd0) : juce::Colour(0xff6b707a));
    g.fillRoundedRectangle(lever, 1.8f);

    const juce::Rectangle<float> led(swRect.getRight() + 6.0f,
                                     bounds.getCentreY() - 3.5f,
                                     7.0f, 7.0f);
    g.setColour(isOn ? ledColour : juce::Colour(0xff34373f));
    g.fillEllipse(led);
    if (isOn) {
        g.setColour(ledColour.withAlpha(0.35f));
        g.fillEllipse(led.expanded(3.0f));
    }

    const float textX = led.getRight() + 7.0f;
    const float textW = juce::jmax(10.0f, bounds.getRight() - textX - 4.0f);
    const juce::Rectangle<int> labelRect(juce::roundToInt(textX),
                                         juce::roundToInt(bounds.getY() + 3.0f),
                                         juce::roundToInt(textW),
                                         juce::roundToInt(bounds.getHeight() * 0.48f));
    const juce::Rectangle<int> stateRect(juce::roundToInt(textX),
                                         juce::roundToInt(bounds.getCentreY() - 1.0f),
                                         juce::roundToInt(textW),
                                         juce::roundToInt(bounds.getHeight() * 0.42f));

    g.setColour(isOn ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    g.drawFittedText(label, labelRect, juce::Justification::centredLeft, 1);

    g.setColour(isOn ? ledColour : juce::Colour(0xff7f8590));
    g.setFont(Roots96Ui::makePanelFont(8.0f, true));
    g.drawFittedText(isOn ? "ON" : "OFF", stateRect, juce::Justification::centredLeft, 1);
}

void Roots96AudioProcessorEditor::drawVentSlots(juce::Graphics& g,
                                                 const juce::Rectangle<int>& area,
                                                 juce::Colour tint) const {
    const int slotW = 3;
    const int gap = 7;
    const int padY = 10;
    const int h = juce::jmax(10, area.getHeight() - padY * 2);
    const int y = area.getY() + padY;

    int x = area.getX() + 10;
    while (x + slotW <= area.getRight() - 10) {
        g.setColour(juce::Colour(0xd007080a));
        g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y),
                               static_cast<float>(slotW), static_cast<float>(h), 1.0f);
        g.setColour(tint.withAlpha(0.14f));
        g.drawVerticalLine(x + slotW, static_cast<float>(y + 2), static_cast<float>(y + h - 2));
        x += slotW + gap;
    }
}

void Roots96AudioProcessorEditor::drawSpriteFallbackBackground(juce::Graphics& g) const {
    juce::ColourGradient grad(juce::Colour(0xff23252a), 0.0f, 0.0f,
                             juce::Colour(0xff0b0c0e), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(grad);
    g.fillAll();
}

void Roots96AudioProcessorEditor::layoutDrawers() {
    const int drawerW = 308;
    const int irVisibleW = juce::roundToInt(drawerW * irDrawerProgress);
    const int chaosVisibleW = juce::roundToInt(drawerW * chaosDrawerProgress);

    irDrawerRect = juce::Rectangle<int>(getWidth() - irVisibleW, 0, drawerW, getHeight());
    chaosDrawerRect = juce::Rectangle<int>(chaosVisibleW - drawerW, 0, drawerW, getHeight());

    const bool irActive = irDrawerProgress > 0.02f;
    const bool chaosActive = chaosDrawerProgress > 0.02f;
    const bool fxActive = fxDrawerProgress > 0.02f;
    const bool irShowControls = irDrawerProgress > 0.35f;
    const bool chaosShowControls = chaosDrawerProgress > 0.35f && chaosDrawerTab == 0;

    const bool showPresets = (!irActive || !presetPanelRect.intersects(irDrawerRect))
                             && (!chaosActive || !presetPanelRect.intersects(chaosDrawerRect))
                             && (!fxActive || !presetPanelRect.intersects(fxDrawerRect));
    presetBox.setVisible(showPresets);
    applyPresetButton.setVisible(showPresets);
    savePresetButton.setVisible(showPresets);
    deletePresetButton.setVisible(showPresets);

    for (auto& k : knobs) {
        if (k.slider == nullptr)
            continue;
        const bool overlapsIr = irActive && k.bounds.intersects(irDrawerRect);
        const bool overlapsChaos = chaosActive && k.bounds.intersects(chaosDrawerRect);
        const bool overlapsFx = fxActive && k.bounds.intersects(fxDrawerRect);
        k.slider->setVisible(!overlapsIr && !overlapsChaos && !overlapsFx);
    }

    // Правая шторка (IR)
    {
        const int pad = 14;
        const int innerX = irDrawerRect.getX() + pad;
        const int innerW = drawerW - pad * 2;

        irCloseRect  = juce::Rectangle<int>(irDrawerRect.getRight() - 40, 14, 26, 26);
        irEnableRect = juce::Rectangle<int>(innerX, 56, innerW, 38);
        irLoadRect   = juce::Rectangle<int>(innerX, 146, (innerW - 8) / 2, 32);
        irClearRect  = juce::Rectangle<int>(irLoadRect.getRight() + 8, 146, (innerW - 8) / 2, 32);

        const int gridTop = 212;
        const int cellW = innerW / 2;
        const int cellH = 126;

        for (size_t i = 0; i < irKnobs.size(); ++i) {
            const int col = static_cast<int>(i % 2);
            const int row = static_cast<int>(i / 2);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 4,
                                                gridTop + row * cellH + 20,
                                                cellW - 8, cellH - 24);
            irKnobs[i].bounds = r;
            if (irKnobs[i].slider) {
                irKnobs[i].slider->setBounds(r);
                irKnobs[i].slider->setVisible(irShowControls);
            }
        }
    }

    // Левая шторка (CHAOS + TUNER)
    {
        const int pad = 14;
        const int innerX = chaosDrawerRect.getX() + pad;
        const int innerW = drawerW - pad * 2;

        chaosCloseRect    = juce::Rectangle<int>(chaosDrawerRect.getRight() - 40, 14, 26, 26);
        chaosTabChaosRect = juce::Rectangle<int>(innerX, 48, (innerW - 6) / 2, 28);
        chaosTabTunerRect = juce::Rectangle<int>(chaosTabChaosRect.getRight() + 6, 48, (innerW - 6) / 2, 28);

        chaosPresetRect = juce::Rectangle<int>(innerX, 86, innerW, 30);
        chaosEnableRect = juce::Rectangle<int>(innerX, 124, (innerW - 8) / 2, 36);
        chaosModeRect   = juce::Rectangle<int>(chaosEnableRect.getRight() + 8, 124, (innerW - 8) / 2, 36);

        const int octW = (innerW - 12) / 3;
        for (int i = 0; i < 3; ++i)
            chaosOctRects[static_cast<size_t>(i)] = juce::Rectangle<int>(innerX + i * (octW + 6), 168, octW, 30);

        const int gridTop = 216;
        const int cellW = innerW / 3;
        const int cellH = 122;
        for (size_t i = 0; i < chaosKnobs.size(); ++i) {
            const int col = static_cast<int>(i % 3);
            const int row = static_cast<int>(i / 3);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 3,
                                                gridTop + row * cellH + 18,
                                                cellW - 6, cellH - 22);
            chaosKnobs[i].bounds = r;
            if (chaosKnobs[i].slider) {
                chaosKnobs[i].slider->setBounds(r);
                chaosKnobs[i].slider->setVisible(chaosShowControls);
            }
        }

        const int refW = (innerW - 12) / 3;
        for (int i = 0; i < 3; ++i)
            tunerRefRects[static_cast<size_t>(i)] = juce::Rectangle<int>(innerX + i * (refW + 6), 360, refW, 30);
    }


    // FX drawer shares the right-side slide-in area with the IR drawer.
    const int fxDrawerW = 420;
    const int fxVisibleW = juce::roundToInt(fxDrawerW * fxDrawerProgress);
    fxDrawerRect = juce::Rectangle<int>(getWidth() - fxVisibleW, 0, fxDrawerW, getHeight());
    fxCloseRect = juce::Rectangle<int>(fxDrawerRect.getRight() - 40, 14, 26, 26);
    const bool fxShowControls = fxDrawerProgress > 0.35f;
    const int padFx = 14;
    const int innerFxX = fxDrawerRect.getX() + padFx;
    const int innerFxW = fxDrawerW - padFx * 2;
    const int enGap = 5;
    const int enW = (innerFxW - enGap * 4) / 5;
    for (int i = 0; i < 5; ++i)
        fxEnableRects[static_cast<size_t>(i)] = juce::Rectangle<int>(innerFxX + i * (enW + enGap), 54, enW, 54);

    const int gridTopFx = 142;
    const int cellWFx = innerFxW / 3;
    const int cellHFx = juce::jmax(105, (getHeight() - gridTopFx - 28) / 4);
    for (size_t i = 0; i < fxKnobs.size(); ++i) {
        const int col = static_cast<int>(i % 3);
        const int row = static_cast<int>(i / 3);
        const auto r = juce::Rectangle<int>(innerFxX + col * cellWFx + 2,
                                            gridTopFx + row * cellHFx + 18,
                                            cellWFx - 4, cellHFx - 20);
        fxKnobs[i].bounds = r;
        if (fxKnobs[i].slider) {
            fxKnobs[i].slider->setBounds(r);
            fxKnobs[i].slider->setVisible(fxShowControls);
        }
    }
}

void Roots96AudioProcessorEditor::paintIrDrawer(juce::Graphics& g, juce::Colour accent) {
    if (irDrawerProgress <= 0.001f)
        return;

    const auto panel = irDrawerRect.toFloat();
    g.setColour(juce::Colour(0xff0d0e12));
    g.fillRect(panel);

    g.setColour(accent.withAlpha(0.75f));
    g.drawLine(panel.getX(), panel.getY(), panel.getX(), panel.getBottom(), 1.5f);

    g.setColour(juce::Colour(0xfff5ebd6));
    g.setFont(Roots96Ui::makePanelFont(12.5f, true));
    g.drawText("IR CABINET LOADER", irDrawerRect.getX() + 14, 16, 210, 22, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff1b1d23));
    g.fillRoundedRectangle(irCloseRect.toFloat(), 3.0f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(irCloseRect.toFloat(), 3.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.drawText("X", irCloseRect, juce::Justification::centred);

    auto* irEnRaw = audioProcessor.apvts.getRawParameterValue("ir_en");
    const bool irOn = irEnRaw != nullptr && irEnRaw->load() > 0.5f;
    drawToggleSwitch(g, irEnableRect.toFloat(), "CAB IR", irOn, accent);

    g.setColour(juce::Colour(0xff13151a));
    g.fillRoundedRectangle(static_cast<float>(irDrawerRect.getX() + 14), 104.0f,
                           static_cast<float>(irDrawerRect.getWidth() - 28), 34.0f, 3.0f);
    g.setColour(juce::Colour(0x28ffffff));
    g.drawRoundedRectangle(static_cast<float>(irDrawerRect.getX() + 14), 104.0f,
                           static_cast<float>(irDrawerRect.getWidth() - 28), 34.0f, 3.0f, 1.0f);
    g.setColour(audioProcessor.hasImpulseResponse() ? accent : juce::Colour(0xff9c9587));
    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    g.drawFittedText(audioProcessor.getCurrentIrName(),
                     irDrawerRect.getX() + 20, 108, irDrawerRect.getWidth() - 40, 26,
                     juce::Justification::centredLeft, 1);

    auto drawBtn = [&](const juce::Rectangle<int>& r, const juce::String& txt, bool highlight) {
        g.setColour(highlight ? juce::Colour(0xff23262e) : juce::Colour(0xff16181e));
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(highlight ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
        g.setColour(highlight ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText(txt, r, juce::Justification::centred);
    };

    drawBtn(irLoadRect, "LOAD .WAV", true);
    drawBtn(irClearRect, "CLEAR", false);

    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    for (const auto& k : irKnobs) {
        if (k.slider && k.slider->isVisible()) {
            const auto lbl = k.bounds.withY(k.bounds.getY() - 17).withHeight(14);
            g.setColour(juce::Colour(0xffe6dfd0));
            g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
        }
    }

    g.setColour(juce::Colour(0xff8d877b));
    g.setFont(Roots96Ui::makePanelFont(8.5f));
    g.drawText(u8("Перетащи .wav в окно для быстрой загрузки"),
               irDrawerRect.getX() + 14, getHeight() - 30, irDrawerRect.getWidth() - 28, 18,
               juce::Justification::centredLeft);
}

void Roots96AudioProcessorEditor::paintFxDrawer(juce::Graphics& g, juce::Colour accent) {
    if (fxDrawerProgress <= 0.001f)
        return;
    const auto panel = fxDrawerRect.toFloat();
    g.setColour(juce::Colour(0xff0d0e12));
    g.fillRect(panel);
    g.setColour(accent.withAlpha(0.75f));
    g.drawLine(panel.getX(), panel.getY(), panel.getX(), panel.getBottom(), 1.5f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.setFont(Roots96Ui::makePanelFont(12.5f, true));
    g.drawText("PRE / POST EFFECTS", fxDrawerRect.getX() + 14, 16, 250, 22, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff1b1d23));
    g.fillRoundedRectangle(fxCloseRect.toFloat(), 3.0f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(fxCloseRect.toFloat(), 3.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.drawText("X", fxCloseRect, juce::Justification::centred);

    const char* ids[5] { "prefx_phaser_en", "prefx_flanger_en", "postfx_rev_en", "postfx_shimmer_en", "postfx_dly_en" };
    const char* labels[5] { "PHASER", "FLANGER", "ROOM", "SHIMMER", "H-DELAY" };
    for (size_t i = 0; i < fxEnableRects.size(); ++i)
        drawToggleSwitch(g, fxEnableRects[i].toFloat(), labels[i], getChoiceIndex(ids[i], 0) > 0, accent);

    g.setColour(juce::Colour(0xffcbbd9f));
    g.setFont(Roots96Ui::makePanelFont(8.5f, true));
    const int fxCellH = juce::jmax(105, (getHeight() - 142 - 28) / 4);
    g.drawText("PRE FX", fxDrawerRect.getX() + 14, 118, 110, 14, juce::Justification::centredLeft);
    g.drawText("POST FX", fxDrawerRect.getX() + 14, 142 + 2 * fxCellH - 24, 110, 14, juce::Justification::centredLeft);
    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
    for (const auto& k : fxKnobs) {
        if (!k.slider || !k.slider->isVisible()) continue;
        const auto lbl = k.bounds.withY(k.bounds.getY() - 16).withHeight(14);
        g.setColour(juce::Colour(0xffe6dfd0));
        g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
    }
}

void Roots96AudioProcessorEditor::paintChaosDrawer(juce::Graphics& g, juce::Colour accent) {
    if (chaosDrawerProgress <= 0.001f)
        return;

    const auto panel = chaosDrawerRect.toFloat();
    g.setColour(juce::Colour(0xff0d0e12));
    g.fillRect(panel);

    g.setColour(accent.withAlpha(0.75f));
    g.drawLine(panel.getRight(), panel.getY(), panel.getRight(), panel.getBottom(), 1.5f);

    g.setColour(juce::Colour(0xfff5ebd6));
    g.setFont(Roots96Ui::makePanelFont(12.5f, true));
    g.drawText("ROOTS CHAOS V1.1", chaosDrawerRect.getX() + 14, 16, 210, 22, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff1b1d23));
    g.fillRoundedRectangle(chaosCloseRect.toFloat(), 3.0f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(chaosCloseRect.toFloat(), 3.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.drawText("X", chaosCloseRect, juce::Justification::centred);

    auto drawTab = [&](const juce::Rectangle<int>& r, const juce::String& txt, bool active) {
        g.setColour(active ? juce::Colour(0xff23262e) : juce::Colour(0xff14161b));
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(active ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
        g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffb8b0a2));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText(txt, r, juce::Justification::centred);
    };

    drawTab(chaosTabChaosRect, "CHAOS", chaosDrawerTab == 0);
    drawTab(chaosTabTunerRect, "TUNER", chaosDrawerTab == 1);

    if (chaosDrawerTab == 0) {
        const auto& presets = getChaosPresets();
        const int safeIdx = juce::jlimit(0, static_cast<int>(presets.size()) - 1, chaosPresetIndex);
        const auto& pr = presets[static_cast<size_t>(safeIdx)];
        g.setColour(juce::Colour(0xff15171c));
        g.fillRoundedRectangle(chaosPresetRect.toFloat(), 3.0f);
        g.setColour(juce::Colour(0x44ffffff));
        g.drawRoundedRectangle(chaosPresetRect.toFloat(), 3.0f, 1.0f);
        g.setColour(juce::Colour(0xfffff6e5));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText("PRESET: " + juce::String(pr.name), chaosPresetRect.reduced(8, 0), juce::Justification::centredLeft);

        const bool enOn = getChoiceIndex("chaos_en", 0) > 0;
        drawToggleSwitch(g, chaosEnableRect.toFloat(), "CHAOS", enOn, accent);

        g.setColour(juce::Colour(0xff15171c));
        g.fillRoundedRectangle(chaosModeRect.toFloat(), 3.0f);
        g.setColour(chaosMomentaryMode ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(chaosModeRect.toFloat(), 3.0f, 1.0f);
        g.setColour(chaosMomentaryMode ? juce::Colour(0xfffff6e5) : juce::Colour(0xffe6dfd0));
        g.setFont(Roots96Ui::makePanelFont(9.5f, true));
        g.drawText(chaosMomentaryMode ? "MODE: MOMENTARY" : "MODE: LATCH", chaosModeRect, juce::Justification::centred);

        const int curOct = getChoiceIndex("chaos_oct", 0);
        const char* octLabels[3] { "OCT OFF", "+1 OCT", "+2 OCT" };
        for (int i = 0; i < 3; ++i) {
            const auto r = chaosOctRects[static_cast<size_t>(i)];
            const bool sel = curOct == i;
            g.setColour(sel ? accent : juce::Colour(0xff17191f));
            g.fillRoundedRectangle(r.toFloat(), 3.0f);
            g.setColour(sel ? accent : juce::Colour(0x28ffffff));
            g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
            g.setColour(sel ? juce::Colour(0xff0b0c0e) : juce::Colour(0xffe6dfd0));
            g.setFont(Roots96Ui::makePanelFont(9.5f, true));
            g.drawText(octLabels[i], r, juce::Justification::centred);
        }

        g.setFont(Roots96Ui::makePanelFont(9.0f, true));
        for (const auto& k : chaosKnobs) {
            if (k.slider && k.slider->isVisible()) {
                const auto lbl = k.bounds.withY(k.bounds.getY() - 16).withHeight(14);
                g.setColour(juce::Colour(0xffe6dfd0));
                g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
            }
        }
    } else {
        const auto meterRect = juce::Rectangle<float>(static_cast<float>(chaosDrawerRect.getX() + 14), 100.0f,
                                                    static_cast<float>(chaosDrawerRect.getWidth() - 28), 235.0f);
        g.setColour(juce::Colour(0xff121419));
        g.fillRoundedRectangle(meterRect, 5.0f);
        g.setColour(juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(meterRect, 5.0f, 1.0f);

        g.setColour(juce::Colour(0xfffff6e5));
        g.setFont(Roots96Ui::makeBadgeFont(48.0f));
        g.drawText(detectedNote, meterRect.withHeight(110.0f).translated(0.0f, 18.0f), juce::Justification::centred);

        const juce::String hzText = detectedHz > 1.0f
            ? juce::String(detectedHz, 1) + " Hz"
            : "--.- Hz";
        g.setColour(accent);
        g.setFont(Roots96Ui::makePanelFont(13.0f, true));
        g.drawText(hzText, meterRect.withY(meterRect.getY() + 118.0f).withHeight(24.0f), juce::Justification::centred);

        const auto bar = meterRect.reduced(18.0f, 0.0f).withY(meterRect.getY() + 166.0f).withHeight(24.0f);
        g.setColour(juce::Colour(0xff090a0d));
        g.fillRoundedRectangle(bar, 3.0f);

        const float norm = (smoothedCents + 50.0f) / 100.0f;
        const float markerX = bar.getX() + juce::jlimit(0.0f, 1.0f, norm) * bar.getWidth();
        const bool inTune = detectedHz > 1.0f && std::abs(smoothedCents) < 4.0f;

        g.setColour(juce::Colour(0x44ffffff));
        g.drawVerticalLine(juce::roundToInt(bar.getCentreX()), bar.getY(), bar.getBottom());

        g.setColour(inTune ? juce::Colour(0xff38d977) : accent);
        g.fillRoundedRectangle(markerX - 4.0f, bar.getY() - 2.0f, 8.0f, bar.getHeight() + 4.0f, 2.0f);

        const char* refLabels[3] { "432 Hz", "440 Hz", "442 Hz" };
        for (int i = 0; i < 3; ++i) {
            const auto r = tunerRefRects[static_cast<size_t>(i)];
            const bool sel = tunerRefIdx == i;
            g.setColour(sel ? accent : juce::Colour(0xff17191f));
            g.fillRoundedRectangle(r.toFloat(), 3.0f);
            g.setColour(sel ? accent : juce::Colour(0x28ffffff));
            g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
            g.setColour(sel ? juce::Colour(0xff0b0c0e) : juce::Colour(0xffe6dfd0));
            g.setFont(Roots96Ui::makePanelFont(9.5f, true));
            g.drawText(refLabels[i], r, juce::Justification::centred);
        }
    }
}

void Roots96AudioProcessorEditor::paint(juce::Graphics& g) {
    const auto full = getLocalBounds().toFloat();

    if (backgroundSprite.isValid()) {
        g.drawImage(backgroundSprite, full, juce::RectanglePlacement::stretchToFit);
    } else {
        drawSpriteFallbackBackground(g);
    }

    const int channelIndex = getChoiceIndex("channel", 0);
    const juce::String channelName = [&]() -> juce::String {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->choices[juce::jlimit(0, p->choices.size() - 1, channelIndex)];
        }
        return "JUNGLE";
    }();

    const bool thallMode = (channelIndex == 2) || channelName.toUpperCase().contains("THALL")
                           || (getChoiceIndex("thall_en", 0) > 0);
    const bool rageMode  = !thallMode && isRageChannel(channelIndex, channelName);

    auto* powerRaw = audioProcessor.apvts.getRawParameterValue("power");
    const bool powerOn = powerRaw != nullptr
                             ? (powerRaw->load() >= 0.5f)
                             : ((!toggles.empty() && toggles[0].button) ? toggles[0].button->getToggleState() : true);
    const juce::Colour ledAccent = powerOn
                                       ? (thallMode ? juce::Colour(0xff4cc3ff)
                                                    : (rageMode ? juce::Colour(0xffe05a47)
                                                                : juce::Colour(0xffe0b84c)))
                                       : juce::Colour(0xff6b707a);

    const juce::String boostCharText = [&]() -> juce::String {
        for (const auto& c : choices) {
            if (c.paramId == "boost_char" && c.combo != nullptr)
                return c.combo->getText();
        }
        return {};
    }();
    const juce::Colour boostLedColour = powerOn
                                          ? getBoostCharColour(boostCharText, ledAccent)
                                          : juce::Colour(0xff6b707a);

    const bool irActive = irDrawerProgress > 0.02f;
    const bool chaosActive = chaosDrawerProgress > 0.02f;
    const bool fxActive = fxDrawerProgress > 0.02f;

    auto drawDarkWoodPlate = [&](const juce::Rectangle<int>& rect, float woodOpacity, float /*veilAlpha*/) {
        if (rect.isEmpty())
            return;
        g.setColour(juce::Colour(0xff16181d));
        g.fillRect(rect);
        if (plateBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(juce::jmin(0.45f, woodOpacity));
            g.drawImage(plateBgSprite, rect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }
    };

    if (!headBannerRect.isEmpty()) {
        if (!rageMode && !thallMode && powerOn) {
            juce::ColourGradient metalGrad(juce::Colour(0xff6b6f76), 0.0f, static_cast<float>(headBannerRect.getY()),
                                           juce::Colour(0xff383b41), 0.0f, static_cast<float>(headBannerRect.getBottom()), false);
            g.setGradientFill(metalGrad);
            g.fillRect(headBannerRect);
            if (plateBgSprite.isValid()) {
                juce::Graphics::ScopedSaveState s(g);
                g.setOpacity(0.26f);
                g.drawImage(plateBgSprite, headBannerRect.toFloat(), juce::RectanglePlacement::stretchToFit);
            }
            g.setColour(juce::Colour(0x30ffffff));
            g.drawLine(static_cast<float>(headBannerRect.getX()), static_cast<float>(headBannerRect.getY() + 1),
                       static_cast<float>(headBannerRect.getRight()), static_cast<float>(headBannerRect.getY() + 1), 1.0f);
        } else {
            drawDarkWoodPlate(headBannerRect, 0.55f, rageMode ? 0.55f : 0.35f);
        }
        g.setColour(juce::Colour(0xcc000000));
        g.drawRect(headBannerRect.toFloat(), 1.2f);

        const auto chassis = headBannerRect.reduced(34, 34);
        g.setColour((!rageMode && !thallMode && powerOn) ? juce::Colour(0xaa1a1c21) : juce::Colour(0xff0b0c0f));
        g.fillRoundedRectangle(chassis.toFloat(), 4.0f);
        g.setColour((!rageMode && !thallMode && powerOn) ? juce::Colour(0x55ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(chassis.toFloat().reduced(0.6f), 4.0f, 1.0f);

        const int badgeFrame = getLogoFrameIndex(powerOn, rageMode, thallMode);

        if (logoBezelSprite.isValid()) {
            const auto bezelFrame = extractFrameSafe(logoBezelSprite, badgeFrame, 3);
            if (bezelFrame.isValid()) {
                g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                g.drawImageWithin(bezelFrame,
                                  chassis.getX(), chassis.getY(),
                                  chassis.getWidth(), chassis.getHeight(),
                                  juce::RectanglePlacement::centred);
            }
        }

        {
            juce::Graphics::ScopedSaveState clipState(g);
            g.reduceClipRegion(chassis.reduced(4, 4));
            const int ventPadY = 12;
            const int ventH = juce::jmax(12, chassis.getHeight() - ventPadY * 2);
            const int ventY = chassis.getY() + ventPadY;

            const int leftW = headBadgeRect.getX() - (chassis.getX() + 12);
            if (leftW >= 14) {
                const auto leftVent = juce::Rectangle<int>(chassis.getX() + 12, ventY, leftW, ventH);
                drawVentSlots(g, leftVent, (!rageMode && !thallMode && powerOn) ? juce::Colour(0xffe6dfd0) : juce::Colour(0xffffffff));
            }

            const int rightLimit = chassis.getRight() - 12;
            const int rightW = rightLimit - (headBadgeRect.getRight() + 12);
            if (rightW >= 14) {
                const auto rightVent = juce::Rectangle<int>(headBadgeRect.getRight() + 12, ventY, rightW, ventH);
                drawVentSlots(g, rightVent, (!rageMode && !thallMode && powerOn) ? juce::Colour(0xffe6dfd0) : juce::Colour(0xffffffff));
            }
        }

        if (!headBadgeRect.isEmpty()) {
            if (logoSprite.isValid()) {
                const auto logoFrame = extractFrameSafe(logoSprite, badgeFrame, 3);
                if (logoFrame.isValid()) {
                    auto target = headBadgeRect.toFloat();
                    const float aspect = static_cast<float>(logoFrame.getWidth()) /
                                         static_cast<float>(juce::jmax(1, logoFrame.getHeight()));
                    const float fittedW = juce::jmin(target.getWidth(), target.getHeight() * aspect);
                    const float fittedH = fittedW / aspect;
                    target = juce::Rectangle<float>(
                        std::round(target.getCentreX() - fittedW * 0.5f),
                        std::round(target.getCentreY() - fittedH * 0.5f),
                        std::round(fittedW),
                        std::round(fittedH));

                    g.setColour(juce::Colour(0xff101114));
                    g.fillRoundedRectangle(target.expanded(3.0f, 2.0f), 4.0f);

                    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                    g.setOpacity(1.0f);
                    g.drawImage(logoFrame, target, juce::RectanglePlacement::stretchToFit);

                    g.setColour(powerOn ? ledAccent.withAlpha(0.85f) : juce::Colour(0x55ffffff));
                    g.drawRoundedRectangle(target.reduced(0.5f), 4.0f, 1.4f);
                }
            } else {
                const auto badgeFloat = headBadgeRect.toFloat();
                g.setColour(juce::Colour(0xff15171c));
                g.fillRoundedRectangle(badgeFloat, 4.0f);
                g.setColour(ledAccent.withAlpha(0.75f));
                g.drawRoundedRectangle(badgeFloat.reduced(0.8f), 4.0f, 1.0f);
                g.setColour(juce::Colour(0xffcbbd9f));
                g.setFont(Roots96Ui::makePanelFont(10.0f, true));
                g.drawText("CUSTOM SHOP", badgeFloat.getX(), badgeFloat.getY() + 8.0f,
                           badgeFloat.getWidth(), 16.0f, juce::Justification::centred);
                g.setColour(juce::Colour(0xfffff7e8));
                g.setFont(Roots96Ui::makeBadgeFont(38.0f));
                g.drawText("ROOTS-96", badgeFloat.toNearestInt(), juce::Justification::centred);
            }
        }

        if (!presetPanelRect.isEmpty()
            && (!irActive || !presetPanelRect.intersects(irDrawerRect))
            && (!chaosActive || !presetPanelRect.intersects(chaosDrawerRect))) {
            const auto pf = presetPanelRect.toFloat();
            g.setColour(juce::Colour(0xf40e1014));
            g.fillRoundedRectangle(pf, 4.0f);
            g.setColour(juce::Colour(0x28ffffff));
            g.drawRoundedRectangle(pf.reduced(0.6f), 4.0f, 1.0f);
            g.setColour(juce::Colour(0xffcbbd9f));
            g.setFont(Roots96Ui::makePanelFont(8.5f, true));
            g.drawText("PRESET", presetPanelRect.getX() + 8, presetPanelRect.getY() + 4,
                       120, 12, juce::Justification::centredLeft);
        }
    }

    if (!stripBarRect.isEmpty()) {
        g.setColour(juce::Colour(0xf80b0c0f));
        g.fillRect(stripBarRect);
        g.setColour(juce::Colour(0x24ffffff));
        g.drawRect(stripBarRect.toFloat(), 1.0f);

        if (!chaosButtonRect.isEmpty()) {
            const bool chaosOn = getChoiceIndex("chaos_en", 0) > 0;
            const bool active = chaosDrawerOpen || chaosOn;
            g.setColour(active ? juce::Colour(0xff1e2128) : juce::Colour(0xff131519));
            g.fillRoundedRectangle(chaosButtonRect.toFloat(), 2.0f);
            g.setColour(active ? ledAccent.withAlpha(0.85f) : juce::Colour(0x24ffffff));
            g.drawRoundedRectangle(chaosButtonRect.toFloat().reduced(0.6f), 2.0f, 1.0f);
            g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
            g.setFont(Roots96Ui::makePanelFont(9.0f, true));
            g.drawText(chaosOn ? "ROOTS-96" : "CHAOS", chaosButtonRect, juce::Justification::centred);
        }

        if (!fxButtonRect.isEmpty()) {
            const bool anyFx = getChoiceIndex("prefx_phaser_en", 0) > 0
                            || getChoiceIndex("prefx_flanger_en", 0) > 0
                            || getChoiceIndex("postfx_rev_en", 0) > 0
                            || getChoiceIndex("postfx_shimmer_en", 0) > 0
                            || getChoiceIndex("postfx_dly_en", 0) > 0;
            const bool active = fxDrawerOpen || anyFx;
            g.setColour(active ? juce::Colour(0xff1e2128) : juce::Colour(0xff131519));
            g.fillRoundedRectangle(fxButtonRect.toFloat(), 2.0f);
            g.setColour(active ? ledAccent.withAlpha(0.85f) : juce::Colour(0x24ffffff));
            g.drawRoundedRectangle(fxButtonRect.toFloat().reduced(0.6f), 2.0f, 1.0f);
            g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
            g.setFont(Roots96Ui::makePanelFont(9.0f, true));
            g.drawText("FX", fxButtonRect, juce::Justification::centred);
        }

        if (!toggles.empty())
            drawToggleSwitch(g, toggles[0].bounds.toFloat(), "PWR", powerOn, ledAccent);

        for (const auto& c : choices) {
            if (c.combo == nullptr)
                continue;
            const auto r = c.bounds.toFloat();
            const int idx = c.combo->getSelectedItemIndex();
            const bool isToggle = isToggleEffectParam(c.paramId);

            if (isToggle) {
                const bool active = idx > 0;
                const juce::Colour led = (c.paramId == "boost_en") ? boostLedColour : ledAccent;
                drawToggleSwitch(g, r, c.label, active, led);
                if (c.paramId == "boost_en" && active) {
                    g.setColour(boostLedColour.withAlpha(0.32f));
                    g.drawRoundedRectangle(r.expanded(1.0f), 2.5f, 1.4f);
                }
            } else {
                const bool isChannel = c.paramId == "channel";
                const bool active = isChannel ? true : (idx > 0);
                const juce::Colour channelLed = ledAccent;
                g.setColour(active ? juce::Colour(0xff1a1c22) : juce::Colour(0xff131519));
                g.fillRoundedRectangle(r, 2.0f);
                g.setColour(isChannel ? channelLed.withAlpha(powerOn ? 0.95f : 0.35f)
                                      : (active ? juce::Colour(0x55ffffff) : juce::Colour(0x24ffffff)));
                g.drawRoundedRectangle(r.reduced(0.6f), 2.0f, isChannel ? 1.2f : 1.0f);
                if (isChannel) {
                    const auto led = juce::Rectangle<float>(r.getX() + 10.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
                    if (powerOn) {
                        g.setColour(channelLed.withAlpha(0.24f));
                        g.fillEllipse(led.expanded(5.0f));
                    }
                    g.setColour(powerOn ? channelLed : juce::Colour(0xff34373f));
                    g.fillEllipse(led);
                    g.setColour(juce::Colour(0x88ffffff));
                    g.fillEllipse(led.reduced(2.0f).translated(-1.0f, -1.0f));
                    g.setColour(juce::Colour(0xfffff2dc));
                    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
                    g.drawFittedText(c.label + ": " + c.combo->getText().toUpperCase(),
                                     r.withTrimmedLeft(24.0f).reduced(3.0f, 1.0f).toNearestInt(),
                                     juce::Justification::centred, 1);
                } else {
                    g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
                    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
                    g.drawFittedText(c.label + ": " + c.combo->getText().toUpperCase(),
                                     r.reduced(4.0f, 1.0f).toNearestInt(), juce::Justification::centred, 1);
                }
            }
        }

        if (!irButtonRect.isEmpty()) {
            const bool irOn = getChoiceIndex("ir_en", 0) > 0;
            const bool active = irDrawerOpen || irOn;
            g.setColour(active ? juce::Colour(0xff1e2128) : juce::Colour(0xff131519));
            g.fillRoundedRectangle(irButtonRect.toFloat(), 2.0f);
            g.setColour(active ? ledAccent.withAlpha(0.85f) : juce::Colour(0x24ffffff));
            g.drawRoundedRectangle(irButtonRect.toFloat().reduced(0.6f), 2.0f, 1.0f);
            g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
            g.setFont(Roots96Ui::makePanelFont(9.0f, true));
            g.drawText(irOn ? "IR: ON" : "IR", irButtonRect, juce::Justification::centred);
        }
    }

    auto drawSection = [&](const juce::Rectangle<int>& rect, const juce::String& title) {
        if (rect.isEmpty())
            return;
        drawDarkWoodPlate(rect, 0.35f, 0.0f);
        g.setColour(juce::Colour(0x22ffffff));
        g.drawRect(rect.toFloat(), 1.0f);
        g.setColour(juce::Colour(0xffcbbd9f));
        g.setFont(Roots96Ui::makePanelFont(10.0f, true));
        g.drawText(title, rect.getX() + 14, rect.getY() + 7, rect.getWidth() - 28, 16,
                   juce::Justification::centredLeft);
    };

    drawSection(preampSectionRect, "01 // PREAMP & VOICING");
    drawSection(dynamicsSectionRect, "02 // DYNAMICS, AUTO-WAH & DYNAMIC PITCH");

    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
    for (const auto& k : knobs) {
        if ((irActive && k.bounds.intersects(irDrawerRect))
            || (chaosActive && k.bounds.intersects(chaosDrawerRect))
            || (fxActive && k.bounds.intersects(fxDrawerRect)))
            continue;
        const auto lbl = k.bounds.withY(k.bounds.getY() - 18).withHeight(14);
        g.setColour(juce::Colour(0xffe6dfd0));
        g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
    }

    if (irActive || chaosActive || fxActive) {
        g.setColour(juce::Colours::black.withAlpha(0.50f * juce::jmax(irDrawerProgress, juce::jmax(chaosDrawerProgress, fxDrawerProgress))));
        g.fillRect(getLocalBounds());
    }

    paintChaosDrawer(g, ledAccent);
    paintIrDrawer(g, ledAccent);
    paintFxDrawer(g, ledAccent);
}

void Roots96AudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(14);

    const int bannerH = juce::jlimit(168, 240, area.getHeight() / 3 + 12);
    headBannerRect = area.removeFromTop(bannerH);

    const int presetW = 360;
    const int presetH = 48;
    const int presetX = headBannerRect.getCentreX() - presetW / 2;
    const int presetY = headBannerRect.getY() + 18;
    presetPanelRect = juce::Rectangle<int>(presetX, presetY, presetW, presetH);

    const int btnW = 62;
    const int gapBtn = 6;
    const int comboW = juce::jmax(120, presetW - 16 - (btnW + gapBtn) * 3);
    presetBox.setBounds(presetX + 8, presetY + 18, comboW, 24);
    applyPresetButton.setBounds(presetBox.getRight() + gapBtn, presetY + 18, btnW, 24);
    savePresetButton.setBounds(applyPresetButton.getRight() + gapBtn, presetY + 18, btnW, 24);
    deletePresetButton.setBounds(savePresetButton.getRight() + gapBtn, presetY + 18, btnW, 24);

    const int badgeTop = presetPanelRect.getBottom() + 8;
    const int badgeBottom = headBannerRect.getBottom() - 18;
    const int badgeH = juce::jmax(72, badgeBottom - badgeTop);
    const int badgeW = juce::jmin(490, headBannerRect.getWidth() - 120);
    headBadgeRect = juce::Rectangle<int>(
        headBannerRect.getCentreX() - badgeW / 2,
        badgeTop + (badgeH - juce::jmin(badgeH, 104)) / 2,
        badgeW, juce::jmin(badgeH, 104));

    area.removeFromTop(6);

    stripBarRect = area.removeFromTop(66);
    auto stripInner = stripBarRect.reduced(12, 8);

    chaosButtonRect = stripInner.removeFromLeft(86);
    stripInner.removeFromLeft(8);
    fxButtonRect = stripInner.removeFromLeft(58);
    stripInner.removeFromLeft(8);

    irButtonRect = stripInner.removeFromRight(78);
    stripInner.removeFromRight(8);

    if (!toggles.empty()) {
        const auto pwrRect = stripInner.removeFromLeft(102).withTrimmedLeft(6);
        toggles[0].bounds = pwrRect;
    }

    stripInner.removeFromLeft(8);

    if (!choices.empty()) {
        const int colW = stripInner.getWidth() / static_cast<int>(choices.size());
        for (size_t i = 0; i < choices.size(); ++i) {
            const auto r = juce::Rectangle<int>(
                stripInner.getX() + static_cast<int>(i) * colW + 3,
                stripInner.getY(),
                juce::jmax(84, colW - 6),
                stripInner.getHeight());
            choices[i].bounds = r;
        }
    }

    area.removeFromTop(8);

    const int gap = 8;
    const int secH = juce::jmax(136, (area.getHeight() - gap) / 2);
    preampSectionRect   = area.removeFromTop(secH);
    area.removeFromTop(gap);
    dynamicsSectionRect = area;

    auto layoutRow = [](const juce::Rectangle<int>& sec,
                        std::vector<KnobSlot>& list,
                        size_t startIdx, size_t count) {
        if (sec.isEmpty() || startIdx >= list.size())
            return;
        const size_t endIdx = juce::jmin(list.size(), startIdx + count);
        const int n = static_cast<int>(endIdx - startIdx);
        if (n <= 0)
            return;

        const auto rowRect = sec.reduced(12, 0).withTrimmedTop(36).withTrimmedBottom(6);
        const int cellW = rowRect.getWidth() / n;

        for (int i = 0; i < n; ++i) {
            const auto& slot = list[startIdx + static_cast<size_t>(i)];
            const auto r = juce::Rectangle<int>(
                rowRect.getX() + i * cellW + 2,
                rowRect.getY() + 18,
                juce::jmax(48, cellW - 4),
                juce::jmax(62, rowRect.getHeight() - 20));
            list[startIdx + static_cast<size_t>(i)].bounds = r;
            if (slot.slider)
                slot.slider->setBounds(r);
        }
    };

    layoutRow(preampSectionRect, knobs, 0, 12);
    layoutRow(dynamicsSectionRect, knobs, 12, knobs.size() - 12);

    layoutDrawers();
}