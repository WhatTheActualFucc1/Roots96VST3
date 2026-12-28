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
                                                                 juce::Image button,
                                                                 juce::Image premium)
    : knobStrip(std::move(knob)), buttonStrip(std::move(button)),
      premiumKnob(std::move(premium)) {}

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

    if (premiumKnob.isValid()) {
        // Fallback when roots96_knob_strip is not available
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        g.saveState();
        g.addTransform(juce::AffineTransform::rotation(angle,
                                                       knobRect.getCentreX(),
                                                       knobRect.getCentreY()));
        g.drawImage(premiumKnob, knobRect, juce::RectanglePlacement::centred);
        g.restoreState();
        return;
    }

    juce::LookAndFeel_V4::drawRotarySlider(g, x, y, width, height, sliderPos,
                                           rotaryStartAngle, rotaryEndAngle, slider);
    juce::ignoreUnused(accentColour);
}

void Roots96AudioProcessorEditor::SpriteLookAndFeel::drawButtonBackground(
    juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    const auto r = button.getLocalBounds().toFloat();
    const float radius = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
    const juce::Colour base = backgroundColour.isTransparent() ? juce::Colour(0xff25282d) : backgroundColour;
    g.setColour(shouldDrawButtonAsDown ? base.brighter(0.22f) : base);
    g.fillEllipse(r.reduced(1.0f));
    g.setColour(juce::Colour(0xff777b80));
    g.drawEllipse(r.reduced(1.0f), 1.2f);
    g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0x99ffffff) : juce::Colour(0x38ffffff));
    g.drawEllipse(r.reduced(3.0f), 0.7f);
    juce::ignoreUnused(radius, buttonStrip);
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
juce::Image& sharedControlStripSprite() {
    static juce::Image img;
    return img;
}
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

const std::array<Roots96AudioProcessorEditor::FactoryPreset, 8>& getFactoryPresets() {
    static const std::array<Roots96AudioProcessorEditor::FactoryPreset, 8> presets {{
        { "Korn — Korn (1994)", 1, 1, 0, 0, 0, 0, 0, 0, 0,
          6.0f, 8.7f, 4.6f, 8.3f, 8.0f, 4.8f, 5.8f, 6.2f, 2.8f, 6.8f, 3.4f, 5.2f,
          7.4f, 4.2f, 5.6f, 4.8f, 2.4f, 1.0f, 6.0f,
          5.8f, 5.0f, 4.6f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Korn — Follow the Leader", 1, 0, 2, 1, 0, 0, 0, 0, 1,
          5.0f, 7.1f, 4.6f, 7.0f, 7.8f, 5.0f, 6.2f, 5.3f, 3.5f, 5.8f, 4.2f, 5.2f,
          7.0f, 3.8f, 5.7f, 5.0f, 3.0f, 2.0f, 3.2f,
          2.8f, 3.4f, 3.6f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Korn — Issues", 1, 1, 0, 1, 0, 0, 0, 0, 0,
          5.8f, 8.2f, 5.2f, 7.8f, 6.8f, 5.8f, 6.0f, 7.2f, 4.0f, 6.2f, 4.0f, 5.2f,
          6.5f, 5.8f, 5.8f, 5.0f, 3.8f, 1.5f, 4.8f,
          4.8f, 4.8f, 4.8f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Korn — See You on the Other Side", 1, 0, 3, 3, 0, 1, 0, 1, 1,
          5.0f, 7.4f, 4.5f, 7.2f, 6.9f, 6.4f, 7.0f, 6.1f, 6.2f, 4.8f, 5.8f, 5.2f,
          6.3f, 4.2f, 6.6f, 6.5f, 4.4f, 3.0f, 2.8f,
          0.0f, 0.0f, 0.0f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Deftones — Around the Fur", 1, 1, 0, 1, 0, 0, 0, 0, 0,
          5.0f, 7.2f, 4.8f, 7.2f, 8.2f, 5.8f, 5.8f, 6.2f, 3.8f, 5.6f, 4.5f, 5.3f,
          7.8f, 4.8f, 5.8f, 5.2f, 3.0f, 2.2f, 3.5f,
          4.0f, 4.6f, 4.8f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Deftones — White Pony", 1, 0, 2, 2, 0, 0, 0, 0, 1,
          5.0f, 6.4f, 5.6f, 6.6f, 6.6f, 6.1f, 5.8f, 6.0f, 4.8f, 4.6f, 6.2f, 5.6f,
          6.5f, 5.2f, 6.2f, 6.0f, 4.5f, 1.8f, 4.8f,
          2.4f, 3.0f, 5.2f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Limp Bizkit — Significant Other", 1, 1, 3, 4, 0, 0, 0, 0, 0,
          5.0f, 7.4f, 4.4f, 7.6f, 7.2f, 6.4f, 6.7f, 5.8f, 7.2f, 4.0f, 5.2f, 5.5f,
          6.7f, 4.2f, 6.5f, 6.4f, 5.0f, 4.0f, 2.4f,
          5.6f, 5.2f, 5.8f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Limp Bizkit — Chocolate Starfish", 1, 1, 2, 3, 0, 0, 0, 0, 0,
          5.0f, 7.0f, 5.2f, 7.2f, 6.8f, 7.0f, 7.2f, 6.0f, 6.0f, 4.2f, 6.8f, 5.2f,
          6.5f, 4.6f, 7.2f, 7.0f, 4.5f, 3.0f, 3.2f,
          4.6f, 4.8f, 6.6f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f }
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
    setResizeLimits(1024, 585, 2100, 1201);
    setSize(1360, 777);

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
    for (auto& k : chaosKnobs)
        if (k.slider) k.slider->setLookAndFeel(nullptr);
    for (auto& c : choices)
        if (c.combo) c.combo->setLookAndFeel(nullptr);
    for (auto& t : toggles)
        if (t.button) t.button->setLookAndFeel(nullptr);
}

bool Roots96AudioProcessorEditor::isToggleEffectParam(const juce::String& paramId) const noexcept {
    return paramId == "boost_en" || paramId == "boost_fuzz" || paramId == "thall_en"
        || paramId == "wah_en" || paramId == "oct_en" || paramId == "ps_en";
}

juce::Colour Roots96AudioProcessorEditor::getBoostCharColour(const juce::String& charName,
                                                             juce::Colour fallback) const {
    juce::ignoreUnused(charName);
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
        p.thallEnIdx   = elem->getIntAttribute("thall_en", 0);
        p.boostFuzzIdx = elem->getIntAttribute("boost_fuzz", 0);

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
        p.boostTone    = static_cast<float>(elem->getDoubleAttribute("boost_tone", 5.5));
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
        presetBox.addItem(u8(p.name), nextId++);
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
    presetBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff101114));
    presetBox.setColour(juce::ComboBox::textColourId, juce::Colour(0xfff5ebd6));
    presetBox.setColour(juce::ComboBox::outlineColourId, juce::Colour(0x44ffffff));
    presetBox.setTooltip(u8("Заводские и пользовательские пресеты"));
    presetBox.onChange = [this]() {
        const int idx = presetBox.getSelectedId() - 1;
        const int factoryCount = static_cast<int>(getFactoryPresets().size());
        deletePresetButton.setEnabled(idx >= factoryCount);
    };
    addAndMakeVisible(presetBox);

    applyPresetButton.setButtonText("");
    applyPresetButton.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    applyPresetButton.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    applyPresetButton.setAlpha(0.01f);
    applyPresetButton.onClick = [this]() {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            applyPresetByIndex(id - 1);
    };
    addAndMakeVisible(applyPresetButton);

    savePresetButton.setButtonText("");
    savePresetButton.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    savePresetButton.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    savePresetButton.setAlpha(0.01f);
    savePresetButton.onClick = [this]() { openSavePresetDialog(); };
    addAndMakeVisible(savePresetButton);

    deletePresetButton.setButtonText("");
    deletePresetButton.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    deletePresetButton.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    deletePresetButton.setAlpha(0.01f);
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
                           int wahEnIdx, int octEnIdx, int psEnIdx,
                           float inputTrim, float preampGain, float headroom, float grind,
                           float thump, float bite, float clank, float midRoar, float tight,
                           float ampSag, float air, float output,
                           float bass, float mid, float treble, float presence, float lowMidCut,
                           float gateThr, float gateRel,
                           float boostDrv, float boostLvl, float boostTone,
                           float wahSens, float wahPeak, float wahMix,
                           float psSens, float psDepth) {
        setChoiceIndex("channel", channelIdx);
        setChoiceIndex("boost_en", boostEnIdx);
        setChoiceIndex("boost_char", boostCharIdx);
        setChoiceIndex("atk_step", atkStepIdx);
        setChoiceIndex("wah_en", wahEnIdx);
        setChoiceIndex("oct_en", octEnIdx);
        setChoiceIndex("ps_en", psEnIdx);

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
                    pr.wahEnIdx, pr.octEnIdx, pr.psEnIdx,
                    pr.inputTrim, pr.preampGain, pr.headroom, pr.grind,
                    pr.thump, pr.bite, pr.clank, pr.midRoar, pr.tight,
                    pr.ampSag, pr.air, pr.output,
                    pr.bass, pr.mid, pr.treble, pr.presence, pr.lowMidCut,
                    pr.gateThr, pr.gateRel,
                    pr.boostDrv, pr.boostLvl, pr.boostTone,
                    pr.wahSens, pr.wahPeak, pr.wahMix,
                    pr.psSens, pr.psDepth);
        setChoiceIndex("thall_en", pr.thallEnIdx);
        setChoiceIndex("boost_fuzz", pr.boostFuzzIdx);
    } else {
        const size_t userIdx = static_cast<size_t>(presetIndex - factoryCount);
        if (userIdx >= userPresets.size())
            return;
        const auto& pr = userPresets[userIdx];
        applyValues(pr.channelIdx, pr.boostEnIdx, pr.boostCharIdx, pr.atkStepIdx,
                    pr.wahEnIdx, pr.octEnIdx, pr.psEnIdx,
                    pr.inputTrim, pr.preampGain, pr.headroom, pr.grind,
                    pr.thump, pr.bite, pr.clank, pr.midRoar, pr.tight,
                    pr.ampSag, pr.air, pr.output,
                    pr.bass, pr.mid, pr.treble, pr.presence, pr.lowMidCut,
                    pr.gateThr, pr.gateRel,
                    pr.boostDrv, pr.boostLvl, pr.boostTone,
                    pr.wahSens, pr.wahPeak, pr.wahMix,
                    pr.psSens, pr.psDepth);
        setChoiceIndex("thall_en", pr.thallEnIdx);
        setChoiceIndex("boost_fuzz", pr.boostFuzzIdx);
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
                pr.thallEnIdx   = safeThis->getChoiceIndex("thall_en", 0);
                pr.boostFuzzIdx = safeThis->getChoiceIndex("boost_fuzz", 0);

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
                pr.boostTone    = safeThis->getParamPlainValue("boost_tone", 5.5f);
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

    const bool pwr = (!toggles.empty() && toggles[0].button)
                         ? toggles[0].button->getToggleState()
                         : true;

    const bool thallOn = getChoiceIndex("thall_en", 0) > 0;
    for (auto& choice : choices) {
        if (choice.combo == nullptr)
            continue;
        if (choice.paramId == "channel") {
            const int desired = thallOn ? 2 : getChoiceIndex("channel", 0);
            if (choice.combo->getSelectedItemIndex() != desired)
                choice.combo->setSelectedItemIndex(desired, juce::dontSendNotification);
        } else if (choice.paramId == "boost_char") {
            const int desired = getChoiceIndex("boost_fuzz", 0) > 0
                                  ? 4 : getChoiceIndex("boost_char", 3);
            if (choice.combo->getSelectedItemIndex() != desired)
                choice.combo->setSelectedItemIndex(desired, juce::dontSendNotification);
        }
    }
    bool needsRepaint = false;
    if (chIdx != lastChannelIndex || pwr != lastPowerState || thallOn != lastThallState) {
        lastChannelIndex = chIdx;
        lastPowerState = pwr;
        lastThallState = thallOn;
        if (spriteLookAndFeel) {
            const auto accent = thallOn ? juce::Colour(0xff83c5d8) : getChannelColour(chIdx, chName);
            spriteLookAndFeel->setAccentColour(pwr ? accent : juce::Colour(0xff6b707a));
        }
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
    if (upper.contains("RAGE"))
        return true;
    if (upper.contains("JUNGLE"))
        return false;
    return channelIndex > 0;
}

juce::Colour Roots96AudioProcessorEditor::getChannelColour(int channelIndex,
                                                           const juce::String& channelName) const {
    return isRageChannel(channelIndex, channelName)
               ? juce::Colour(0xffe05a47)
               : juce::Colour(0xffe0b84c);
}

void Roots96AudioProcessorEditor::loadSprites() {
    backgroundSprite   = loadFirstValidImage({ "roots96_panel_bg_png", "roots96_panel_bg" });
    geminiChassisSprite = loadFirstValidImage({ "roots96_gemini_full_chassis_reference_png",
                                                          "roots96_gemini_full_chassis_reference" });
    sharedControlStripSprite() = loadFirstValidImage({ "roots96_gemini_control_strip_png",
                                                          "roots96_gemini_control_strip" });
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

    knobSprite   = loadFirstValidImage({ "roots96_knob_strip", "roots96_knob_strip_png", "knob_strip_png" });
    toggleSprite = loadFirstValidImage({ "roots96_btn_md_strip_png", "btn_md_strip_png" });

    premiumKnobSprite = loadImageFromBinary("knob_black_gold_large_png");
    vuGlassSprite = loadFirstValidImage({ "vu_glass_png" });
    vuNeedleSprite = loadFirstValidImage({ "vu_needle_png" });
    vuDialSprite = loadFirstValidImage({ "vu_dial_png" });
    vuFrameSprite = loadFirstValidImage({ "vu_frame_png" });
    const std::array<const char*, 8> ledNames {{
        "led_amber1_png",       // 0: amber ON
        "led_red_dark1_png",    // 1: dark/OFF fallback
        "led_red1_png",         // 2: red ON
        "led_blue_dark1_png",   // 3: blue OFF
        "led_blue1_png",        // 4: blue ON
        "led_amber_dark1_png",  // 5: amber OFF
        "led_orange1_png",      // 6: orange ON
        "led_orange_dark1_png"  // 7: orange OFF
    }};
    for (size_t i = 0; i < ledNames.size(); ++i) geminiLedSprites[i] = loadFirstValidImage({ ledNames[i] });
    const std::array<const char*, 4> toggleNames {{ "toggle_large_up_png", "toggle_round_up_png",
        "toggle_small_down_png", "toggle_large_down_png" }};
    for (size_t i = 0; i < toggleNames.size(); ++i) geminiToggleSprites[i] = loadFirstValidImage({ toggleNames[i] });
    const std::array<const char*, 4> buttonNames {{
        "button_orange_large1_png", // 0: orange ON state
        "button_steel_small_png",   // 1: steel OFF / bypass state
        "button_steel_small_png",   // 2: steel small
        "button_orange_large1_png"  // 3: orange large
    }};
    for (size_t i = 0; i < buttonNames.size(); ++i) geminiButtonSprites[i] = loadFirstValidImage({ buttonNames[i] });

    if (knobSprite.isValid() || toggleSprite.isValid() || premiumKnobSprite.isValid()) {
        spriteLookAndFeel = std::make_unique<SpriteLookAndFeel>(knobSprite, toggleSprite, premiumKnobSprite);
        spriteLookAndFeel->setAccentColour(juce::Colour(0xffd8ccb6));

        if (knobSprite.isValid() || premiumKnobSprite.isValid()) {
            auto applyKnobLookAndFeel = [this](auto& slots) {
                for (auto& slot : slots) {
                    if (slot.slider != nullptr) {
                        slot.slider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
                        slot.slider->setLookAndFeel(spriteLookAndFeel.get());
                        slot.slider->repaint();
                    }
                }
            };
            applyKnobLookAndFeel(knobs);
            applyKnobLookAndFeel(irKnobs);
            applyKnobLookAndFeel(chaosKnobs);
        }
        if (toggleSprite.isValid()) {
            applyPresetButton.setLookAndFeel(spriteLookAndFeel.get());
            savePresetButton.setLookAndFeel(spriteLookAndFeel.get());
            deletePresetButton.setLookAndFeel(spriteLookAndFeel.get());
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
        const juce::String id(paramId);
        const bool mergedChannel = id == "channel";
        const bool mergedBoost = id == "boost_char";
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter(paramId))) {
            slot.combo->addItemList(param->choices, 1);
            if (mergedChannel)
                slot.combo->addItem("THALL", 3);
            if (mergedBoost)
                slot.combo->addItem("FAT FUZZ", 5);
        }
        addChildComponent(*slot.combo);

        if (mergedChannel) {
            slot.combo->onChange = [this, combo = slot.combo.get()] {
                const int selected = combo->getSelectedItemIndex();
                setChoiceIndex("channel", selected == 2 ? 0 : juce::jlimit(0, 1, selected));
                setChoiceIndex("thall_en", selected == 2 ? 1 : 0);
            };
            slot.combo->setSelectedItemIndex(
                getChoiceIndex("thall_en", 0) > 0 ? 2 : getChoiceIndex("channel", 0),
                juce::dontSendNotification);
        } else if (mergedBoost) {
            slot.combo->onChange = [this, combo = slot.combo.get()] {
                const int selected = combo->getSelectedItemIndex();
                const bool fuzz = selected == 4;
                setChoiceIndex("boost_char", fuzz ? getChoiceIndex("boost_char", 3)
                                                   : juce::jlimit(0, 3, selected));
                setChoiceIndex("boost_fuzz", fuzz ? 1 : 0);
            };
            slot.combo->setSelectedItemIndex(
                getChoiceIndex("boost_fuzz", 0) > 0 ? 4 : getChoiceIndex("boost_char", 3),
                juce::dontSendNotification);
        } else {
            slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                audioProcessor.apvts, paramId, *slot.combo);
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

    addChoice("channel", "CHANNEL");
    addChoice("boost_en", "BOOST");
    addChoice("boost_char", "BOOST MODE");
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
        if (id == "channel")     return u8("Канал: Jungle / Rage");
        if (id == "thall_en")    return u8("Дополнительный канал THALL: tight low-end, chug attack и плотный современный перегруз");
        if (id == "boost_fuzz")  return u8("FAT FUZZ: экстремальный многослойный фузз с жирным низом и жёстким клиппингом");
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
                                   if (paramId != "channel" && paramId != "boost_char")
                                       safeThis->setChoiceIndex(paramId.toRawUTF8(), idx);
                                   safeThis->repaint();
                               });
        } else if (isToggleEffectParam(paramId) && numItems == 2) {
            const int nextIdx = slot.combo->getSelectedItemIndex() == 0 ? 1 : 0;
            slot.combo->setSelectedItemIndex(nextIdx, juce::sendNotificationSync);
            if (paramId != "channel" && paramId != "boost_char")
                setChoiceIndex(paramId.toRawUTF8(), nextIdx);
            repaint();
        } else {
            const int nextIdx = (slot.combo->getSelectedItemIndex() + 1) % numItems;
            slot.combo->setSelectedItemIndex(nextIdx, juce::sendNotificationSync);
            setChoiceIndex(paramId.toRawUTF8(), nextIdx);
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
    const float swSize = juce::jlimit(36.0f, 64.0f, bounds.getHeight() * 0.96f);
    const juce::Rectangle<float> swRect(bounds.getX() + 2.0f,
                                        bounds.getCentreY() - swSize * 0.5f,
                                        swSize, swSize);

    // toggle_round_up.png (index 1) for ON, toggle_large_up.png (index 0) for OFF (no rotation)
    const auto& toggleSpriteToDraw = isOn ? geminiToggleSprites[1] : geminiToggleSprites[0];
    if (toggleSpriteToDraw.isValid()) {
        g.drawImage(toggleSpriteToDraw, swRect, juce::RectanglePlacement::centred);
    } else {
        g.setColour(juce::Colour(0xff08090c));
        g.fillRoundedRectangle(swRect, 2.5f);
        g.setColour(juce::Colour(0x36ffffff));
        g.drawRoundedRectangle(swRect.reduced(0.5f), 2.5f, 0.8f);
        const float leverH = swSize * 0.44f;
        const float leverY = isOn ? (swRect.getY() + 2.0f) : (swRect.getBottom() - leverH - 2.0f);
        const juce::Rectangle<float> lever(swRect.getX() + 2.5f, leverY, swSize - 5.0f, leverH);
        g.setColour(isOn ? juce::Colour(0xffe6dfd0) : juce::Colour(0xff6b707a));
        g.fillRoundedRectangle(lever, 1.8f);
    }

    const float ledSize = 11.0f;
    const juce::Rectangle<float> led(swRect.getRight() + 5.0f,
                                     bounds.getCentreY() - ledSize * 0.5f,
                                     ledSize, ledSize);
    int ledIndex = 0;
    if (ledColour.getBlue() > ledColour.getRed() + 25) ledIndex = 4;
    else if (ledColour.getRed() > 180 && ledColour.getGreen() < 130) ledIndex = 2;
    else if (ledColour.getRed() > 180 && ledColour.getGreen() > 100) ledIndex = 6;
    else if (ledColour.getGreen() > 140) ledIndex = 0;

    if (isOn) {
        juce::ColourGradient glow(ledColour.withAlpha(0.75f), led.getCentreX(), led.getCentreY(),
                                  ledColour.withAlpha(0.0f), led.getCentreX(), led.getCentreY(), true);
        glow.addColour(0.45, ledColour.withAlpha(0.32f));
        g.setGradientFill(glow);
        g.fillEllipse(led.expanded(7.0f));

        if (geminiLedSprites[static_cast<size_t>(ledIndex)].isValid())
            g.drawImage(geminiLedSprites[static_cast<size_t>(ledIndex)], led, juce::RectanglePlacement::centred);

        g.setColour(ledColour.brighter(0.35f));
        g.fillEllipse(led.reduced(1.8f));
        g.setColour(juce::Colours::white.withAlpha(0.80f));
        g.fillEllipse(led.reduced(4.0f).translated(-0.7f, -0.7f));
    } else {
        if (geminiLedSprites[1].isValid())
            g.drawImage(geminiLedSprites[1], led, juce::RectanglePlacement::centred);
        g.setColour(juce::Colour(0xff23262c));
        g.fillEllipse(led.reduced(2.0f));
    }

    const float textX = led.getRight() + 4.0f;
    const float textW = juce::jmax(8.0f, bounds.getRight() - textX - 2.0f);
    const auto labelRect = juce::Rectangle<int>(juce::roundToInt(textX),
                                                juce::roundToInt(bounds.getY() + 4.0f),
                                                juce::roundToInt(textW),
                                                juce::roundToInt(bounds.getHeight() * 0.44f));
    const auto stateRect = juce::Rectangle<int>(juce::roundToInt(textX),
                                                juce::roundToInt(bounds.getCentreY()),
                                                juce::roundToInt(textW),
                                                juce::roundToInt(bounds.getHeight() * 0.36f));

    g.setColour(isOn ? juce::Colour(0xfffff6e5) : juce::Colour(0xffcfc7b8));
    g.setFont(Roots96Ui::makePanelFont(8.5f, true));
    g.drawFittedText(label, labelRect, juce::Justification::centredLeft, 1);

    g.setColour(isOn ? ledColour.brighter(0.25f) : juce::Colour(0xff7f8590));
    g.setFont(Roots96Ui::makePanelFont(7.5f, true));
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
    const bool irShowControls = irDrawerProgress > 0.35f;
    const bool chaosShowControls = chaosDrawerProgress > 0.35f && chaosDrawerTab == 0;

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
        g.drawVerticalLine(juce::roundToInt(bar.getCentreX()), juce::roundToInt(bar.getY()), juce::roundToInt(bar.getBottom()));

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
    // Deep dark fill behind chassis to eliminate any black-bar artefacts on resize
    g.fillAll(juce::Colour(0xff0d0e11));

    // Single source of truth for the fitted chassis rectangle (matches resized())
    auto chassisBounds = getLocalBounds();
    if (geminiChassisSprite.isValid() && geminiChassisSprite.getHeight() > 0) {
        const float chassisAspect = static_cast<float>(geminiChassisSprite.getWidth())
                                  / static_cast<float>(geminiChassisSprite.getHeight());
        const float editorAspect = static_cast<float>(chassisBounds.getWidth())
                                 / static_cast<float>(juce::jmax(1, chassisBounds.getHeight()));
        if (editorAspect > chassisAspect) {
            const int fittedWidth = juce::roundToInt(static_cast<float>(chassisBounds.getHeight()) * chassisAspect);
            chassisBounds = chassisBounds.withSizeKeepingCentre(fittedWidth, chassisBounds.getHeight());
        } else {
            const int fittedHeight = juce::roundToInt(static_cast<float>(chassisBounds.getWidth()) / chassisAspect);
            chassisBounds = chassisBounds.withSizeKeepingCentre(chassisBounds.getWidth(), fittedHeight);
        }
        g.drawImage(geminiChassisSprite, chassisBounds.toFloat(), juce::RectanglePlacement::stretchToFit);
    } else if (backgroundSprite.isValid()) {
        g.drawImageWithin(backgroundSprite, chassisBounds.getX(), chassisBounds.getY(),
                          chassisBounds.getWidth(), chassisBounds.getHeight(),
                          juce::RectanglePlacement::centred);
    } else {
        drawSpriteFallbackBackground(g);
    }

    const bool overChassis = geminiChassisSprite.isValid();
    const float uiScale = juce::jlimit(0.65f, 1.6f, static_cast<float>(chassisBounds.getWidth()) / 1360.0f);

    const int channelIndex = getChoiceIndex("channel", 0);
    const juce::String channelName = [&]() -> juce::String {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->choices[juce::jlimit(0, p->choices.size() - 1, channelIndex)];
        }
        return "JUNGLE";
    }();

    const bool rageMode = isRageChannel(channelIndex, channelName);
    const bool thallMode = getChoiceIndex("thall_en", 0) > 0;
    const bool powerOn = (!toggles.empty() && toggles[0].button)
                             ? toggles[0].button->getToggleState()
                             : true;
    auto drawInnerButtonRing = [&](const juce::Rectangle<float>& circle,
                                   float diam,
                                   bool active,
                                   juce::Colour ringCol) {
        if (!powerOn || !active)
            return;

        const float outerR = diam * 0.385f;
        const float innerR = diam * 0.285f;
        juce::Path ringPath;
        ringPath.addEllipse(circle.getCentreX() - outerR, circle.getCentreY() - outerR,
                              outerR * 2.0f, outerR * 2.0f);
        ringPath.addEllipse(circle.getCentreX() - innerR, circle.getCentreY() - innerR,
                              innerR * 2.0f, innerR * 2.0f);
        ringPath.setUsingNonZeroWinding(false);

        juce::Graphics::ScopedSaveState clipState(g);
        g.reduceClipRegion(circle.reduced(diam * 0.07f).toNearestInt());

        // Inner soft glow along the ring
        g.setColour(ringCol.withAlpha(0.32f));
        g.fillEllipse(circle.getCentreX() - outerR * 1.12f,
                      circle.getCentreY() - outerR * 1.12f,
                      outerR * 2.24f, outerR * 2.24f);

        // Bright saturated ring body
        g.setColour(ringCol.withAlpha(1.0f));
        g.fillPath(ringPath);

        // Crisp hot highlight core on the ring
        g.setColour(ringCol.brighter(0.65f).withAlpha(0.92f));
        g.drawEllipse(circle.getCentreX() - (outerR + innerR) * 0.5f,
                      circle.getCentreY() - (outerR + innerR) * 0.5f,
                      (outerR + innerR), (outerR + innerR), 1.4f);
    };

    const juce::Colour neutralAccent = powerOn ? juce::Colour(0xffd8ccb6)
                                               : juce::Colour(0xff6b707a);
    const juce::Colour ledAccent = powerOn
                                       ? (thallMode ? juce::Colour(0xff83c5d8)
                                                    : (rageMode ? juce::Colour(0xffe05a47) : juce::Colour(0xffe0b84c)))
                                       : juce::Colour(0xff6b707a);

    const juce::String boostCharText = [&]() -> juce::String {
        for (const auto& c : choices) {
            if (c.paramId == "boost_char" && c.combo != nullptr)
                return c.combo->getText();
        }
        return {};
    }();
    const juce::Colour boostLedColour = powerOn
                                          ? (getChoiceIndex("boost_fuzz", 0) > 0
                                                ? juce::Colour(0xffe07b35)
                                                : getBoostCharColour(boostCharText, ledAccent))
                                          : juce::Colour(0xff6b707a);

    const bool irActive = irDrawerProgress > 0.02f;
    const bool chaosActive = chaosDrawerProgress > 0.02f;

    auto drawDarkWoodPlate = [&](const juce::Rectangle<int>& rect, float woodOpacity, float veilAlpha) {
        if (rect.isEmpty())
            return;
        if (plateBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(woodOpacity);
            g.drawImage(plateBgSprite, rect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        if (plateDarkBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(0.55f);
            g.drawImage(plateDarkBgSprite, rect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        g.setColour(juce::Colour::fromFloatRGBA(0.03f, 0.035f, 0.045f, veilAlpha));
        g.fillRect(rect);
    };

    if (!headBannerRect.isEmpty()) {

        if (!overChassis) {
            drawDarkWoodPlate(headBannerRect, 0.55f, rageMode ? 0.55f : 0.35f);
            g.setColour(juce::Colour(0xcc000000));
            g.drawRect(headBannerRect.toFloat(), 1.2f);
            const auto chassis = headBannerRect.reduced(34, 34);
            g.setColour(juce::Colour(0xf20b0c0f));
            g.fillRoundedRectangle(chassis.toFloat(), 4.0f);
            g.setColour(juce::Colour(0x22ffffff));
            g.drawRoundedRectangle(chassis.toFloat(), 4.0f, 1.0f);
        }

        if (!headBadgeRect.isEmpty()) {
            const auto badgeFloat = headBadgeRect.toFloat();
            if (!overChassis) {
                juce::ColourGradient plateGrad(juce::Colour(0xff15171c), badgeFloat.getX(), badgeFloat.getY(),
                                               juce::Colour(0xff08090c), badgeFloat.getX(), badgeFloat.getBottom(), false);
                g.setGradientFill(plateGrad);
                g.fillRoundedRectangle(badgeFloat, 4.0f);
                g.setColour(juce::Colour(0x48d8ccb6));
                g.drawRoundedRectangle(badgeFloat.reduced(0.8f), 4.0f, 1.0f);
            }

            const auto innerFrame = badgeFloat.reduced(10.0f * uiScale, 8.0f * uiScale);
            if (!overChassis) {
                g.setColour(juce::Colour(0x24ffffff));
                g.drawRoundedRectangle(innerFrame, 3.0f, 0.8f);
            }

            g.setColour(juce::Colour(0xffcbbd9f));
            g.setFont(Roots96Ui::makePanelFont(10.0f * uiScale, true));
            g.drawText("CUSTOM SHOP",
                       innerFrame.getX(), innerFrame.getY() + 2.0f * uiScale,
                       innerFrame.getWidth(), 16.0f * uiScale,
                       juce::Justification::centred);

            g.setColour(juce::Colour(0xfffff7e8));
            g.setFont(Roots96Ui::makeBadgeFont(36.0f * uiScale));
            g.drawFittedText("ROOTS-96",
                             innerFrame.withTrimmedTop(16.0f * uiScale).toNearestInt(),
                             juce::Justification::centred, 1);
        }

                if (!presetPanelRect.isEmpty()
            && (!irActive || !presetPanelRect.intersects(irDrawerRect))
            && (!chaosActive || !presetPanelRect.intersects(chaosDrawerRect))) {
            // Preset label & glow state matching amplifier power
            g.setColour(powerOn ? juce::Colour(0xffe07b35) : juce::Colour(0xff787c84));
            g.setFont(Roots96Ui::makePanelFont(8.5f * uiScale, true));
            g.drawText("PRESET", presetBox.getX(), presetBox.getY() - juce::roundToInt(13.0f * uiScale),
                       presetBox.getWidth(), juce::roundToInt(12.0f * uiScale), juce::Justification::centred);

            // Subtle orange or dim grey frame around presetBox
            const auto cb = presetBox.getBounds().toFloat().expanded(1.5f);
            g.setColour(powerOn ? juce::Colour(0xffe07b35).withAlpha(0.75f) : juce::Colour(0xff52565e));
            g.drawRoundedRectangle(cb, 2.5f, powerOn ? 1.5f : 1.0f);

            // Draw round LOAD / SAVE / DEL sprites underneath presetBox with 1:1 / non-stretched aspect
            const auto& btnSprite = geminiButtonSprites[1];
            auto drawPresetSpriteBtn = [&](const juce::TextButton& btn, const juce::String& text) {
                const auto r = btn.getBounds().toFloat();
                const float diam = juce::jmin(r.getWidth(), r.getHeight());
                const auto circle = juce::Rectangle<float>(r.getCentreX() - diam * 0.5f,
                                                           r.getCentreY() - diam * 0.5f,
                                                           diam, diam);
                if (btnSprite.isValid()) {
                    g.drawImage(btnSprite, circle, juce::RectanglePlacement::centred);
                } else {
                    g.setColour(juce::Colour(0xff2c2f36));
                    g.fillEllipse(circle);
                }
                drawInnerButtonRing(circle, diam, powerOn, ledAccent);
                g.setColour(powerOn ? juce::Colour(0xfffff6e5) : juce::Colour(0xffa8adb5));
                g.setFont(Roots96Ui::makePanelFont(7.2f * uiScale, true));
                g.drawFittedText(text, circle.toNearestInt().reduced(2, 2), juce::Justification::centred, 1);
            };
            drawPresetSpriteBtn(applyPresetButton, "LOAD");
            drawPresetSpriteBtn(savePresetButton, "SAVE");
            drawPresetSpriteBtn(deletePresetButton, "DEL");
        }

        if (!toggles.empty() && !toggles[0].bounds.isEmpty())
            drawToggleSwitch(g, toggles[0].bounds.toFloat(), "PWR", powerOn, juce::Colour(0xffe07b35));
    }

    if (!stripBarRect.isEmpty()) {
        if (sharedControlStripSprite().isValid()) {
            g.drawImage(sharedControlStripSprite(), stripBarRect.toFloat(), juce::RectanglePlacement::stretchToFit);
        } else if (!overChassis) {
            g.setColour(juce::Colour(0xf80b0c0f));
            g.fillRect(stripBarRect);
            g.setColour(juce::Colour(0x24ffffff));
            g.drawRect(stripBarRect.toFloat(), 1.0f);
        }



        auto drawCenteredEffectToggle = [&](const juce::Rectangle<float>& r,
                                            const juce::String& label,
                                            bool active,
                                            juce::Colour ledCol) {
            const float swSize = juce::jlimit(26.0f, 38.0f, r.getHeight() * 0.64f);
            const float ledSize = juce::jlimit(8.0f, 11.0f, r.getHeight() * 0.20f);
            const float lblH = juce::jmax(10.0f, 11.0f * uiScale);
            const float stH = juce::jmax(9.0f, 9.5f * uiScale);
            const float gap = 2.0f;
            const float blockH = lblH + gap + ledSize + gap + stH;
            const float topY = r.getCentreY() - blockH * 0.5f;

            const float pairGap = 5.0f;
            const float pairW = swSize + pairGap + ledSize;
            const float pairLeft = r.getCentreX() - pairW * 0.5f;
            const float midBandY = topY + lblH + gap;

            const juce::Rectangle<float> swRect(pairLeft,
                                                midBandY + (ledSize - swSize) * 0.5f,
                                                swSize, swSize);
            const auto& toggleSpriteToDraw = active ? geminiToggleSprites[1] : geminiToggleSprites[0];
            if (toggleSpriteToDraw.isValid()) {
                g.drawImage(toggleSpriteToDraw, swRect, juce::RectanglePlacement::centred);
            } else {
                g.setColour(juce::Colour(0xff08090c));
                g.fillRoundedRectangle(swRect, 2.5f);
                g.setColour(juce::Colour(0x36ffffff));
                g.drawRoundedRectangle(swRect.reduced(0.5f), 2.5f, 0.8f);
            }

            const juce::Rectangle<float> ledRect(pairLeft + swSize + pairGap,
                                                 midBandY,
                                                 ledSize, ledSize);
            int ledIndex = 0;
            if (ledCol.getBlue() > ledCol.getRed() + 25) ledIndex = 4;
            else if (ledCol.getRed() > 180 && ledCol.getGreen() < 130) ledIndex = 2;
            else if (ledCol.getRed() > 180 && ledCol.getGreen() > 100) ledIndex = 6;
            else if (ledCol.getGreen() > 140) ledIndex = 0;

            if (active) {
                juce::ColourGradient glow(ledCol.withAlpha(0.75f), ledRect.getCentreX(), ledRect.getCentreY(),
                                          ledCol.withAlpha(0.0f), ledRect.getCentreX(), ledRect.getCentreY(), true);
                glow.addColour(0.45, ledCol.withAlpha(0.32f));
                g.setGradientFill(glow);
                g.fillEllipse(ledRect.expanded(5.0f));

                if (geminiLedSprites[static_cast<size_t>(ledIndex)].isValid())
                    g.drawImage(geminiLedSprites[static_cast<size_t>(ledIndex)], ledRect, juce::RectanglePlacement::centred);

                g.setColour(ledCol.brighter(0.35f));
                g.fillEllipse(ledRect.reduced(1.6f));
                g.setColour(juce::Colours::white.withAlpha(0.80f));
                g.fillEllipse(ledRect.reduced(3.6f).translated(-0.5f, -0.5f));
            } else {
                if (geminiLedSprites[1].isValid())
                    g.drawImage(geminiLedSprites[1], ledRect, juce::RectanglePlacement::centred);
                g.setColour(juce::Colour(0xff23262c));
                g.fillEllipse(ledRect.reduced(1.8f));
            }

            const auto lblRect = juce::Rectangle<int>(juce::roundToInt(r.getX()),
                                                      juce::roundToInt(topY),
                                                      juce::roundToInt(r.getWidth()),
                                                      juce::roundToInt(lblH));
            const auto stRect = juce::Rectangle<int>(juce::roundToInt(r.getX()),
                                                     juce::roundToInt(midBandY + ledSize + gap),
                                                     juce::roundToInt(r.getWidth()),
                                                     juce::roundToInt(stH));

            g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffcfc7b8));
            g.setFont(Roots96Ui::makePanelFont(8.2f * uiScale, true));
            g.drawFittedText(label, lblRect, juce::Justification::centred, 1);

            g.setColour(active ? ledCol.brighter(0.25f) : juce::Colour(0xff7f8590));
            g.setFont(Roots96Ui::makePanelFont(7.5f * uiScale, true));
            g.drawFittedText(active ? "ON" : "OFF", stRect, juce::Justification::centred, 1);
        };

        for (const auto& c : choices) {
            if (c.combo == nullptr)
                continue;
            const auto r = c.bounds.toFloat();
            const int idx = c.combo->getSelectedItemIndex();
            const bool isToggle = isToggleEffectParam(c.paramId);

            if (isToggle) {
                const bool active = idx > 0;
                const juce::Colour led = (c.paramId == "boost_en") ? boostLedColour : ledAccent;
                if (c.paramId == "wah_en" || c.paramId == "oct_en" || c.paramId == "ps_en") {
                    drawCenteredEffectToggle(r, c.label, active, led);
                } else {
                    drawToggleSwitch(g, r, c.label, active, led);
                }
            } else {
                const bool active = (c.paramId == "channel")
                    ? (rageMode || thallMode) : (idx > 0);
                if (!overChassis) {
                    g.setColour(active ? juce::Colour(0xff1a1c22) : juce::Colour(0xff131519));
                    g.fillRoundedRectangle(r, 2.0f);
                    g.setColour(active ? juce::Colour(0x55ffffff) : juce::Colour(0x24ffffff));
                    g.drawRoundedRectangle(r.reduced(0.6f), 2.0f, 1.0f);
                }

                const float ledSize = juce::jlimit(9.0f, 12.0f, r.getHeight() * 0.28f);
                const juce::Rectangle<float> ledRect(r.getX() + 4.0f,
                    r.getCentreY() - ledSize * 0.5f, ledSize, ledSize);
                int ledIndex = 0;
                juce::Colour activeCol = ledAccent;
                if (c.paramId == "channel" && thallMode) { ledIndex = 4; activeCol = juce::Colour(0xff83c5d8); }
                else if (c.paramId == "channel" && rageMode) { ledIndex = 2; activeCol = juce::Colour(0xffe05a47); }
                else if (c.paramId == "boost_char") { ledIndex = 6; activeCol = juce::Colour(0xffe07b35); }
                else if (c.paramId == "wah_en" || c.paramId == "oct_en" || c.paramId == "ps_en") {
                    ledIndex = 4; activeCol = juce::Colour(0xff52b7ff);
                }

                if (active) {
                    juce::ColourGradient glow(activeCol.withAlpha(0.75f), ledRect.getCentreX(), ledRect.getCentreY(),
                                              activeCol.withAlpha(0.0f), ledRect.getCentreX(), ledRect.getCentreY(), true);
                    glow.addColour(0.45, activeCol.withAlpha(0.32f));
                    g.setGradientFill(glow);
                    g.fillEllipse(ledRect.expanded(5.0f));

                    if (geminiLedSprites[static_cast<size_t>(ledIndex)].isValid())
                        g.drawImage(geminiLedSprites[static_cast<size_t>(ledIndex)], ledRect, juce::RectanglePlacement::centred);

                    g.setColour(activeCol.brighter(0.35f));
                    g.fillEllipse(ledRect.reduced(1.6f));
                    g.setColour(juce::Colours::white.withAlpha(0.80f));
                    g.fillEllipse(ledRect.reduced(3.6f).translated(-0.5f, -0.5f));
                } else {
                    if (geminiLedSprites[1].isValid())
                        g.drawImage(geminiLedSprites[1], ledRect, juce::RectanglePlacement::centred);
                    g.setColour(juce::Colour(0xff23262c));
                    g.fillEllipse(ledRect.reduced(1.8f));
                }

                g.setColour(active ? juce::Colour(0xfffff6e5) : juce::Colour(0xffcfc7b8));
                g.setFont(Roots96Ui::makePanelFont(8.2f * uiScale, true));
                g.drawFittedText(c.label + ": " + c.combo->getText().toUpperCase(),
                                 r.withTrimmedLeft(ledSize + 8.0f).withTrimmedRight(2.0f)
                                  .toNearestInt(), juce::Justification::centredLeft, 1);
            }
        }

        auto drawStripSpriteBtn = [&](const juce::Rectangle<int>& rect, const juce::String& label, bool isLit) {
            if (rect.isEmpty())
                return;
            const auto& sprite = geminiButtonSprites[1];
            const auto rf = rect.toFloat();
            const float side = juce::jmin(rf.getWidth(), rf.getHeight());
            const auto circle = juce::Rectangle<float>(rf.getCentreX() - side * 0.5f,
                                                       rf.getCentreY() - side * 0.5f,
                                                       side, side);
            if (sprite.isValid()) {
                g.drawImage(sprite, circle, juce::RectanglePlacement::centred);
            } else {
                g.setColour(juce::Colour(0xff282b30));
                g.fillEllipse(circle.reduced(2.0f));
            }
            drawInnerButtonRing(circle, side, powerOn && isLit, ledAccent);

            const auto lblRect = juce::Rectangle<int>(
                rect.getCentreX() - juce::roundToInt(28.0f * uiScale),
                rect.getBottom() + 1,
                juce::roundToInt(56.0f * uiScale),
                juce::roundToInt(10.0f * uiScale));
            g.setColour(powerOn ? juce::Colour(0xfffff6e5) : juce::Colour(0xffa8adb5));
            g.setFont(Roots96Ui::makePanelFont(7.2f * uiScale, true));
            g.drawFittedText(label, lblRect, juce::Justification::centred, 1);
        };

        drawStripSpriteBtn(chaosButtonRect, getChoiceIndex("chaos_en", 0) > 0 ? "CHAOS ON" : "CHAOS", powerOn);
        drawStripSpriteBtn(irButtonRect, "CAB IR", powerOn);
    }

    auto drawSection = [&](const juce::Rectangle<int>& rect, const juce::String& title, float veilAlpha) {
        if (rect.isEmpty())
            return;
        if (!overChassis) {
            drawDarkWoodPlate(rect, 0.72f, veilAlpha);
            g.setColour(juce::Colour(0x22ffffff));
            g.drawRect(rect.toFloat(), 1.0f);
        } else {
            juce::ignoreUnused(veilAlpha);
        }
        g.setColour(juce::Colour(0xffcbbd9f));
        g.setFont(Roots96Ui::makePanelFont(9.5f * uiScale, true));
        const int padX = juce::roundToInt(18.0f * uiScale);
        const int padY = juce::roundToInt(16.0f * uiScale);
        g.drawText(title, rect.getX() + padX, rect.getY() + padY,
                   rect.getWidth() - padX * 2, juce::roundToInt(14.0f * uiScale),
                   juce::Justification::centredLeft);
    };

    drawSection(preampSectionRect, "01 // PREAMP & VOICING", 0.66f);
    drawSection(dynamicsSectionRect, "02 // DYNAMICS, AUTO-WAH & DYNAMIC PITCH", 0.68f);

    // Draw knob labels centered strictly above each knob cell
    g.setFont(Roots96Ui::makePanelFont(8.5f * uiScale, true));
    for (const auto& k : knobs) {
        if ((irActive && k.bounds.intersects(irDrawerRect))
            || (chaosActive && k.bounds.intersects(chaosDrawerRect)))
            continue;
        const int lblW = juce::jmax(k.bounds.getWidth() + 14, 48);
        const int lblH = juce::roundToInt(14.0f * uiScale);
        const auto lbl = juce::Rectangle<int>(
            k.bounds.getCentreX() - lblW / 2,
            k.bounds.getY() - lblH - 2,
            lblW,
            lblH);
        g.setColour(juce::Colour(0xffe6dfd0));
        g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
    }

    if (irActive || chaosActive) {
        g.setColour(juce::Colours::black.withAlpha(0.50f * juce::jmax(irDrawerProgress, chaosDrawerProgress)));
        g.fillRect(getLocalBounds());
    }

    paintChaosDrawer(g, neutralAccent);
    paintIrDrawer(g, neutralAccent);
}

void Roots96AudioProcessorEditor::resized() {
    auto chassisBounds = getLocalBounds();
    if (geminiChassisSprite.isValid() && geminiChassisSprite.getHeight() > 0) {
        const float chassisAspect = static_cast<float>(geminiChassisSprite.getWidth())
                                  / static_cast<float>(geminiChassisSprite.getHeight());
        const float editorAspect = static_cast<float>(chassisBounds.getWidth())
                                 / static_cast<float>(juce::jmax(1, chassisBounds.getHeight()));
        if (editorAspect > chassisAspect) {
            const int fittedWidth = juce::roundToInt(static_cast<float>(chassisBounds.getHeight()) * chassisAspect);
            chassisBounds = chassisBounds.withSizeKeepingCentre(fittedWidth, chassisBounds.getHeight());
        } else {
            const int fittedHeight = juce::roundToInt(static_cast<float>(chassisBounds.getWidth()) / chassisAspect);
            chassisBounds = chassisBounds.withSizeKeepingCentre(chassisBounds.getWidth(), fittedHeight);
        }
    }

    // Normalized rect helper mapped directly to the rendered chassis image
    auto normRect = [&](float nx, float ny, float nw, float nh) {
        return juce::Rectangle<int>(
            chassisBounds.getX() + juce::roundToInt(chassisBounds.getWidth() * nx),
            chassisBounds.getY() + juce::roundToInt(chassisBounds.getHeight() * ny),
            juce::jmax(1, juce::roundToInt(chassisBounds.getWidth() * nw)),
            juce::jmax(1, juce::roundToInt(chassisBounds.getHeight() * nh)));
    };

    const float uiScale = juce::jlimit(0.65f, 1.6f, static_cast<float>(chassisBounds.getWidth()) / 1360.0f);

    // 4 main horizontal rack units matching the chassis render inside the rack ears
    headBannerRect      = normRect(0.068f, 0.042f, 0.864f, 0.292f);
    stripBarRect        = normRect(0.072f, 0.356f, 0.856f, 0.088f);
    preampSectionRect   = normRect(0.068f, 0.446f, 0.864f, 0.248f);
    dynamicsSectionRect = normRect(0.068f, 0.702f, 0.864f, 0.256f);

    // Head banner inner elements (centered on the chassis plates)
    headBadgeRect   = normRect(0.352f, 0.088f, 0.190f, 0.145f);
    presetPanelRect = normRect(0.558f, 0.088f, 0.260f, 0.145f);
    if (!toggles.empty())
        toggles[0].bounds = normRect(0.838f, 0.102f, 0.084f, 0.112f);

    const int comboH = juce::roundToInt(22.0f * uiScale);
    const int btnDiam = juce::roundToInt(26.0f * uiScale);
    const int gapY   = juce::roundToInt(7.0f * uiScale);
    const int totalH = comboH + gapY + btnDiam;
    const int startY = presetPanelRect.getCentreY() - totalH / 2 + juce::roundToInt(4.0f * uiScale);

    const int boxW = juce::jmin(presetPanelRect.getWidth() - juce::roundToInt(24.0f * uiScale),
                                juce::roundToInt(204.0f * uiScale));
    const int boxX = presetPanelRect.getCentreX() - boxW / 2;
    presetBox.setBounds(boxX, startY, boxW, comboH);

    const int btnY = presetBox.getBottom() + gapY;
    const int btnSpan = juce::jmin(boxW - juce::roundToInt(12.0f * uiScale), juce::roundToInt(176.0f * uiScale));
    const int btnLeft = presetPanelRect.getCentreX() - btnSpan / 2;
    const int stepX = (btnSpan - btnDiam) / 2;
    applyPresetButton.setBounds(btnLeft, btnY, btnDiam, btnDiam);
    savePresetButton.setBounds(btnLeft + stepX, btnY, btnDiam, btnDiam);
    deletePresetButton.setBounds(btnLeft + stepX * 2, btnY, btnDiam, btnDiam);

    // Strip bar inner controls aligned horizontally & vertically with the chassis reference
    auto stripInner = stripBarRect.reduced(juce::roundToInt(8.0f * uiScale),
                                           juce::roundToInt(3.0f * uiScale));

    // Right-side circular buttons (CHAOS + CAB IR) positioned on their chassis mounts
    const int rightBtnDiam = juce::jlimit(24,
                                          juce::jmax(24, stripInner.getHeight() - juce::roundToInt(4.0f * uiScale)),
                                          juce::roundToInt(34.0f * uiScale));
    const int rightBtnY = stripInner.getCentreY() - rightBtnDiam / 2;
    const int cabIrX = stripInner.getRight() - rightBtnDiam - juce::roundToInt(10.0f * uiScale);
    const int chaosX = cabIrX - rightBtnDiam - juce::roundToInt(18.0f * uiScale);

    irButtonRect    = juce::Rectangle<int>(cabIrX, rightBtnY, rightBtnDiam, rightBtnDiam);
    chaosButtonRect = juce::Rectangle<int>(chaosX, rightBtnY, rightBtnDiam, rightBtnDiam);

    // Left area before CHAOS button: left controls (CHANNEL..ATK) + 3 toggles (WAH, OCT, PITCH)
    const int leftAreaRight = chaosX - juce::roundToInt(14.0f * uiScale);
    const int leftAreaX = stripInner.getX() + juce::roundToInt(4.0f * uiScale);
    const int leftAreaW = juce::jmax(1, leftAreaRight - leftAreaX);

    if (!choices.empty()) {
        std::vector<size_t> leftIndices;
        std::vector<size_t> dynIndices;
        for (size_t i = 0; i < choices.size(); ++i) {
            if (choices[i].paramId == "wah_en"
                || choices[i].paramId == "oct_en"
                || choices[i].paramId == "ps_en") {
                dynIndices.push_back(i);
            } else {
                leftIndices.push_back(i);
            }
        }

        const int dynCount = static_cast<int>(dynIndices.size());
        const int leftCount = static_cast<int>(leftIndices.size());

        // Allocate ~36% of leftAreaW to the 3 toggle switches and ~64% to CHANNEL/BOOST/BOOST MODE/ATK
        const int dynTotalW = (dynCount > 0)
            ? juce::roundToInt(static_cast<float>(leftAreaW) * 0.36f)
            : 0;
        const int groupGap = (leftCount > 0 && dynCount > 0)
            ? juce::roundToInt(14.0f * uiScale)
            : 0;
        const int leftTotalW = juce::jmax(1, leftAreaW - dynTotalW - groupGap);

        if (leftCount > 0) {
            const int leftGap = juce::roundToInt(6.0f * uiScale);
            const int colW = juce::jmax(1, (leftTotalW - leftGap * (leftCount - 1)) / leftCount);
            for (int i = 0; i < leftCount; ++i) {
                const int x = leftAreaX + i * (colW + leftGap);
                const int w = (i + 1 == leftCount)
                    ? juce::jmax(1, (leftAreaX + leftTotalW) - x)
                    : colW;
                choices[leftIndices[static_cast<size_t>(i)]].bounds =
                    juce::Rectangle<int>(x, stripInner.getY(), w, stripInner.getHeight());
            }
        }

        if (dynCount > 0) {
            const int dynStartX = leftAreaX + leftTotalW + groupGap;
            const int dynGap = juce::roundToInt(6.0f * uiScale);
            const int slotW = juce::jmax(1, (dynTotalW - dynGap * (dynCount - 1)) / dynCount);
            for (int k = 0; k < dynCount; ++k) {
                const int sx = dynStartX + k * (slotW + dynGap);
                const int sw = (k + 1 == dynCount)
                    ? juce::jmax(1, (dynStartX + dynTotalW) - sx)
                    : slotW;
                choices[dynIndices[static_cast<size_t>(k)]].bounds =
                    juce::Rectangle<int>(sx, stripInner.getY(), sw, stripInner.getHeight());
            }
        }
    }

    auto layoutRow = [uiScale](const juce::Rectangle<int>& sec,
                               std::vector<KnobSlot>& list,
                               size_t startIdx, size_t count) {
        if (sec.isEmpty() || startIdx >= list.size())
            return;
        const size_t endIdx = juce::jmin(list.size(), startIdx + count);
        const int n = static_cast<int>(endIdx - startIdx);
        if (n <= 0)
            return;

        const int horizontalInset = juce::roundToInt(20.0f * uiScale);
        const int topPad = juce::roundToInt(36.0f * uiScale);
        const int bottomPad = juce::roundToInt(10.0f * uiScale);

        const auto contentRect = sec.reduced(horizontalInset, 0)
                                    .withTrimmedTop(topPad)
                                    .withTrimmedBottom(bottomPad);

        const float cellW = static_cast<float>(contentRect.getWidth()) / static_cast<float>(n);
        const int labelH = juce::roundToInt(14.0f * uiScale);
        const int valueH = juce::roundToInt(15.0f * uiScale);
        const int gapY = juce::roundToInt(3.0f * uiScale);

        for (int i = 0; i < n; ++i) {
            auto& slot = list[startIdx + static_cast<size_t>(i)];

            const int cellLeft = juce::roundToInt(static_cast<float>(contentRect.getX()) + i * cellW);
            const int cellRight = juce::roundToInt(static_cast<float>(contentRect.getX()) + (i + 1) * cellW);
            const auto cell = juce::Rectangle<int>(cellLeft, contentRect.getY(),
                                                   juce::jmax(1, cellRight - cellLeft),
                                                   contentRect.getHeight());

            const int knobAreaTop = cell.getY() + labelH + gapY;
            const int knobAreaH = juce::jmax(24, cell.getHeight() - labelH - valueH - gapY * 2);
            const float widthFactor = (n > 12) ? 0.78f : 0.80f;
            const int maxByWidth = juce::roundToInt(cell.getWidth() * widthFactor);
            const int knobDiam = juce::jlimit(20, juce::jmax(20, juce::jmin(maxByWidth, knobAreaH)),
                                              juce::jmin(cell.getWidth() - 8, knobAreaH));

            slot.bounds = juce::Rectangle<int>(
                cell.getCentreX() - knobDiam / 2,
                knobAreaTop + (knobAreaH - knobDiam) / 2,
                knobDiam,
                knobDiam);

            if (slot.slider != nullptr) {
                const auto fullControlBounds = juce::Rectangle<int>(
                    cell.getX() + 1,
                    knobAreaTop,
                    juce::jmax(1, cell.getWidth() - 2),
                    juce::jmax(24, knobAreaH + valueH + gapY));
                slot.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false,
                                             juce::jmax(34, cell.getWidth() - 4), valueH);
                slot.slider->setBounds(fullControlBounds);
            }
        }
    };

    layoutRow(preampSectionRect, knobs, 0, 12);
    layoutRow(dynamicsSectionRect, knobs, 12, knobs.size() - 12);

    layoutDrawers();
}
