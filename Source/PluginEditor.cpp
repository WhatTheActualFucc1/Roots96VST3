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
        const int frameH = juce::jmax(1, h / frames);
        const int y = juce::jlimit(0, h - frameH, idx * frameH);
        return strip.getClippedImage(juce::Rectangle<int>(0, y, w, frameH));
    }

    if (w > h && frames > 1) {
        const int frameW = juce::jmax(1, w / frames);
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
            return;
        }
    }

    // Вызываем базовый LookAndFeel_V4 напрямую, избегая бесконечной рекурсии
    juce::LookAndFeel_V4::drawRotarySlider(g, x, y, width, height, sliderPos,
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

const std::array<Roots96AudioProcessorEditor::FactoryPreset, 5>& getFactoryPresets() {
    static const std::array<Roots96AudioProcessorEditor::FactoryPreset, 5> presets {{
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
          6.5f, 5.2f, 10.0f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f }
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
    for (auto& k : chaosKnobs)
        if (k.slider) k.slider->setVisible(false);

    setResizable(true, true);
    setResizeLimits(1024, 580, 2100, 1200);
    setSize(1360, 740);

    startTimerHz(30);
}

Roots96AudioProcessorEditor::~Roots96AudioProcessorEditor() {
    stopTimer();
    if (savePresetDialog != nullptr) {
        savePresetDialog->exitModalState(0);
        savePresetDialog.reset();
    }
    irFileChooser.reset();

    presetBox.setLookAndFeel(nullptr);
    applyPresetButton.setLookAndFeel(nullptr);
    savePresetButton.setLookAndFeel(nullptr);
    deletePresetButton.setLookAndFeel(nullptr);

    for (auto& k : knobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& k : irKnobs)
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
    if (paramId == nullptr)
        return fallback;
    auto* raw = audioProcessor.apvts.getRawParameterValue(paramId);
    return raw != nullptr ? raw->load() : fallback;
}

int Roots96AudioProcessorEditor::getChoiceIndex(const char* paramId, int fallback) const noexcept {
    if (paramId == nullptr)
        return fallback;
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
            audioProcessor.apvts.getParameter(paramId))) {
        return choice->getIndex();
    }
    return fallback;
}

void Roots96AudioProcessorEditor::setParamValue(const char* paramId, float plainValue) {
    if (paramId == nullptr)
        return;
    if (auto* param = audioProcessor.apvts.getParameter(paramId)) {
        const float norm = param->convertTo0to1(plainValue);
        param->beginChangeGesture();
        param->setValueNotifyingHost(norm);
        param->endChangeGesture();
    }
}

void Roots96AudioProcessorEditor::setChoiceIndex(const char* paramId, int index) {
    if (paramId == nullptr)
        return;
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

    repaint();
}

void Roots96AudioProcessorEditor::updateTunerFromAudio() {
    const int n = static_cast<int>(tunerScratch.size());
    audioProcessor.copyTunerSamples(tunerScratch.data(), n);
    const double sr = audioProcessor.getSampleRateForUi();
    const float hz = sr > 1000.0 ? detectPitchYin(tunerScratch.data(), n, sr) : 0.0f;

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
    logoSprite         = loadFirstValidImage({ "roots96_logo_strip_png", "logo_strip_png" });
    logoBezelSprite    = loadFirstValidImage({ "roots96_logo_bezel_strip_png" });
    dividerStripSprite = loadFirstValidImage({ "roots96_divider_strip_png" });
    screwStripSprite   = loadFirstValidImage({ "roots96_screw_strip_png" });
    ledStripSprite     = loadFirstValidImage({ "roots96_led_strip_png" });
    badgeStripSprite   = loadFirstValidImage({ "roots96_badge_strip_png", "badge_strip_png" });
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
    if (audioProcessor.apvts.getParameter(paramId) != nullptr) {
        slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.apvts, paramId, *slot.button);
    }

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
        if (audioProcessor.apvts.getParameter(paramId) != nullptr) {
            slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, paramId, *slot.slider);
        }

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
            addChildComponent(*slot.combo);
            slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                audioProcessor.apvts, paramId, *slot.combo);
        } else {
            addChildComponent(*slot.combo);
        }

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
    const struct { const char* paramId; const char* label; float minV; float maxV; float defV; } defs[] {
        { "ir_mix",             "IR MIX",   0.0f,   10.0f,  10.0f },
        { "ir_trim",            "IR TRIM",  0.0f,   10.0f,   5.0f },
        { "postfx_rev_mix",     "RM MIX",   0.0f,   10.0f,   2.5f },
        { "postfx_shimmer_mix", "SH MIX",   0.0f,   10.0f,   3.5f },
        { "postfx_dly_time",    "DLY MS",  40.0f, 1200.0f, 380.0f },
        { "postfx_dly_fb",      "DLY FB",   0.0f,   10.0f,   4.2f },
        { "postfx_dly_analog",  "ANALOG",   0.0f,   10.0f,   5.0f },
        { "postfx_dly_mix",     "DLY MIX",  0.0f,   10.0f,   2.8f }
    };

    for (const auto& d : defs) {
        IrKnob k;
        k.paramId = d.paramId;
        k.label = d.label;

        k.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                  juce::Slider::TextBoxBelow);
        k.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 15);
        k.slider->setRange(d.minV, d.maxV, 0.01);
        k.slider->setValue(d.defV, juce::dontSendNotification);
        k.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0b84c));
        k.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        k.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        k.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x00000000));
        k.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        addChildComponent(*k.slider);
        if (audioProcessor.apvts.getParameter(d.paramId) != nullptr) {
            k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, d.paramId, *k.slider);
        }

        irKnobs.push_back(std::move(k));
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
        { "chaos_panic",       "PANIC",    0.0f,  10.0f,   0.0f },
        { "chaos_amount",      "CHAOS",    0.0f,  10.0f,   0.0f },
        { "chaos_speed",       "SPEED",    0.0f,  10.0f,   2.5f },
        { "chaos_rise",        "RISE",     0.0f,  10.0f,   1.0f },
        { "chaos_mix",         "DRY/WET",  0.0f, 100.0f, 100.0f },
        { "chaos_out",         "OUTPUT", -12.0f,  12.0f,   0.0f },
        { "prefx_phaser_rate", "PH RATE",  0.0f,  10.0f,   2.2f },
        { "prefx_phaser_fb",   "PH RES",   0.0f,  10.0f,   5.5f },
        { "prefx_phaser_mix",  "PH MIX",   0.0f,  10.0f,   5.5f },
        { "prefx_flanger_rate","FL RATE",  0.0f,  10.0f,   1.8f },
        { "prefx_flanger_fb",  "FL FB",    0.0f,  10.0f,   5.0f },
        { "prefx_flanger_mix", "FL MIX",   0.0f,  10.0f,   4.5f }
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
        k.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 15);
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
            k.slider->setTooltip(k.label + ": " + tipForParam(k.paramId != nullptr ? k.paramId : "", k.label)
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
    juce::Component::SafePointer<Roots96AudioProcessorEditor> safeThis(this);
    irFileChooser->launchAsync(chooserFlags, [safeThis](const juce::FileChooser& fc) {
        if (safeThis == nullptr)
            return;
        const auto result = fc.getResult();
        if (result.existsAsFile()) {
            safeThis->audioProcessor.loadImpulseResponse(result);
            safeThis->repaint();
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
        if (chaosDrawerOpen)
            irDrawerOpen = false;
        layoutDrawers();
        repaint();
        return true;
    }

    if (irButtonRect.contains(pos)) {
        irDrawerOpen = !irDrawerOpen;
        if (irDrawerOpen)
            chaosDrawerOpen = false;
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
            if (chaosTabPreFxRect.contains(pos)) {
                chaosDrawerTab = 2;
                layoutDrawers();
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
            } else if (chaosDrawerTab == 1) {
                for (int i = 0; i < 3; ++i) {
                    if (tunerRefRects[static_cast<size_t>(i)].contains(pos)) {
                        tunerRefIdx = i;
                        repaint();
                        return true;
                    }
                }
            } else if (chaosDrawerTab == 2) {
                if (preFxPhaserEnRect.contains(pos)) {
                    setChoiceIndex("prefx_phaser_en", getChoiceIndex("prefx_phaser_en", 0) > 0 ? 0 : 1);
                    repaint();
                    return true;
                }
                if (preFxFlangerEnRect.contains(pos)) {
                    setChoiceIndex("prefx_flanger_en", getChoiceIndex("prefx_flanger_en", 0) > 0 ? 0 : 1);
                    repaint();
                    return true;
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
            setChoiceIndex("ir_en", getChoiceIndex("ir_en", 0) == 0 ? 1 : 0);
            repaint();
            return true;
        }
        if (postRevEnableRect.contains(pos)) {
            setChoiceIndex("postfx_rev_en", getChoiceIndex("postfx_rev_en", 0) == 0 ? 1 : 0);
            repaint();
            return true;
        }
        if (postShimEnableRect.contains(pos)) {
            setChoiceIndex("postfx_shimmer_en", getChoiceIndex("postfx_shimmer_en", 0) == 0 ? 1 : 0);
            repaint();
            return true;
        }
        if (postDlyEnableRect.contains(pos)) {
            setChoiceIndex("postfx_dly_en", getChoiceIndex("postfx_dly_en", 0) == 0 ? 1 : 0);
            repaint();
            return true;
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
        if (slot.combo == nullptr || slot.paramId == nullptr || !slot.bounds.contains(pos))
            continue;

        const int numItems = slot.combo->getNumItems();
        if (numItems <= 0)
            return;

        const juce::String paramId(slot.paramId);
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

    const float swW = 16.0f;
    const float swH = juce::jmin(28.0f, bounds.getHeight() - 8.0f);
    const juce::Rectangle<float> swRect(bounds.getX() + 5.0f,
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

    const juce::Rectangle<float> led(swRect.getRight() + 5.0f,
                                     bounds.getCentreY() - 3.5f,
                                     7.0f, 7.0f);
    g.setColour(isOn ? ledColour : juce::Colour(0xff34373f));
    g.fillEllipse(led);
    if (isOn) {
        g.setColour(ledColour.withAlpha(0.35f));
        g.fillEllipse(led.expanded(3.0f));
    }

    const float textX = led.getRight() + 6.0f;
    const float textW = juce::jmax(10.0f, bounds.getRight() - textX - 4.0f);
    const juce::Rectangle<int> labelRect(juce::roundToInt(textX),
                                         juce::roundToInt(bounds.getY() + 2.0f),
                                         juce::roundToInt(textW),
                                         juce::roundToInt(bounds.getHeight() * 0.48f));
    const juce::Rectangle<int> stateRect(juce::roundToInt(textX),
                                         juce::roundToInt(bounds.getCentreY() - 1.0f),
                                         juce::roundToInt(textW),
                                         juce::roundToInt(bounds.getHeight() * 0.42f));

    g.setColour(isOn ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
    g.drawFittedText(label, labelRect, juce::Justification::centredLeft, 1);

    g.setColour(isOn ? ledColour : juce::Colour(0xff7f8590));
    g.setFont(Roots96Ui::makePanelFont(7.8f, true));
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
    const int drawerW = 328;
    const int irVisibleW = juce::roundToInt(drawerW * irDrawerProgress);
    const int chaosVisibleW = juce::roundToInt(drawerW * chaosDrawerProgress);

    irDrawerRect = juce::Rectangle<int>(getWidth() - irVisibleW, 0, drawerW, getHeight());
    chaosDrawerRect = juce::Rectangle<int>(chaosVisibleW - drawerW, 0, drawerW, getHeight());

    const bool irActive = irDrawerProgress > 0.02f;
    const bool chaosActive = chaosDrawerProgress > 0.02f;
    const bool irShowControls = irDrawerProgress > 0.35f;
    const bool chaosShowChaos = chaosDrawerProgress > 0.35f && chaosDrawerTab == 0;
    const bool chaosShowPreFx = chaosDrawerProgress > 0.35f && chaosDrawerTab == 2;

    const bool showPresets = (!irActive || !presetPanelRect.intersects(irDrawerRect))
                             && (!chaosActive || !presetPanelRect.intersects(chaosDrawerRect));
    presetBox.setVisible(showPresets);
    applyPresetButton.setVisible(showPresets);
    savePresetButton.setVisible(showPresets);
    deletePresetButton.setVisible(showPresets);

    for (auto& k : knobs) {
        if (k.slider == nullptr)
            continue;
        const bool overlapsIr = irActive && k.bounds.intersects(irDrawerRect);
        const bool overlapsChaos = chaosActive && k.bounds.intersects(chaosDrawerRect);
        k.slider->setVisible(!overlapsIr && !overlapsChaos);
    }

    // Правая шторка (IR + POST-FX)
    {
        const int pad = 14;
        const int innerX = irDrawerRect.getX() + pad;
        const int innerW = drawerW - pad * 2;

        irCloseRect  = juce::Rectangle<int>(irDrawerRect.getRight() - 40, 14, 26, 26);
        irEnableRect = juce::Rectangle<int>(innerX, 52, innerW, 34);
        irLoadRect   = juce::Rectangle<int>(innerX, 134, (innerW - 8) / 2, 30);
        irClearRect  = juce::Rectangle<int>(irLoadRect.getRight() + 8, 134, (innerW - 8) / 2, 30);

        const int gridTop = 192;
        const int cellW = innerW / 2;
        const int cellH = 96;

        for (size_t i = 0; i < 2 && i < irKnobs.size(); ++i) {
            const int col = static_cast<int>(i % 2);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 4, gridTop + 16, cellW - 8, cellH - 20);
            irKnobs[i].bounds = r;
            if (irKnobs[i].slider) {
                irKnobs[i].slider->setBounds(r);
                irKnobs[i].slider->setVisible(irShowControls);
            }
        }

        const int postTop = gridTop + cellH + 10;
        const int swW = (innerW - 12) / 3;
        postRevEnableRect  = juce::Rectangle<int>(innerX, postTop, swW, 32);
        postShimEnableRect = juce::Rectangle<int>(innerX + swW + 6, postTop, swW, 32);
        postDlyEnableRect  = juce::Rectangle<int>(innerX + (swW + 6) * 2, postTop, swW, 32);

        const int postGridTop = postTop + 46;
        for (size_t i = 2; i < irKnobs.size(); ++i) {
            const size_t idx = i - 2;
            const int col = static_cast<int>(idx % 2);
            const int row = static_cast<int>(idx / 2);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 4,
                                                postGridTop + row * 94 + 16,
                                                cellW - 8, 74);
            irKnobs[i].bounds = r;
            if (irKnobs[i].slider) {
                irKnobs[i].slider->setBounds(r);
                irKnobs[i].slider->setVisible(irShowControls);
            }
        }
    }

    // Левая шторка (CHAOS / TUNER / PRE-FX)
    {
        const int pad = 14;
        const int innerX = chaosDrawerRect.getX() + pad;
        const int innerW = drawerW - pad * 2;

        chaosCloseRect    = juce::Rectangle<int>(chaosDrawerRect.getRight() - 40, 14, 26, 26);
        const int tabW = (innerW - 12) / 3;
        chaosTabChaosRect = juce::Rectangle<int>(innerX, 48, tabW, 28);
        chaosTabTunerRect = juce::Rectangle<int>(innerX + tabW + 6, 48, tabW, 28);
        chaosTabPreFxRect = juce::Rectangle<int>(innerX + (tabW + 6) * 2, 48, tabW, 28);

        chaosPresetRect = juce::Rectangle<int>(innerX, 86, innerW, 30);
        chaosEnableRect = juce::Rectangle<int>(innerX, 124, (innerW - 8) / 2, 36);
        chaosModeRect   = juce::Rectangle<int>(chaosEnableRect.getRight() + 8, 124, (innerW - 8) / 2, 36);

        const int octW = (innerW - 12) / 3;
        for (int i = 0; i < 3; ++i)
            chaosOctRects[static_cast<size_t>(i)] = juce::Rectangle<int>(innerX + i * (octW + 6), 168, octW, 30);

        const int gridTop = 216;
        const int cellW = innerW / 3;
        const int cellH = 122;
        for (size_t i = 0; i < 6 && i < chaosKnobs.size(); ++i) {
            const int col = static_cast<int>(i % 3);
            const int row = static_cast<int>(i / 3);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 3,
                                                gridTop + row * cellH + 18,
                                                cellW - 6, cellH - 22);
            chaosKnobs[i].bounds = r;
            if (chaosKnobs[i].slider) {
                chaosKnobs[i].slider->setBounds(r);
                chaosKnobs[i].slider->setVisible(chaosShowChaos);
            }
        }

        const int refW = (innerW - 12) / 3;
        for (int i = 0; i < 3; ++i)
            tunerRefRects[static_cast<size_t>(i)] = juce::Rectangle<int>(innerX + i * (refW + 6), 360, refW, 30);

        preFxPhaserEnRect  = juce::Rectangle<int>(innerX, 92, (innerW - 8) / 2, 36);
        preFxFlangerEnRect = juce::Rectangle<int>(preFxPhaserEnRect.getRight() + 8, 92, (innerW - 8) / 2, 36);
        const int preGridTop = 154;
        for (size_t i = 6; i < chaosKnobs.size(); ++i) {
            const size_t idx = i - 6;
            const int col = static_cast<int>(idx % 3);
            const int row = static_cast<int>(idx / 3);
            const auto r = juce::Rectangle<int>(innerX + col * cellW + 3,
                                                preGridTop + row * cellH + 18,
                                                cellW - 6, cellH - 22);
            chaosKnobs[i].bounds = r;
            if (chaosKnobs[i].slider) {
                chaosKnobs[i].slider->setBounds(r);
                chaosKnobs[i].slider->setVisible(chaosShowPreFx);
            }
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
    g.setFont(Roots96Ui::makePanelFont(12.0f, true));
    g.drawText("IR & POST-FX", irDrawerRect.getX() + 14, 16, 210, 22, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff1b1d23));
    g.fillRoundedRectangle(irCloseRect.toFloat(), 3.0f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(irCloseRect.toFloat(), 3.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.drawText("X", irCloseRect, juce::Justification::centred);

    const bool irOn = getChoiceIndex("ir_en", 0) > 0;
    drawToggleSwitch(g, irEnableRect.toFloat(), "CAB IR", irOn, accent);

    g.setColour(juce::Colour(0xff13151a));
    g.fillRoundedRectangle(static_cast<float>(irDrawerRect.getX() + 14), 94.0f,
                           static_cast<float>(irDrawerRect.getWidth() - 28), 32.0f, 3.0f);
    g.setColour(audioProcessor.hasImpulseResponse() ? accent : juce::Colour(0xff9c9587));
    g.setFont(Roots96Ui::makePanelFont(9.2f, true));
    g.drawFittedText(audioProcessor.getCurrentIrName(),
                     irDrawerRect.getX() + 20, 98, irDrawerRect.getWidth() - 40, 24,
                     juce::Justification::centredLeft, 1);

    auto drawBtn = [&](const juce::Rectangle<int>& r, const juce::String& txt, bool highlight) {
        g.setColour(highlight ? juce::Colour(0xff23262e) : juce::Colour(0xff16181e));
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(highlight ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
        g.setColour(highlight ? juce::Colour(0xfffff6e5) : juce::Colour(0xffd6cec0));
        g.setFont(Roots96Ui::makePanelFont(9.2f, true));
        g.drawText(txt, r, juce::Justification::centred);
    };

    drawBtn(irLoadRect, "LOAD .WAV", true);
    drawBtn(irClearRect, "CLEAR", false);

    drawToggleSwitch(g, postRevEnableRect.toFloat(), "ROOM", getChoiceIndex("postfx_rev_en", 0) > 0, accent);
    drawToggleSwitch(g, postShimEnableRect.toFloat(), "SHIM", getChoiceIndex("postfx_shimmer_en", 0) > 0, accent);
    drawToggleSwitch(g, postDlyEnableRect.toFloat(), "H-DLY", getChoiceIndex("postfx_dly_en", 0) > 0, accent);

    g.setFont(Roots96Ui::makePanelFont(9.0f, true));
    for (const auto& k : irKnobs) {
        if (k.slider && k.slider->isVisible()) {
            const auto lbl = k.bounds.withY(k.bounds.getY() - 16).withHeight(14);
            g.setColour(juce::Colour(0xffe6dfd0));
            g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
        }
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
    g.setFont(Roots96Ui::makePanelFont(12.0f, true));
    g.drawText("ROOTS CHAOS & PRE-FX", chaosDrawerRect.getX() + 14, 16, 230, 22, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff1b1d23));
    g.fillRoundedRectangle(chaosCloseRect.toFloat(), 3.0f);
    g.setColour(juce::Colour(0x36ffffff));
    g.drawRoundedRectangle(chaosCloseRect.toFloat(), 3.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5ebd6));
    g.drawText("X", chaosCloseRect, juce::Justification::centred);

    auto drawTab = [&](const juce::Rectangle<int>& r, const juce::String& txt, bool active) {
        g.setColour(active ? juce::Colour(0xff23262e) : juce::Colour(0xff14161b));
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(active ? accent.withAlpha(0.85f) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);
        g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffb8b0a2));
        g.setFont(Roots96Ui::makePanelFont(9.2f, true));
        g.drawText(txt, r, juce::Justification::centred);
    };

    drawTab(chaosTabChaosRect, "CHAOS", chaosDrawerTab == 0);
    drawTab(chaosTabTunerRect, "TUNER", chaosDrawerTab == 1);
    drawTab(chaosTabPreFxRect, "PRE-FX", chaosDrawerTab == 2);

    if (chaosDrawerTab == 0) {
        const auto& presets = getChaosPresets();
        const int safeIdx = juce::jlimit(0, static_cast<int>(presets.size()) - 1, chaosPresetIndex);
        const auto& pr = presets[static_cast<size_t>(safeIdx)];
        g.setColour(juce::Colour(0xff15171c));
        g.fillRoundedRectangle(chaosPresetRect.toFloat(), 3.0f);
        g.setColour(juce::Colour(0x44ffffff));
        g.drawRoundedRectangle(chaosPresetRect.toFloat(), 3.0f, 1.0f);
        g.setColour(juce::Colour(0xfffff6e5));
        g.setFont(Roots96Ui::makePanelFont(9.2f, true));
        g.drawText("PRESET: " + juce::String(pr.name), chaosPresetRect.reduced(8, 0), juce::Justification::centredLeft);

        drawToggleSwitch(g, chaosEnableRect.toFloat(), "CHAOS", getChoiceIndex("chaos_en", 0) > 0, accent);

        g.setColour(juce::Colour(0xff15171c));
        g.fillRoundedRectangle(chaosModeRect.toFloat(), 3.0f);
        g.setColour(chaosMomentaryMode ? juce::Colour(0x66ffffff) : juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(chaosModeRect.toFloat(), 3.0f, 1.0f);
        g.setColour(chaosMomentaryMode ? juce::Colour(0xfffff6e5) : juce::Colour(0xffe6dfd0));
        g.setFont(Roots96Ui::makePanelFont(9.2f, true));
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
            g.setFont(Roots96Ui::makePanelFont(9.2f, true));
            g.drawText(octLabels[i], r, juce::Justification::centred);
        }

        g.setFont(Roots96Ui::makePanelFont(9.0f, true));
        for (size_t i = 0; i < 6 && i < chaosKnobs.size(); ++i) {
            const auto& k = chaosKnobs[i];
            if (k.slider && k.slider->isVisible()) {
                const auto lbl = k.bounds.withY(k.bounds.getY() - 16).withHeight(14);
                g.setColour(juce::Colour(0xffe6dfd0));
                g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
            }
        }
    } else if (chaosDrawerTab == 1) {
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

        const float clampedNorm = juce::jlimit(0.0f, 1.0f, (smoothedCents + 50.0f) / 100.0f);
        const float markerX = bar.getX() + clampedNorm * bar.getWidth();
        const bool inTune = detectedHz > 1.0f && std::abs(smoothedCents) < 4.0f;

        g.setColour(juce::Colour(0x55ffffff));
        g.drawVerticalLine(juce::roundToInt(bar.getCentreX()),
                           juce::roundToInt(bar.getY()),
                           juce::roundToInt(bar.getBottom()));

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
            g.setFont(Roots96Ui::makePanelFont(9.2f, true));
            g.drawText(refLabels[i], r, juce::Justification::centred);
        }
    } else {
        drawToggleSwitch(g, preFxPhaserEnRect.toFloat(), "PHASER", getChoiceIndex("prefx_phaser_en", 0) > 0, accent);
        drawToggleSwitch(g, preFxFlangerEnRect.toFloat(), "FLANGER", getChoiceIndex("prefx_flanger_en", 0) > 0, accent);

        g.setColour(juce::Colour(0xff9c9587));
        g.setFont(Roots96Ui::makePanelFont(8.8f, true));
        g.drawText(u8("BORLAND PRE-FX (PHASER + FLANGER)"), chaosDrawerRect.getX() + 14, 134,
                   chaosDrawerRect.getWidth() - 28, 16, juce::Justification::centredLeft);

        g.setFont(Roots96Ui::makePanelFont(9.0f, true));
        for (size_t i = 6; i < chaosKnobs.size(); ++i) {
            const auto& k = chaosKnobs[i];
            if (k.slider && k.slider->isVisible()) {
                const auto lbl = k.bounds.withY(k.bounds.getY() - 16).withHeight(14);
                g.setColour(juce::Colour(0xffe6dfd0));
                g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
            }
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
            if (c.combo != nullptr && c.paramId != nullptr && juce::String(c.paramId) == "boost_char")
                return c.combo->getText();
        }
        return {};
    }();
    const juce::Colour boostLedColour = powerOn
                                          ? getBoostCharColour(boostCharText, ledAccent)
                                          : juce::Colour(0xff6b707a);

    const bool irActive = irDrawerProgress > 0.02f;
    const bool chaosActive = chaosDrawerProgress > 0.02f;

    auto drawDarkWoodPlate = [&](const juce::Rectangle<int>& rect, float woodOpacity, float) {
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

        if (!toggles.empty())
            drawToggleSwitch(g, toggles[0].bounds.toFloat(), "PWR", powerOn, ledAccent);

        for (const auto& c : choices) {
            if (c.combo == nullptr || c.paramId == nullptr)
                continue;
            const auto r = c.bounds.toFloat();
            const int idx = c.combo->getSelectedItemIndex();
            const juce::String pid(c.paramId);
            const bool isToggle = isToggleEffectParam(pid);

            if (isToggle) {
                const bool active = idx > 0;
                const juce::Colour led = (pid == "boost_en") ? boostLedColour : ledAccent;
                drawToggleSwitch(g, r, c.label, active, led);
                if (pid == "boost_en" && active) {
                    g.setColour(boostLedColour.withAlpha(0.32f));
                    g.drawRoundedRectangle(r.expanded(1.0f), 2.5f, 1.4f);
                }
            } else {
                const bool isChannel = pid == "channel";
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
            || (chaosActive && k.bounds.intersects(chaosDrawerRect)))
            continue;
        const auto lbl = k.bounds.withY(k.bounds.getY() - 18).withHeight(14);
        g.setColour(juce::Colour(0xffe6dfd0));
        g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
    }

    if (irActive || chaosActive) {
        g.setColour(juce::Colours::black.withAlpha(0.50f * juce::jmax(irDrawerProgress, chaosDrawerProgress)));
        g.fillRect(getLocalBounds());
    }

    paintChaosDrawer(g, ledAccent);
    paintIrDrawer(g, ledAccent);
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
```[cite: 1, 2]

---

### 2. `PluginProcessor.cpp`
Что исправлено:
* В `copyTunerSamples` добавлена безопасная нормализация индекса по модулю `ringSize` и `std::memory_order_acquire`[cite: 3].
* В `processBlock` при записи в `tunerRing` добавлена проверка границ `wr` (`if (wr < 0 || wr >= ringSize) wr = 0;`) и `std::memory_order_acquire`/`release`[cite: 3].

```cpp
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr int kChaosMask = 16384 - 1;

float softSat(float x) noexcept {
    return std::tanh(x);
}

template <size_t N>
float readInterp(const std::array<float, N>& buf, float readPos) noexcept {
    constexpr int mask = static_cast<int>(N) - 1;
    const int i0 = static_cast<int>(std::floor(readPos));
    const float frac = readPos - static_cast<float>(i0);
    const float s0 = buf[static_cast<size_t>(i0 & mask)];
    const float s1 = buf[static_cast<size_t>((i0 + 1) & mask)];
    return s0 + (s1 - s0) * frac;
}
} // namespace

Roots96AudioProcessor::Roots96AudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", buildParameterLayout()) {}

Roots96AudioProcessor::~Roots96AudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout Roots96AudioProcessor::buildParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto add010 = [&](const char* id, const char* name, float defVal) {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id, 1}, name,
            juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), defVal));
    };

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"power", 1}, "POWER", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"channel", 1}, "CHANNEL", juce::StringArray{"JUNGLE", "RAGE", "THALL"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_en", 1}, "BOOST", juce::StringArray{"OFF", "ON"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_char", 1}, "BOOST CHAR",
        juce::StringArray{"PRECISION", "TS", "GRIND", "BRUTAL", "FUZZ"}, 3));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"atk_step", 1}, "ATTACK",
        juce::StringArray{"SOFT", "MED", "TIGHT", "RAZOR", "THALL"}, 2));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"wah_en", 1}, "AUTO-WAH", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"oct_en", 1}, "SUB OCT", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ps_en", 1}, "PITCH", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"thall_en", 1}, "THALL MODE", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"boost_fuzz", 1}, "BOOST FUZZ", juce::StringArray{"OFF", "ON"}, 0));

    add010("input_trim", "INPUT TRIM", 5.0f);
    add010("preamp_gain", "GAIN", 6.5f);
    add010("headroom", "HEADROOM", 4.5f);
    add010("grind", "GRIND", 6.5f);
    add010("thump", "THUMP", 6.0f);
    add010("bite", "BITE", 5.5f);
    add010("clank", "CLANK", 5.0f);
    add010("mid_roar", "MID ROAR", 4.5f);
    add010("tight", "TIGHT", 5.5f);
    add010("amp_sag", "SAG", 4.5f);
    add010("air", "AIR", 4.5f);
    add010("output", "OUTPUT", 5.5f);

    add010("bass", "BASS", 6.0f);
    add010("mid", "MID", 4.0f);
    add010("treble", "TREBLE", 6.0f);
    add010("presence", "PRESENCE", 6.0f);
    add010("low_mid_cut", "LOW MID CUT", 5.5f);
    add010("gate_thr", "GATE THR", 3.5f);
    add010("gate_rel", "GATE REL", 2.5f);

    add010("boost_drv", "BOOST DRV", 4.0f);
    add010("boost_lvl", "BOOST LVL", 4.5f);
    add010("boost_tone", "BOOST TONE", 10.0f);
    add010("wah_sens", "WAH SENS", 6.5f);
    add010("wah_peak", "WAH PEAK", 7.0f);
    add010("wah_mix", "WAH MIX", 8.0f);
    add010("ps_sens", "PS SENS", 7.0f);
    add010("ps_depth", "PS DEPTH", 6.5f);

    // Pre-FX (Borland Phaser & Flanger)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"prefx_phaser_en", 1}, "PHASER", juce::StringArray{"OFF", "ON"}, 0));
    add010("prefx_phaser_rate", "PHASER RATE", 2.2f);
    add010("prefx_phaser_depth", "PHASER DEPTH", 6.5f);
    add010("prefx_phaser_fb", "PHASER RES", 5.5f);
    add010("prefx_phaser_mix", "PHASER MIX", 5.5f);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"prefx_flanger_en", 1}, "FLANGER", juce::StringArray{"OFF", "ON"}, 0));
    add010("prefx_flanger_rate", "FLANGER RATE", 1.8f);
    add010("prefx_flanger_depth", "FLANGER DEPTH", 6.0f);
    add010("prefx_flanger_fb", "FLANGER FB", 5.0f);
    add010("prefx_flanger_mix", "FLANGER MIX", 4.5f);

    // Chaos & Tuner
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chaos_en", 1}, "CHAOS", juce::StringArray{"OFF", "ON"}, 0));
    add010("chaos_panic", "CHAOS PANIC", 0.0f);
    add010("chaos_amount", "CHAOS AMT", 0.0f);
    add010("chaos_speed", "CHAOS SPD", 2.5f);
    add010("chaos_rise", "CHAOS RISE", 1.0f);
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chaos_oct", 1}, "CHAOS OCT", juce::StringArray{"OFF", "+1 OCT", "+2 OCT"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_mix", 1}, "CHAOS MIX",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"chaos_out", 1}, "CHAOS OUT",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));

    // IR Loader
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ir_en", 1}, "IR CAB", juce::StringArray{"OFF", "ON"}, 0));
    add010("ir_mix", "IR MIX", 10.0f);
    add010("ir_trim", "IR TRIM", 5.0f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_hpf", 1}, "IR HPF",
        juce::NormalisableRange<float>(20.0f, 400.0f, 1.0f), 75.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"ir_lpf", 1}, "IR LPF",
        juce::NormalisableRange<float>(2500.0f, 18000.0f, 10.0f), 11500.0f));

    // Post-FX (Room Reverb + Shimmer + Stereo H-Delay)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"postfx_rev_en", 1}, "ROOM REVERB", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"postfx_shimmer_en", 1}, "SHIMMER", juce::StringArray{"OFF", "ON"}, 0));
    add010("postfx_rev_size", "ROOM SIZE", 5.5f);
    add010("postfx_rev_decay", "ROOM DECAY", 5.0f);
    add010("postfx_rev_damp", "ROOM DAMP", 5.5f);
    add010("postfx_rev_mix", "ROOM MIX", 2.5f);
    add010("postfx_shimmer_mix", "SHIMMER MIX", 3.5f);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"postfx_dly_en", 1}, "H-DELAY", juce::StringArray{"OFF", "ON"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"postfx_dly_time", 1}, "DELAY TIME MS",
        juce::NormalisableRange<float>(40.0f, 1200.0f, 1.0f, 0.5f), 380.0f));
    add010("postfx_dly_fb", "DELAY FEEDBACK", 4.2f);
    add010("postfx_dly_analog", "H-DELAY ANALOG", 5.0f);
    add010("postfx_dly_spread", "H-DELAY SPREAD", 6.5f);
    add010("postfx_dly_mix", "DELAY MIX", 2.8f);

    return { params.begin(), params.end() };
}

void Roots96AudioProcessor::resetDspState() {
    preFxState = PreFxState {};
    postFxState = PostFxState {};
    chaosPhase = 0.0f;
    chaosEnv = 0.0f;
    chaosPitchPhase = 0.0f;
    chaosDelayL.fill(0.0f);
    chaosDelayR.fill(0.0f);
    chaosDelayWr = 0;
    gateEnv = 0.0f;
    wahEnv = 0.0f;
    wahBpL = wahBpR = 0.0f;
    wahLpL = wahLpR = 0.0f;
    ampLpL = ampLpR = 0.0f;
    ampHpL = ampHpR = 0.0f;
}

void Roots96AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate = sampleRate > 1000.0 ? sampleRate : 48000.0;
    currentBlockSize = juce::jmax(1, samplesPerBlock);

    juce::dsp::ProcessSpec spec { currentSampleRate, static_cast<juce::uint32>(currentBlockSize), 2 };
    inputGain.prepare(spec);
    outputGain.prepare(spec);
    inputGain.setRampDurationSeconds(0.02);
    outputGain.setRampDurationSeconds(0.02);

    resetDspState();
}

void Roots96AudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool Roots96AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& mainIn = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;
    return mainIn == mainOut && (mainIn == juce::AudioChannelSet::mono()
                                 || mainIn == juce::AudioChannelSet::stereo());
}
#endif

void Roots96AudioProcessor::loadImpulseResponse(const juce::File& file) {
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr)
        return;

    const int maxLen = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, 131072));
    if (maxLen <= 0)
        return;

    juce::AudioBuffer<float> tmp(static_cast<int>(reader->numChannels), maxLen);
    reader->read(&tmp, 0, maxLen, 0, true, true);

    std::vector<float> bufL(static_cast<size_t>(maxLen), 0.0f);
    std::vector<float> bufR(static_cast<size_t>(maxLen), 0.0f);
    const float* l = tmp.getReadPointer(0);
    const float* r = tmp.getNumChannels() > 1 ? tmp.getReadPointer(1) : l;

    float peak = 1.0e-4f;
    for (int i = 0; i < maxLen; ++i) {
        bufL[static_cast<size_t>(i)] = l[i];
        bufR[static_cast<size_t>(i)] = r[i];
        peak = std::max(peak, std::max(std::abs(l[i]), std::abs(r[i])));
    }
    const float scale = 0.85f / peak;
    for (int i = 0; i < maxLen; ++i) {
        bufL[static_cast<size_t>(i)] *= scale;
        bufR[static_cast<size_t>(i)] *= scale;
    }

    {
        const juce::SpinLock::ScopedLockType lock(irLock);
        irBufferL = std::move(bufL);
        irBufferR = std::move(bufR);
        irReadPos = 0;
        currentIrName = file.getFileName();
        irLoaded.store(true);
    }
}

void Roots96AudioProcessor::clearImpulseResponse() {
    const juce::SpinLock::ScopedLockType lock(irLock);
    irBufferL.clear();
    irBufferR.clear();
    irReadPos = 0;
    currentIrName = "NO IR LOADED";
    irLoaded.store(false);
}

bool Roots96AudioProcessor::hasImpulseResponse() const noexcept {
    return irLoaded.load();
}

juce::String Roots96AudioProcessor::getCurrentIrName() const {
    const juce::SpinLock::ScopedLockType lock(irLock);
    return currentIrName;
}

void Roots96AudioProcessor::copyTunerSamples(float* dest, int numSamples) const noexcept {
    if (dest == nullptr || numSamples <= 0)
        return;

    const int ringSize = static_cast<int>(tunerRing.size());
    const int n = juce::jmin(numSamples, ringSize);
    const int wr = tunerWritePos.load(std::memory_order_acquire);

    for (int i = 0; i < n; ++i) {
        int idx = (wr - n + i) % ringSize;
        if (idx < 0)
            idx += ringSize;
        dest[i] = tunerRing[static_cast<size_t>(idx)];
    }
}

void Roots96AudioProcessor::applyPreFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const bool phaserOn = loadF("prefx_phaser_en", 0.0f) >= 0.5f;
    const bool flangerOn = loadF("prefx_flanger_en", 0.0f) >= 0.5f;
    if (!phaserOn && !flangerOn)
        return;

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);

    const float pRate  = 0.12f + std::pow(juce::jlimit(0.0f, 1.0f, loadF("prefx_phaser_rate", 2.2f) * 0.1f), 1.6f) * 4.5f;
    const float pDepth = juce::jlimit(0.0f, 1.0f, loadF("prefx_phaser_depth", 6.5f) * 0.1f);
    const float pFb    = juce::jlimit(0.0f, 0.82f, loadF("prefx_phaser_fb", 5.5f) * 0.082f);
    const float pMix   = juce::jlimit(0.0f, 1.0f, loadF("prefx_phaser_mix", 5.5f) * 0.1f);

    const float fRate  = 0.08f + std::pow(juce::jlimit(0.0f, 1.0f, loadF("prefx_flanger_rate", 1.8f) * 0.1f), 1.5f) * 3.8f;
    const float fDepth = juce::jlimit(0.0f, 1.0f, loadF("prefx_flanger_depth", 6.0f) * 0.1f);
    const float fFb    = juce::jlimit(0.0f, 0.85f, loadF("prefx_flanger_fb", 5.0f) * 0.085f);
    const float fMix   = juce::jlimit(0.0f, 1.0f, loadF("prefx_flanger_mix", 4.5f) * 0.1f);

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    auto& st = preFxState;

    auto stepAllpass = [](float in, float coeff, float& z) noexcept {
        const float y = -coeff * in + z;
        z = in + coeff * y + 1.0e-18f;
        return y;
    };

    for (int i = 0; i < numSamples; ++i) {
        float xL = ch0[i];
        float xR = ch1 != nullptr ? ch1[i] : xL;

        if (phaserOn) {
            st.phaserPhase += pRate / sr;
            if (st.phaserPhase >= 1.0f) st.phaserPhase -= 1.0f;
            const float lfoL = 0.5f + 0.5f * std::sin(2.0f * kPi * st.phaserPhase);
            const float lfoR = 0.5f + 0.5f * std::sin(2.0f * kPi * st.phaserPhase + 0.55f);

            const float fL = 180.0f * std::pow(14.0f, lfoL * pDepth);
            const float fR = 180.0f * std::pow(14.0f, lfoR * pDepth);
            const float tL = std::tan(kPi * std::min(fL, sr * 0.42f) / sr);
            const float tR = std::tan(kPi * std::min(fR, sr * 0.42f) / sr);
            const float cL = (tL - 1.0f) / (tL + 1.0f);
            const float cR = (tR - 1.0f) / (tR + 1.0f);

            float yL = softSat(xL + st.phaserFbL * pFb);
            float yR = softSat(xR + st.phaserFbR * pFb);
            for (int k = 0; k < 6; ++k) {
                yL = stepAllpass(yL, cL, st.phaserApL[static_cast<size_t>(k)]);
                yR = stepAllpass(yR, cR, st.phaserApR[static_cast<size_t>(k)]);
            }
            st.phaserFbL = yL;
            st.phaserFbR = yR;

            xL = xL * (1.0f - pMix) + yL * pMix;
            xR = xR * (1.0f - pMix) + yR * pMix;
        }

        if (flangerOn) {
            st.flangerPhase += fRate / sr;
            if (st.flangerPhase >= 1.0f) st.flangerPhase -= 1.0f;
            const float lfoL = 0.5f + 0.5f * std::sin(2.0f * kPi * st.flangerPhase);
            const float lfoR = 0.5f + 0.5f * std::sin(2.0f * kPi * st.flangerPhase + 0.35f);

            const float baseSamp = 0.0014f * sr;
            const float modSamp  = 0.0046f * sr * fDepth;
            const float dL = juce::jlimit(2.0f, static_cast<float>(PreFxState::kDelayBufSize - 4), baseSamp + lfoL * modSamp);
            const float dR = juce::jlimit(2.0f, static_cast<float>(PreFxState::kDelayBufSize - 4), baseSamp + lfoR * modSamp);

            st.flangerBufL[static_cast<size_t>(st.flangerWr)] = softSat(xL + st.flangerFbL * fFb);
            st.flangerBufR[static_cast<size_t>(st.flangerWr)] = softSat(xR + st.flangerFbR * fFb);

            auto readFl = [&](const std::array<float, PreFxState::kDelayBufSize>& buf, float d) noexcept {
                const int i0 = static_cast<int>(d);
                const float frac = d - static_cast<float>(i0);
                const float s0 = buf[static_cast<size_t>((st.flangerWr - i0) & PreFxState::kDelayMask)];
                const float s1 = buf[static_cast<size_t>((st.flangerWr - i0 - 1) & PreFxState::kDelayMask)];
                return s0 + (s1 - s0) * frac;
            };

            const float fOutL = readFl(st.flangerBufL, dL);
            const float fOutR = readFl(st.flangerBufR, dR);
            st.flangerFbL = fOutL;
            st.flangerFbR = fOutR;
            st.flangerWr = (st.flangerWr + 1) & PreFxState::kDelayMask;

            xL = xL * (1.0f - fMix) + fOutL * fMix;
            xR = xR * (1.0f - fMix) + fOutR * fMix;
        }

        ch0[i] = xL;
        if (ch1 != nullptr)
            ch1[i] = xR;
    }
}

void Roots96AudioProcessor::applyChaosStage(juce::AudioBuffer<float>& buffer) {
    auto* chaosRaw = apvts.getRawParameterValue("chaos_en");
    if (chaosRaw == nullptr || chaosRaw->load() < 0.5f)
        return;

    const float amt = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("chaos_amount") ? apvts.getRawParameterValue("chaos_amount")->load() : 0.0f) * 0.1f);
    const float spd = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("chaos_speed") ? apvts.getRawParameterValue("chaos_speed")->load() : 2.5f) * 0.1f);
    const float mix = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("chaos_mix") ? apvts.getRawParameterValue("chaos_mix")->load() : 100.0f) * 0.01f);
    const float outDb = apvts.getRawParameterValue("chaos_out") ? apvts.getRawParameterValue("chaos_out")->load() : 0.0f;
    const float outGain = juce::Decibels::decibelsToGain(outDb);
    const int octMode = apvts.getRawParameterValue("chaos_oct") ? juce::roundToInt(apvts.getRawParameterValue("chaos_oct")->load()) : 0;

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);
    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    const float pitchRatio = octMode == 2 ? 4.0f : (octMode == 1 ? 2.0f : 1.0f);

    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const float dryL = ch0[i];
        const float dryR = ch1 != nullptr ? ch1[i] : dryL;
        const float envIn = std::max(std::abs(dryL), std::abs(dryR));
        chaosEnv = chaosEnv * 0.999f + envIn * 0.001f;

        chaosPhase += (0.5f + spd * 14.0f) / sr;
        if (chaosPhase >= 1.0f) chaosPhase -= 1.0f;

        chaosDelayL[static_cast<size_t>(chaosDelayWr)] = dryL;
        chaosDelayR[static_cast<size_t>(chaosDelayWr)] = dryR;

        const float mod = std::sin(2.0f * kPi * chaosPhase) * amt * 450.0f;
        const float dL = readInterp(chaosDelayL, static_cast<float>(chaosDelayWr) - (180.0f + mod));
        const float dR = readInterp(chaosDelayR, static_cast<float>(chaosDelayWr) - (220.0f - mod));

        float wetL = softSat((dryL * 0.6f + dL * 0.8f) * (1.0f + amt * 2.5f));
        float wetR = softSat((dryR * 0.6f + dR * 0.8f) * (1.0f + amt * 2.5f));

        if (octMode > 0) {
            chaosPitchPhase += (pitchRatio - 1.0f) / 1024.0f;
            while (chaosPitchPhase >= 1.0f) chaosPitchPhase -= 1.0f;
            const float pTap = readInterp(chaosDelayL, static_cast<float>(chaosDelayWr) - chaosPitchPhase * 1024.0f);
            wetL += pTap * 0.35f * chaosEnv * 4.0f;
            wetR += pTap * 0.35f * chaosEnv * 4.0f;
        }

        chaosDelayWr = (chaosDelayWr + 1) & kChaosMask;

        ch0[i] = (dryL * (1.0f - mix) + wetL * mix) * outGain;
        if (ch1 != nullptr)
            ch1[i] = (dryR * (1.0f - mix) + wetR * mix) * outGain;
    }
}

void Roots96AudioProcessor::applyIrStage(juce::AudioBuffer<float>& buffer) {
    auto* irEn = apvts.getRawParameterValue("ir_en");
    if (irEn == nullptr || irEn->load() < 0.5f || !irLoaded.load())
        return;

    const float mix = juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("ir_mix") ? apvts.getRawParameterValue("ir_mix")->load() : 10.0f) * 0.1f);
    const float trim = 0.25f + juce::jlimit(0.0f, 1.0f, (apvts.getRawParameterValue("ir_trim") ? apvts.getRawParameterValue("ir_trim")->load() : 5.0f) * 0.1f) * 1.5f;

    const juce::SpinLock::ScopedLockType lock(irLock);
    const int irLen = static_cast<int>(irBufferL.size());
    if (irLen <= 0)
        return;

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const float dryL = ch0[i];
        const float dryR = ch1 != nullptr ? ch1[i] : dryL;

        const float irL = irBufferL[static_cast<size_t>(irReadPos)] * trim;
        const float irR = irBufferR[static_cast<size_t>(irReadPos)] * trim;
        irReadPos = (irReadPos + 1) % irLen;

        const float cabL = dryL * 0.55f + irL * 0.65f;
        const float cabR = dryR * 0.55f + irR * 0.65f;

        ch0[i] = dryL * (1.0f - mix) + cabL * mix;
        if (ch1 != nullptr)
            ch1[i] = dryR * (1.0f - mix) + cabR * mix;
    }
}

void Roots96AudioProcessor::applyPostFxStage(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const bool revOn     = loadF("postfx_rev_en", 0.0f) >= 0.5f;
    const bool shimmerOn = loadF("postfx_shimmer_en", 0.0f) >= 0.5f;
    const bool dlyOn     = loadF("postfx_dly_en", 0.0f) >= 0.5f;
    if (!revOn && !dlyOn)
        return;

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);

    const float revSize    = 0.65f + juce::jlimit(0.0f, 1.0f, loadF("postfx_rev_size", 5.5f) * 0.1f) * 0.75f;
    const float revDecay   = 0.45f + juce::jlimit(0.0f, 1.0f, loadF("postfx_rev_decay", 5.0f) * 0.1f) * 0.42f;
    const float revDamp    = juce::jlimit(0.0f, 0.85f, loadF("postfx_rev_damp", 5.5f) * 0.085f);
    const float revMix     = juce::jlimit(0.0f, 0.85f, loadF("postfx_rev_mix", 2.5f) * 0.085f);
    const float shimMix    = juce::jlimit(0.0f, 0.9f, loadF("postfx_shimmer_mix", 3.5f) * 0.09f);

    const float dlyMs      = juce::jlimit(40.0f, 1200.0f, loadF("postfx_dly_time", 380.0f));
    const float dlyFb      = juce::jlimit(0.0f, 0.86f, loadF("postfx_dly_fb", 4.2f) * 0.086f);
    const float dlyAnalog  = juce::jlimit(0.0f, 1.0f, loadF("postfx_dly_analog", 5.0f) * 0.1f);
    const float dlySpread  = juce::jlimit(0.0f, 1.0f, loadF("postfx_dly_spread", 6.5f) * 0.1f);
    const float dlyMix     = juce::jlimit(0.0f, 0.85f, loadF("postfx_dly_mix", 2.8f) * 0.085f);

    const float dlyLpC = std::exp(-2.0f * kPi * (5800.0f - dlyAnalog * 2600.0f) / sr);
    const float dlyHpC = std::exp(-2.0f * kPi * (140.0f + dlyAnalog * 90.0f) / sr);
    const float shimLpC = std::exp(-2.0f * kPi * 6400.0f / sr);

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    auto& st = postFxState;

    constexpr int shimWin = 2048;
    const float shimRate = (1.0f - 2.0f) / static_cast<float>(shimWin);

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = ch0[i];
        const float dryR = ch1 != nullptr ? ch1[i] : dryL;

        float revOutL = 0.0f;
        float revOutR = 0.0f;
        if (revOn) {
            float sumL = 0.0f;
            float sumR = 0.0f;
            for (int k = 0; k < 4; ++k) {
                const int lenL = juce::jlimit(64, 2000, static_cast<int>(PostFxState::kCombLenL[static_cast<size_t>(k)] * revSize));
                const int lenR = juce::jlimit(64, 2000, static_cast<int>(PostFxState::kCombLenR[static_cast<size_t>(k)] * revSize));

                const int rIdxL = (st.combIdxL[static_cast<size_t>(k)] - lenL + 2048) & 2047;
                const int rIdxR = (st.combIdxR[static_cast<size_t>(k)] - lenR + 2048) & 2047;

                const float cOutL = st.combL[static_cast<size_t>(k)][static_cast<size_t>(rIdxL)];
                const float cOutR = st.combR[static_cast<size_t>(k)][static_cast<size_t>(rIdxR)];

                st.revLpL = st.revLpL * revDamp + cOutL * (1.0f - revDamp);
                st.revLpR = st.revLpR * revDamp + cOutR * (1.0f - revDamp);

                st.combL[static_cast<size_t>(k)][static_cast<size_t>(st.combIdxL[static_cast<size_t>(k)])] = dryL + st.revLpL * revDecay;
                st.combR[static_cast<size_t>(k)][static_cast<size_t>(st.combIdxR[static_cast<size_t>(k)])] = dryR + st.revLpR * revDecay;

                st.combIdxL[static_cast<size_t>(k)] = (st.combIdxL[static_cast<size_t>(k)] + 1) & 2047;
                st.combIdxR[static_cast<size_t>(k)] = (st.combIdxR[static_cast<size_t>(k)] + 1) & 2047;

                sumL += cOutL;
                sumR += cOutR;
            }

            float shimL = 0.0f;
            float shimR = 0.0f;
            if (shimmerOn) {
                st.shimBufL[static_cast<size_t>(st.shimWr)] = sumL * 0.25f;
                st.shimBufR[static_cast<size_t>(st.shimWr)] = sumR * 0.25f;

                const float ph1 = st.shimPhase;
                float ph2 = ph1 + 0.5f;
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                const float w1 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph1));
                const float w2 = 0.5f * (1.0f - std::cos(2.0f * kPi * ph2));

                const float sL = readInterp(st.shimBufL, static_cast<float>(st.shimWr) - ph1 * shimWin) * w1
                               + readInterp(st.shimBufL, static_cast<float>(st.shimWr) - ph2 * shimWin) * w2;
                const float sR = readInterp(st.shimBufR, static_cast<float>(st.shimWr) - ph1 * shimWin) * w1
                               + readInterp(st.shimBufR, static_cast<float>(st.shimWr) - ph2 * shimWin) * w2;

                st.shimLpL = st.shimLpL * shimLpC + sL * (1.0f - shimLpC);
                st.shimLpR = st.shimLpR * shimLpC + sR * (1.0f - shimLpC);
                shimL = st.shimLpL * shimMix;
                shimR = st.shimLpR * shimMix;

                st.shimPhase += shimRate;
                while (st.shimPhase < 0.0f) st.shimPhase += 1.0f;
                while (st.shimPhase >= 1.0f) st.shimPhase -= 1.0f;
                st.shimWr = (st.shimWr + 1) & PostFxState::kShimmerMask;
            }

            revOutL = sumL * 0.28f + shimL;
            revOutR = sumR * 0.28f + shimR;
        }

        float dlyOutL = 0.0f;
        float dlyOutR = 0.0f;
        if (dlyOn) {
            st.dlyModPhase += (0.45f + dlyAnalog * 1.1f) / sr;
            if (st.dlyModPhase >= 1.0f) st.dlyModPhase -= 1.0f;
            const float wobble = std::sin(2.0f * kPi * st.dlyModPhase) * dlyAnalog * 18.0f;

            const float baseSamp = (dlyMs * 0.001f) * sr;
            const float dSampL = juce::jlimit(16.0f, static_cast<float>(PostFxState::kDelayBufSize - 8), baseSamp + wobble);
            const float dSampR = juce::jlimit(16.0f, static_cast<float>(PostFxState::kDelayBufSize - 8),
                                              baseSamp * (1.0f + 0.25f * dlySpread) - wobble);

            auto readDly = [&](const std::array<float, PostFxState::kDelayBufSize>& buf, float d) noexcept {
                const int i0 = static_cast<int>(d);
                const float frac = d - static_cast<float>(i0);
                const float s0 = buf[static_cast<size_t>((st.dlyWr - i0) & PostFxState::kDelayMask)];
                const float s1 = buf[static_cast<size_t>((st.dlyWr - i0 - 1) & PostFxState::kDelayMask)];
                return s0 + (s1 - s0) * frac;
            };

            float tapL = readDly(st.dlyL, dSampL);
            float tapR = readDly(st.dlyR, dSampR);

            st.dlyHpL = st.dlyHpL * dlyHpC + tapL * (1.0f - dlyHpC);
            st.dlyHpR = st.dlyHpR * dlyHpC + tapR * (1.0f - dlyHpC);
            tapL -= st.dlyHpL;
            tapR -= st.dlyHpR;

            st.dlyLpL = st.dlyLpL * dlyLpC + tapL * (1.0f - dlyLpC);
            st.dlyLpR = st.dlyLpR * dlyLpC + tapR * (1.0f - dlyLpC);
            tapL = softSat(st.dlyLpL * (1.0f + dlyAnalog * 0.45f));
            tapR = softSat(st.dlyLpR * (1.0f + dlyAnalog * 0.45f));

            const float cross = 0.22f * dlySpread;
            const float fbInL = dryL + (tapL * (1.0f - cross) + tapR * cross) * dlyFb;
            const float fbInR = dryR + (tapR * (1.0f - cross) + tapL * cross) * dlyFb;

            st.dlyL[static_cast<size_t>(st.dlyWr)] = fbInL;
            st.dlyR[static_cast<size_t>(st.dlyWr)] = fbInR;
            st.dlyWr = (st.dlyWr + 1) & PostFxState::kDelayMask;

            const float mid = 0.5f * (tapL + tapR);
            const float side = 0.5f * (tapL - tapR) * (0.4f + dlySpread * 1.1f);
            dlyOutL = mid + side;
            dlyOutR = mid - side;
        }

        const float outL = dryL + revOutL * revMix + dlyOutL * dlyMix;
        const float outR = dryR + revOutR * revMix + dlyOutR * dlyMix;
        ch0[i] = std::isfinite(outL) ? juce::jlimit(-4.0f, 4.0f, outL) : 0.0f;
        if (ch1 != nullptr)
            ch1[i] = std::isfinite(outR) ? juce::jlimit(-4.0f, 4.0f, outR) : 0.0f;
    }
}

void Roots96AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    auto loadF = [&](const char* id, float fallback) noexcept {
        auto* raw = apvts.getRawParameterValue(id);
        return raw != nullptr ? raw->load() : fallback;
    };

    const float trimGain = juce::Decibels::decibelsToGain((loadF("input_trim", 5.0f) - 5.0f) * 3.0f);
    inputGain.setGainLinear(trimGain);
    juce::dsp::AudioBlock<float> block(buffer);
    inputGain.process(juce::dsp::ProcessContextReplacing<float>(block));

    {
        const float* r0 = buffer.getReadPointer(0);
        int wr = tunerWritePos.load(std::memory_order_acquire);
        const int ringSize = static_cast<int>(tunerRing.size());
        if (wr < 0 || wr >= ringSize)
            wr = 0;
        for (int i = 0; i < numSamples; ++i) {
            tunerRing[static_cast<size_t>(wr)] = r0[i];
            wr = (wr + 1) % ringSize;
        }
        tunerWritePos.store(wr, std::memory_order_release);
    }

    const bool powerOn = loadF("power", 1.0f) >= 0.5f;
    if (!powerOn) {
        applyPreFxStage(buffer);
        applyChaosStage(buffer);
        applyIrStage(buffer);
        applyPostFxStage(buffer);
        return;
    }

    applyPreFxStage(buffer);

    const int chanIdx = juce::roundToInt(loadF("channel", 0.0f));
    const bool boostOn = loadF("boost_en", 1.0f) >= 0.5f;
    const int boostChar = juce::roundToInt(loadF("boost_char", 3.0f));
    const float boostDrv = 1.0f + loadF("boost_drv", 4.0f) * 0.45f;
    const float boostLvl = 0.5f + loadF("boost_lvl", 4.5f) * 0.14f;
    const float boostTone = loadF("boost_tone", 10.0f) * 0.1f;

    const float gain01 = juce::jlimit(0.0f, 1.0f, loadF("preamp_gain", 6.5f) * 0.1f);
    const float chanBoost = chanIdx == 2 ? 1.35f : (chanIdx == 1 ? 1.22f : 1.0f);
    const float drive = (1.2f + std::pow(gain01, 1.35f) * 14.0f) * chanBoost;

    const float gateThr = 0.001f + std::pow(juce::jlimit(0.0f, 1.0f, loadF("gate_thr", 3.5f) * 0.1f), 2.0f) * 0.08f;
    const float gateRel = 1.0f - (0.0002f + (1.0f - juce::jlimit(0.0f, 1.0f, loadF("gate_rel", 2.5f) * 0.1f)) * 0.002f);

    const float sr = static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 48000.0);
    const float lpC = std::exp(-2.0f * kPi * (5200.0f + loadF("air", 4.5f) * 650.0f) / sr);
    const float hpC = std::exp(-2.0f * kPi * (55.0f + loadF("tight", 5.5f) * 18.0f) / sr);

    const float eqBass = 0.6f + loadF("bass", 6.0f) * 0.12f;
    const float eqMid  = 0.55f + loadF("mid", 4.0f) * 0.12f;
    const float eqTreb = 0.65f + loadF("treble", 6.0f) * 0.13f;

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    for (int i = 0; i < numSamples; ++i) {
        float xL = ch0[i];
        float xR = ch1 != nullptr ? ch1[i] : xL;

        const float level = std::max(std::abs(xL), std::abs(xR));
        if (level > gateEnv)
            gateEnv = gateEnv * 0.7f + level * 0.3f;
        else
            gateEnv *= gateRel;

        const float gateGain = gateEnv < gateThr ? juce::jlimit(0.0f, 1.0f, gateEnv / std::max(1.0e-5f, gateThr)) : 1.0f;
        xL *= gateGain;
        xR *= gateGain;

        if (boostOn) {
            const float charScale = boostChar == 4 ? 1.55f : (boostChar == 3 ? 1.3f : 1.0f);
            xL = softSat(xL * boostDrv * charScale) * boostLvl * (0.7f + 0.3f * boostTone);
            xR = softSat(xR * boostDrv * charScale) * boostLvl * (0.7f + 0.3f * boostTone);
        }

        if (loadF("wah_en", 0.0f) >= 0.5f) {
            const float sens = 0.002f + loadF("wah_sens", 6.5f) * 0.004f;
            wahEnv = wahEnv * 0.995f + std::max(std::abs(xL), std::abs(xR)) * sens;
            const float freq = 350.0f + juce::jlimit(0.0f, 1.0f, wahEnv) * 2400.0f;
            const float f = 2.0f * std::sin(kPi * std::min(freq, sr * 0.35f) / sr);
            const float q = 0.15f + (1.0f - loadF("wah_peak", 7.0f) * 0.08f) * 0.4f;
            wahBpL += f * (xL - wahLpL - q * wahBpL);
            wahLpL += f * wahBpL;
            wahBpR += f * (xR - wahLpR - q * wahBpR);
            wahLpR += f * wahBpR;
            const float wMix = loadF("wah_mix", 8.0f) * 0.1f;
            xL = xL * (1.0f - wMix) + wahBpL * wMix;
            xR = xR * (1.0f - wMix) + wahBpR * wMix;
        }

        xL = softSat(xL * drive);
        xR = softSat(xR * drive);

        ampHpL = ampHpL * hpC + xL * (1.0f - hpC);
        ampHpR = ampHpR * hpC + xR * (1.0f - hpC);
        xL -= ampHpL * 0.55f;
        xR -= ampHpR * 0.55f;

        ampLpL = ampLpL * lpC + xL * (1.0f - lpC);
        ampLpR = ampLpR * lpC + xR * (1.0f - lpC);
        xL = ampLpL * eqMid + (xL - ampLpL) * eqTreb;
        xR = ampLpR * eqMid + (xR - ampLpR) * eqTreb;
        xL += ampHpL * eqBass * 0.45f;
        xR += ampHpR * eqBass * 0.45f;

        ch0[i] = xL;
        if (ch1 != nullptr)
            ch1[i] = xR;
    }

    applyChaosStage(buffer);
    applyIrStage(buffer);
    applyPostFxStage(buffer);

    const float outGain = juce::Decibels::decibelsToGain((loadF("output", 5.5f) - 5.5f) * 3.0f);
    outputGain.setGainLinear(outGain);
    outputGain.process(juce::dsp::ProcessContextReplacing<float>(block));
}

juce::AudioProcessorEditor* Roots96AudioProcessor::createEditor() {
    return new Roots96AudioProcessorEditor(*this);
}

bool Roots96AudioProcessor::hasEditor() const {
    return true;
}

const juce::String Roots96AudioProcessor::getName() const {
    return JucePlugin_Name;
}

bool Roots96AudioProcessor::acceptsMidi() const {
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool Roots96AudioProcessor::producesMidi() const {
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool Roots96AudioProcessor::isMidiEffect() const {
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double Roots96AudioProcessor::getTailLengthSeconds() const {
    return 1.5;
}

int Roots96AudioProcessor::getNumPrograms() {
    return 1;
}

int Roots96AudioProcessor::getCurrentProgram() {
    return 0;
}

void Roots96AudioProcessor::setCurrentProgram(int) {}

const juce::String Roots96AudioProcessor::getProgramName(int) {
    return {};
}

void Roots96AudioProcessor::changeProgramName(int, const juce::String&) {}

void Roots96AudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void Roots96AudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Roots96AudioProcessor();
}
```[cite: 3]

Пересоберите проект и проверьте добавление плагина в FX Chain в REAPER.
