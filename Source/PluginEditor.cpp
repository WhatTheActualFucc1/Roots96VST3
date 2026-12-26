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
        const int frames = juce::jmax(1, knobStrip.getHeight() / juce::jmax(1, knobStrip.getWidth()));
        const int frameIdx = juce::jlimit(0, frames - 1,
                                          juce::roundToInt(juce::jlimit(0.0f, 1.0f, sliderPos) * (frames - 1)));
        const auto frame = Roots96Ui::extractStripFrame(knobStrip, frameIdx, frames);
        g.drawImage(frame, knobRect, juce::RectanglePlacement::centred);
        return;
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
        g.drawImage(img, r, juce::RectanglePlacement::stretchToFit);
        g.setColour(juce::Colour(0x99000000));
        g.fillRoundedRectangle(r, 3.0f);
        g.setColour(juce::Colour(0x55ffffff));
        g.drawRoundedRectangle(r.reduced(0.6f), 3.0f, 1.0f);
        return;
    }

    const juce::Colour base = backgroundColour.isTransparent() ? juce::Colour(0xff1b1e26) : backgroundColour;
    g.setColour(shouldDrawButtonAsDown ? base.brighter(0.18f) : base);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0x88ffffff) : juce::Colour(0x38ffffff));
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

const std::array<Roots96AudioProcessorEditor::FactoryPreset, 4>& getFactoryPresets() {
    static const std::array<Roots96AudioProcessorEditor::FactoryPreset, 4> presets {{
        { "Groove", 0, 1, 3, 2, 0, 0, 0,
          5.0f, 6.5f, 4.5f, 6.5f, 6.0f, 5.5f, 5.0f, 4.5f, 5.5f, 4.5f, 4.5f, 5.5f,
          6.0f, 4.0f, 6.0f, 6.0f, 5.5f, 3.5f, 2.5f,
          4.0f, 4.5f, 5.5f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Tight Riff", 0, 1, 3, 2, 0, 0, 0,
          5.5f, 7.2f, 4.0f, 7.6f, 7.2f, 6.4f, 6.8f, 6.0f, 7.4f, 3.8f, 5.0f, 5.5f,
          6.8f, 4.8f, 6.2f, 6.5f, 6.8f, 4.2f, 2.0f,
          5.2f, 5.5f, 6.0f, 6.5f, 7.0f, 8.0f, 7.0f, 6.5f },

        { "Drop Octave", 1, 1, 3, 3, 0, 1, 1,
          5.0f, 6.8f, 5.2f, 7.0f, 6.6f, 6.0f, 5.8f, 5.0f, 8.2f, 3.5f, 5.2f, 5.0f,
          5.4f, 3.6f, 6.5f, 6.8f, 7.5f, 4.8f, 1.8f,
          4.6f, 4.8f, 6.2f, 6.5f, 7.0f, 8.0f, 8.0f, 7.5f },

        { "Rage Wah", 1, 1, 0, 1, 1, 0, 1,
          5.2f, 7.8f, 4.2f, 7.8f, 5.2f, 7.2f, 5.5f, 7.0f, 5.0f, 4.8f, 5.8f, 5.2f,
          5.2f, 6.4f, 6.8f, 7.2f, 4.5f, 3.2f, 3.2f,
          5.8f, 5.2f, 6.8f, 7.4f, 8.6f, 8.5f, 8.5f, 7.0f }
    }};
    return presets;
}
} // namespace

Roots96AudioProcessorEditor::Roots96AudioProcessorEditor(Roots96AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    loadUserPresets();
    buildControls();
    buildIrDrawerControls();
    buildPresetBar();
    loadSprites();
    configureTooltips();

    for (auto& t : toggles) {
        if (t.button)
            t.button->setVisible(false);
    }
    for (auto& c : choices) {
        if (c.combo)
            c.combo->setVisible(false);
    }
    for (auto& k : irKnobs) {
        if (k.slider)
            k.slider->setVisible(false);
    }

    setResizable(true, true);
    setResizeLimits(1024, 580, 2100, 1200);
    setSize(1360, 740);

    startTimerHz(20);
}

Roots96AudioProcessorEditor::~Roots96AudioProcessorEditor() {
    stopTimer();
    savePresetDialog.reset();

    presetBox.setLookAndFeel(nullptr);
    applyPresetButton.setLookAndFeel(nullptr);
    savePresetButton.setLookAndFeel(nullptr);
    deletePresetButton.setLookAndFeel(nullptr);

    for (auto& k : knobs) {
        if (k.slider)
            k.slider->setLookAndFeel(nullptr);
    }
    for (auto& k : irKnobs) {
        if (k.slider)
            k.slider->setLookAndFeel(nullptr);
    }
    for (auto& c : choices) {
        if (c.combo)
            c.combo->setLookAndFeel(nullptr);
    }
    for (auto& t : toggles) {
        if (t.button)
            t.button->setLookAndFeel(nullptr);
    }
}

bool Roots96AudioProcessorEditor::isToggleEffectParam(const juce::String& paramId) const noexcept {
    return paramId == "boost_en" || paramId == "wah_en" || paramId == "oct_en" || paramId == "ps_en";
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
    for (const auto& p : factory) {
        presetBox.addItem(p.name, nextId++);
    }
    if (!userPresets.empty()) {
        presetBox.addSeparator();
        for (const auto& p : userPresets) {
            presetBox.addItem(u8("[User] ") + p.name, nextId++);
        }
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

    applyPresetButton.setButtonText("LOAD");
    applyPresetButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff23262e));
    applyPresetButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xfffff6e5));
    applyPresetButton.setTooltip(u8("Загрузить выбранный пресет"));
    applyPresetButton.onClick = [this]() {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            applyPresetByIndex(id - 1);
    };
    addAndMakeVisible(applyPresetButton);

    savePresetButton.setButtonText("SAVE");
    savePresetButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1a1d24));
    savePresetButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe6dfd0));
    savePresetButton.setTooltip(u8("Сохранить текущие настройки как пользовательский пресет"));
    savePresetButton.onClick = [this]() { openSavePresetDialog(); };
    addAndMakeVisible(savePresetButton);

    deletePresetButton.setButtonText("DEL");
    deletePresetButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff221618));
    deletePresetButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe6b8b8));
    deletePresetButton.setTooltip(u8("Удалить выбранный пользовательский пресет"));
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

    bool needsRepaint = false;
    if (chIdx != lastChannelIndex || pwr != lastPowerState) {
        lastChannelIndex = chIdx;
        lastPowerState = pwr;
        if (spriteLookAndFeel) {
            spriteLookAndFeel->setAccentColour(
                pwr ? getChannelColour(chIdx, chName) : juce::Colour(0xff6b707a));
        }
        needsRepaint = true;
    }

    const float target = irDrawerOpen ? 1.0f : 0.0f;
    if (std::abs(irDrawerProgress - target) > 0.002f) {
        irDrawerProgress += (target - irDrawerProgress) * 0.28f;
        layoutIrDrawer();
        needsRepaint = true;
    } else if (irDrawerProgress != target) {
        irDrawerProgress = target;
        layoutIrDrawer();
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
               ? juce::Colour(0xffff3b30)
               : juce::Colour(0xffe0b84c);
}

void Roots96AudioProcessorEditor::loadSprites() {
    backgroundSprite   = loadImageFromBinary("roots96_panel_bg_png");
    plateBgSprite      = loadImageFromBinary("roots96_plate_bg_png");
    plateDarkBgSprite  = loadImageFromBinary("roots96_plate_dark_bg_png");
    logoSprite         = loadFirstValidImage({ "logo_strip_png", "roots96_logo_strip_png", "logo_strip" });
    logoBezelSprite    = loadImageFromBinary("roots96_logo_bezel_strip_png");
    dividerStripSprite = loadImageFromBinary("roots96_divider_strip_png");
    screwStripSprite   = loadImageFromBinary("roots96_screw_strip_png");
    ledStripSprite     = loadImageFromBinary("roots96_led_strip_png");
    badgeStripSprite   = loadFirstValidImage({ "badge_strip_png", "roots96_badge_strip_png" });
    atkFrameSprite     = loadImageFromBinary("roots96_atk_frame_png");
    boostFrameSprite   = loadImageFromBinary("roots96_boost_frame_png");
    meterFrameSprite   = loadImageFromBinary("roots96_meter_frame_strip_png");
    statusFrameSprite  = loadImageFromBinary("roots96_status_frame_png");
    glowStripSprite    = loadImageFromBinary("roots96_glow_strip_png");

    knobSprite   = loadImageFromBinary("roots96_knob_strip_png");
    toggleSprite = loadImageFromBinary("roots96_btn_md_strip_png");

    if (knobSprite.isValid() || toggleSprite.isValid()) {
        spriteLookAndFeel = std::make_unique<SpriteLookAndFeel>(knobSprite, toggleSprite);
        spriteLookAndFeel->setAccentColour(getChannelColour(0, "JUNGLE"));

        if (knobSprite.isValid()) {
            for (auto& k : knobs) {
                if (k.slider)
                    k.slider->setLookAndFeel(spriteLookAndFeel.get());
            }
            for (auto& k : irKnobs) {
                if (k.slider)
                    k.slider->setLookAndFeel(spriteLookAndFeel.get());
            }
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
    const struct { const char* id; const char* lbl; } defs[] {
        { "ir_mix", "MIX" },
        { "ir_trim", "TRIM" },
        { "ir_hpf",  "HPF" },
        { "ir_lpf",  "LPF" }
    };

    for (const auto& d : defs) {
        IrKnob k;
        k.paramId = d.id;
        k.label = d.lbl;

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
            audioProcessor.apvts, d.id, *k.slider);

        irKnobs.push_back(std::move(k));
    }
}

void Roots96AudioProcessorEditor::configureTooltips() {
    auto tipForParam = [](const juce::String& id, const juce::String& fallback) -> juce::String {
        if (id == "power")       return u8("Питание / байпас");
        if (id == "channel")     return u8("Канал: Jungle / Rage");
        if (id == "boost_en")    return u8("Тумблер входного бустера");
        if (id == "boost_char")  return u8("Характер бустера");
        if (id == "atk_step")    return u8("Шаг детектора атаки");
        if (id == "wah_en")      return u8("Тумблер авто-квакушки");
        if (id == "oct_en")      return u8("Тумблер октавера");
        if (id == "ps_en")       return u8("Тумблер питч-хаоса / шума");

        if (id == "input_trim")  return u8("Входной уровень");
        if (id == "preamp_gain") return u8("Гейн преампа");
        if (id == "headroom")    return u8("Запас по перегрузке");
        if (id == "grind")       return u8("Зерно и верхняя середина");
        if (id == "thump")       return u8("Кач и суб-низ");
        if (id == "bite")        return u8("Атака медиатора");
        if (id == "clank")       return u8("Щелчок струн");
        if (id == "mid_roar")    return u8("Рёв середины");
        if (id == "tight")       return u8("Подрезка низа");
        if (id == "amp_sag")     return u8("Просадка питания");
        if (id == "air")         return u8("Воздух ВЧ");
        if (id == "output")      return u8("Выходной уровень");

        if (id == "bass")        return u8("Низкие частоты");
        if (id == "mid")         return u8("Средние частоты");
        if (id == "treble")      return u8("Высокие частоты");
        if (id == "presence")    return u8("Присутствие");
        if (id == "low_mid_cut") return u8("Вырез нижней середины");
        if (id == "gate_thr")    return u8("Порог гейта");
        if (id == "gate_rel")    return u8("Релиз гейта");

        if (id == "boost_drv")   return u8("Драйв бустера");
        if (id == "boost_lvl")   return u8("Уровень бустера");
        if (id == "boost_tone")  return u8("Тембр бустера");
        if (id == "wah_sens")    return u8("Чувствительность wah");
        if (id == "wah_peak")    return u8("Пик фильтра wah");
        if (id == "wah_mix")     return u8("Подмес wah");
        if (id == "ps_sens")     return u8("Чувствительность питча");
        if (id == "ps_depth")    return u8("Глубина питч-хаоса");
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
    for (const auto& path : files) {
        if (path.toLowerCase().endsWith(".wav"))
            return true;
    }
    return false;
}

void Roots96AudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int) {
    for (const auto& path : files) {
        const juce::File f(path);
        if (f.existsAsFile() && f.hasFileExtension(".wav")) {
            audioProcessor.loadImpulseResponse(f);
            irDrawerOpen = true;
            layoutIrDrawer();
            repaint();
            break;
        }
    }
}

bool Roots96AudioProcessorEditor::handleIrDrawerMouseDown(const juce::MouseEvent& event) {
    const auto pos = event.getPosition();

    if (irButtonRect.contains(pos)) {
        irDrawerOpen = !irDrawerOpen;
        layoutIrDrawer();
        repaint();
        return true;
    }

    if (irDrawerProgress <= 0.05f)
        return false;

    if (!irDrawerRect.contains(pos)) {
        irDrawerOpen = false;
        layoutIrDrawer();
        repaint();
        return true;
    }

    if (irCloseRect.contains(pos)) {
        irDrawerOpen = false;
        layoutIrDrawer();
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

void Roots96AudioProcessorEditor::mouseDown(const juce::MouseEvent& event) {
    if (handleIrDrawerMouseDown(event))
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
            repaint();
        }
        return;
    }
}

void Roots96AudioProcessorEditor::drawToggleSwitch(juce::Graphics& g,
                                                   const juce::Rectangle<float>& bounds,
                                                   const juce::String& label,
                                                   bool isOn,
                                                   juce::Colour ledColour) const {
    g.setColour(juce::Colour(0xff121317));
    g.fillRoundedRectangle(bounds, 2.0f);
    g.setColour(isOn ? ledColour.withAlpha(0.65f) : juce::Colour(0x28ffffff));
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
        g.setColour(juce::Colour(0xc807080a));
        g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y),
                               static_cast<float>(slotW), static_cast<float>(h), 1.0f);
        g.setColour(tint.withAlpha(0.18f));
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

void Roots96AudioProcessorEditor::layoutIrDrawer() {
    const int drawerW = 304;
    const int visibleW = juce::roundToInt(drawerW * irDrawerProgress);
    irDrawerRect = juce::Rectangle<int>(getWidth() - visibleW, 0, drawerW, getHeight());

    const bool drawerActive = irDrawerProgress > 0.02f;
    const bool showControls = irDrawerProgress > 0.35f;

    const bool showPresets = !drawerActive || !presetPanelRect.intersects(irDrawerRect);
    presetBox.setVisible(showPresets);
    applyPresetButton.setVisible(showPresets);
    savePresetButton.setVisible(showPresets);
    deletePresetButton.setVisible(showPresets);

    for (auto& k : knobs) {
        if (k.slider == nullptr)
            continue;
        const bool overlapsDrawer = drawerActive && k.bounds.intersects(irDrawerRect);
        k.slider->setVisible(!overlapsDrawer);
    }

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
            irKnobs[i].slider->setVisible(showControls);
        }
    }
}

void Roots96AudioProcessorEditor::paintIrDrawer(juce::Graphics& g, juce::Colour accent) {
    if (irDrawerProgress <= 0.001f)
        return;

    g.setColour(juce::Colours::black.withAlpha(0.55f * irDrawerProgress));
    g.fillRect(getLocalBounds());

    const auto panel = irDrawerRect.toFloat();
    g.setColour(juce::Colour(0xff0d0e12));
    g.fillRect(panel);

    g.setColour(accent.withAlpha(0.90f));
    g.drawLine(panel.getX(), panel.getY(), panel.getX(), panel.getBottom(), 1.8f);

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
        g.setColour(highlight ? accent.withAlpha(0.8f) : juce::Colour(0x28ffffff));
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

    const bool rageMode = isRageChannel(channelIndex, channelName);
    const bool powerOn = (!toggles.empty() && toggles[0].button)
                             ? toggles[0].button->getToggleState()
                             : true;
    const juce::Colour chanColour = powerOn ? getChannelColour(channelIndex, channelName)
                                            : juce::Colour(0xff6b707a);

    const juce::String boostCharText = [&]() -> juce::String {
        for (const auto& c : choices) {
            if (c.paramId == "boost_char" && c.combo != nullptr)
                return c.combo->getText();
        }
        return {};
    }();
    const juce::Colour boostLedColour = powerOn
                                          ? getBoostCharColour(boostCharText, chanColour)
                                          : juce::Colour(0xff6b707a);

    const bool drawerActive = irDrawerProgress > 0.02f;

    if (!headBannerRect.isEmpty()) {
        if (plateBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(0.95f);
            g.drawImage(plateBgSprite, headBannerRect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        if (rageMode) {
            g.setColour(juce::Colour(0xd0090a0d));
            g.fillRect(headBannerRect);
        }
        g.setColour(juce::Colour(0xaa000000));
        g.drawRect(headBannerRect.toFloat(), 1.5f);

        const auto chassis = headBannerRect.reduced(34, 34);
        g.setColour(juce::Colour(0xf00c0d10));
        g.fillRoundedRectangle(chassis.toFloat(), 4.0f);
        g.setColour(juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(chassis.toFloat(), 4.0f, 1.0f);

        if (!headBadgeRect.isEmpty()) {
            const auto leftVents = juce::Rectangle<int>(
                chassis.getX() + 10, chassis.getY() + 8,
                juce::jmax(0, headBadgeRect.getX() - chassis.getX() - 20),
                chassis.getHeight() - 16);
            const auto rightVents = juce::Rectangle<int>(
                headBadgeRect.getRight() + 10, chassis.getY() + 8,
                juce::jmax(0, chassis.getRight() - headBadgeRect.getRight() - 20),
                chassis.getHeight() - 16);

            if (!leftVents.isEmpty())
                drawVentSlots(g, leftVents, chanColour);
            if (!rightVents.isEmpty())
                drawVentSlots(g, rightVents, chanColour);

            const auto badgeFloat = headBadgeRect.toFloat();
            if (powerOn) {
                juce::ColourGradient halo(chanColour.withAlpha(0.24f),
                                          badgeFloat.getCentreX(),
                                          badgeFloat.getCentreY(),
                                          juce::Colours::transparentBlack,
                                          badgeFloat.getCentreX(),
                                          badgeFloat.getBottom() + 26.0f,
                                          true);
                g.setGradientFill(halo);
                g.fillRoundedRectangle(badgeFloat.expanded(14.0f, 7.0f), 9.0f);
            }

            juce::ColourGradient plateGrad(juce::Colour(0xff181a1f), badgeFloat.getX(), badgeFloat.getY(),
                                           juce::Colour(0xff090a0d), badgeFloat.getX(), badgeFloat.getBottom(), false);
            g.setGradientFill(plateGrad);
            g.fillRoundedRectangle(badgeFloat, 5.0f);

            g.setColour(chanColour.withAlpha(0.85f));
            g.drawRoundedRectangle(badgeFloat.reduced(0.6f), 5.0f, 1.2f);

            const int logoFrameIdx = !powerOn ? 0 : (rageMode ? 2 : 1);
            const auto titleRect = badgeFloat.reduced(16.0f, 10.0f).withTrimmedBottom(6.0f);

            if (logoSprite.isValid()) {
                const int w = logoSprite.getWidth();
                const int h = logoSprite.getHeight();
                juce::Image frame = logoSprite;

                if (w > 0 && h >= 3) {
                    const int frameH = h / 3;
                    const int y = juce::jlimit(0, h - frameH, logoFrameIdx * frameH);
                    const juce::Image cut = logoSprite.getClippedImage(juce::Rectangle<int>(0, y, w, frameH));
                    if (cut.isValid())
                        frame = cut;
                }

                g.drawImage(frame, titleRect, juce::RectanglePlacement::centred);
            } else {
                juce::GlyphArrangement glyphs;
                const auto badgeFont = Roots96Ui::makeBadgeFont(38.0f);
                glyphs.addJustifiedText(badgeFont,
                                        "ROOTS-96",
                                        titleRect.getX(),
                                        titleRect.getY() + badgeFont.getAscent() - 2.0f,
                                        titleRect.getWidth(),
                                        juce::Justification::centred);
                juce::Path titlePath;
                glyphs.createPath(titlePath);

                g.setColour(juce::Colour(0xf0000000));
                g.fillPath(titlePath, juce::AffineTransform::translation(0.0f, 2.5f));
                g.setColour(juce::Colour(0xfffff7e8));
                g.fillPath(titlePath);
            }

            auto ledRect = badgeFloat;
            const auto ledStrip = ledRect.removeFromBottom(3.0f).reduced(18.0f, 0.0f);
            g.setColour(chanColour);
            g.fillRoundedRectangle(ledStrip, 1.5f);
        }

        if (!presetPanelRect.isEmpty() && (!drawerActive || !presetPanelRect.intersects(irDrawerRect))) {
            const auto pf = presetPanelRect.toFloat();
            g.setColour(juce::Colour(0xf0101216));
            g.fillRoundedRectangle(pf, 4.0f);
            g.setColour(juce::Colour(0x30ffffff));
            g.drawRoundedRectangle(pf.reduced(0.6f), 4.0f, 1.0f);

            g.setColour(juce::Colour(0xffe6dfd0));
            g.setFont(Roots96Ui::makePanelFont(9.0f, true));
            g.drawText("PRESETS", presetPanelRect.getX() + 8, presetPanelRect.getY() + 4,
                       120, 12, juce::Justification::centredLeft);
        }
    }

    if (!stripBarRect.isEmpty()) {
        g.setColour(juce::Colour(0xf60b0c0f));
        g.fillRect(stripBarRect);
        g.setColour(juce::Colour(0x28ffffff));
        g.drawRect(stripBarRect.toFloat(), 1.0f);

        g.setColour(juce::Colour(0xfff5ebd6));
        g.setFont(Roots96Ui::makePanelFont(12.0f, true));
        g.drawText("ROOTS-96", stripBarRect.getX() + 14, stripBarRect.getY() + 12, 110, 18,
                   juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff9c9587));
        g.setFont(Roots96Ui::makePanelFont(8.5f));
        g.drawText("CUSTOM AMPLIFIER PLATFORM", stripBarRect.getX() + 14, stripBarRect.getY() + 32, 165, 14,
                   juce::Justification::centredLeft);

        if (!toggles.empty()) {
            drawToggleSwitch(g, toggles[0].bounds.toFloat(), "PWR", powerOn, chanColour);
        }

        for (const auto& c : choices) {
            if (c.combo == nullptr)
                continue;
            const auto r = c.bounds.toFloat();
            const int idx = c.combo->getSelectedItemIndex();
            const bool isToggle = isToggleEffectParam(c.paramId);

            if (isToggle) {
                const bool active = idx > 0;
                const juce::Colour led = (c.paramId == "boost_en") ? boostLedColour : chanColour;
                drawToggleSwitch(g, r, c.label, active, led);
            } else {
                const juce::Colour plateColour = (c.paramId == "boost_char")
                                                     ? getBoostCharColour(c.combo->getText(), chanColour)
                                                     : chanColour;
                const bool active = (c.paramId == "channel") ? rageMode : (idx > 0);
                const juce::String valText = c.combo->getText().toUpperCase();

                g.setColour(active ? juce::Colour(0xff1e2026) : juce::Colour(0xff141519));
                g.fillRoundedRectangle(r, 2.0f);
                g.setColour(active ? plateColour.withAlpha(0.75f) : juce::Colour(0x28ffffff));
                g.drawRoundedRectangle(r.reduced(0.6f), 2.0f, 1.0f);

                g.setColour(active ? plateColour : juce::Colour(0xffd6cec0));
                g.setFont(Roots96Ui::makePanelFont(9.5f, true));
                g.drawFittedText(c.label + ": " + valText, r.reduced(4.0f, 1.0f).toNearestInt(),
                                 juce::Justification::centred, 1);
            }
        }

        if (!irButtonRect.isEmpty()) {
            auto* irEnRaw = audioProcessor.apvts.getRawParameterValue("ir_en");
            const bool irOn = irEnRaw != nullptr && irEnRaw->load() > 0.5f;
            const bool active = irDrawerOpen || irOn;
            const auto r = irButtonRect.toFloat();
            g.setColour(active ? juce::Colour(0xff23262e) : juce::Colour(0xff141519));
            g.fillRoundedRectangle(r, 2.0f);
            g.setColour(active ? chanColour.withAlpha(0.85f) : juce::Colour(0x28ffffff));
            g.drawRoundedRectangle(r.reduced(0.6f), 2.0f, 1.0f);
            g.setColour(active ? chanColour : juce::Colour(0xfff5ebd6));
            g.setFont(Roots96Ui::makePanelFont(9.5f, true));
            g.drawText(irOn ? "IR: ON" : "IR", irButtonRect, juce::Justification::centred);
        }
    }

    auto drawSection = [&](const juce::Rectangle<int>& rect, const juce::String& title) {
        if (rect.isEmpty())
            return;

        g.setColour(juce::Colour(0xff07080a));
        g.fillRect(rect);

        if (plateDarkBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(0.36f);
            g.drawImage(plateDarkBgSprite, rect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }

        g.setColour(juce::Colour(0xa8050608));
        g.fillRect(rect);

        g.setColour(juce::Colour(0x24ffffff));
        g.drawRect(rect.toFloat(), 1.0f);

        g.setColour(juce::Colour(0xffd6cec0));
        g.setFont(Roots96Ui::makePanelFont(10.5f, true));
        g.drawText(title, rect.getX() + 14, rect.getY() + 7, rect.getWidth() - 28, 16,
                   juce::Justification::centredLeft);

        if (dividerStripSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(0.45f);
            g.drawImage(Roots96Ui::extractStripFrame(dividerStripSprite, 0),
                        juce::Rectangle<float>(static_cast<float>(rect.getX() + 10),
                                               static_cast<float>(rect.getY() + 26),
                                               static_cast<float>(rect.getWidth() - 20), 4.0f),
                        juce::RectanglePlacement::stretchToFit);
        }
    };

    drawSection(preampSectionRect, "01 // PREAMP & VOICING");
    drawSection(dynamicsSectionRect, "02 // DYNAMICS, AUTO-WAH & DYNAMIC PITCH");

    if (screwStripSprite.isValid()) {
        const int s = 12;
        const juce::Point<int> corners[4] {
            { 6, 6 },
            { getWidth() - s - 6, 6 },
            { 6, getHeight() - s - 6 },
            { getWidth() - s - 6, getHeight() - s - 6 }
        };
        for (int i = 0; i < 4; ++i) {
            g.drawImage(Roots96Ui::extractStripFrame(screwStripSprite, i),
                        juce::Rectangle<float>(static_cast<float>(corners[i].x),
                                               static_cast<float>(corners[i].y),
                                               static_cast<float>(s), static_cast<float>(s)),
                        juce::RectanglePlacement::centred);
        }
    }

    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    for (const auto& k : knobs) {
        if (drawerActive && k.bounds.intersects(irDrawerRect))
            continue;
        const auto lbl = k.bounds.withY(k.bounds.getY() - 18).withHeight(14);
        g.setColour(juce::Colour(0xffe6dfd0));
        g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
    }

    paintIrDrawer(g, chanColour);
}

void Roots96AudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(14);

    const int bannerH = juce::jlimit(148, 224, area.getHeight() / 3);
    headBannerRect = area.removeFromTop(bannerH);

    const int presetW = 286;
    const int presetH = 60;
    const int presetX = headBannerRect.getRight() - presetW - 46;
    const int presetY = headBannerRect.getCentreY() - presetH / 2;
    presetPanelRect = juce::Rectangle<int>(presetX, presetY, presetW, presetH);

    const int btnW = 54;
    const int gapBtn = 4;
    const int comboW = juce::jmax(90, presetW - 16 - (btnW + gapBtn) * 3);
    presetBox.setBounds(presetX + 8, presetY + 22, comboW, 26);
    applyPresetButton.setBounds(presetBox.getRight() + gapBtn, presetY + 22, btnW, 26);
    savePresetButton.setBounds(applyPresetButton.getRight() + gapBtn, presetY + 22, btnW, 26);
    deletePresetButton.setBounds(savePresetButton.getRight() + gapBtn, presetY + 22, btnW, 26);

    const int maxBadgeW = juce::jmax(220, (presetX - 16) - (headBannerRect.getX() + 46));
    const int badgeW = juce::jmin(520, maxBadgeW, juce::roundToInt(headBannerRect.getWidth() * 0.52f));
    const int badgeH = juce::jmin(118, headBannerRect.getHeight() - 48);
    const int badgeCenterX = juce::jmin(headBannerRect.getCentreX(), presetX - 24 - badgeW / 2);
    headBadgeRect = juce::Rectangle<int>(
        juce::jmax(headBannerRect.getX() + 46, badgeCenterX - badgeW / 2),
        headBannerRect.getCentreY() - badgeH / 2,
        badgeW, badgeH);

    area.removeFromTop(6);

    stripBarRect = area.removeFromTop(66);
    auto stripInner = stripBarRect.reduced(12, 8);
    stripInner.removeFromLeft(174);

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

    layoutIrDrawer();
}
