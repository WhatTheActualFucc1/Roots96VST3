#include "PluginEditor.h"
#include <array>

#if ROOTS96_HAS_BINARY_ASSETS
#include "BinaryData.h"
#endif

namespace {
juce::Image loadImageFromBinary(const char* resourceName) {
#if ROOTS96_HAS_BINARY_ASSETS
    int size = 0;
    const char* data = Roots96BinaryData::getNamedResource(resourceName, size);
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

juce::String u8(const char* s) {
    return juce::String::fromUTF8(s);
}

const std::array<Roots96AudioProcessorEditor::FactoryPreset, 4>& getFactoryPresets() {
    static const std::array<Roots96AudioProcessorEditor::FactoryPreset, 4> presets {{
        // 1. Groove
        { "Groove", 0, 1, 0, 2, 0, 0, 0,
          5.0f, 6.5f, 5.5f, 6.5f, 7.2f, 5.8f, 5.2f, 6.0f, 6.2f, 4.5f, 5.0f, 5.5f,
          6.2f, 5.5f, 5.8f, 5.2f, 4.8f, 4.0f, 3.0f,
          4.5f, 5.0f, 5.5f, 5.0f, 5.5f, 3.0f, 3.5f, 2.0f },

        // 2. Wah Lead
        { "Wah Lead", 0, 1, 1, 3, 1, 0, 0,
          5.4f, 7.2f, 5.8f, 6.8f, 6.2f, 7.0f, 5.8f, 6.6f, 6.0f, 4.2f, 6.5f, 5.8f,
          5.4f, 6.4f, 6.8f, 6.0f, 4.5f, 3.8f, 2.5f,
          5.5f, 5.8f, 6.2f, 8.0f, 7.5f, 7.2f, 3.0f, 2.5f },

        // 3. Drop Octave
        { "Drop Octave", 1, 1, 0, 4, 0, 1, 0,
          5.8f, 8.0f, 4.5f, 8.2f, 8.4f, 6.8f, 7.4f, 7.5f, 7.2f, 5.2f, 5.8f, 5.5f,
          7.0f, 5.0f, 6.0f, 6.0f, 5.8f, 5.0f, 2.2f,
          6.5f, 6.0f, 5.8f, 5.0f, 6.0f, 2.0f, 6.5f, 6.0f },

        // 4. Initial
        { "Initial", 0, 0, 0, 0, 0, 0, 0,
          5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f,
          5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 3.0f, 2.5f,
          5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 0.0f, 5.0f, 0.0f }
    }};
    return presets;
}
} // namespace

Roots96AudioProcessorEditor::Roots96AudioProcessorEditor(Roots96AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    buildControls();
    buildPresetBar();
    loadSprites();
    configureTooltips();

    setResizable(true, true);
    setResizeLimits(980, 560, 2100, 1200);
    setSize(1360, 740);

    startTimerHz(20);
}

Roots96AudioProcessorEditor::~Roots96AudioProcessorEditor() {
    stopTimer();

    presetBox.setLookAndFeel(nullptr);
    applyPresetButton.setLookAndFeel(nullptr);

    for (auto& k : knobs) {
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

void Roots96AudioProcessorEditor::buildPresetBar() {
    const auto& presets = getFactoryPresets();
    presetBox.clear(juce::dontSendNotification);
    for (size_t i = 0; i < presets.size(); ++i) {
        presetBox.addItem(presets[i].name, static_cast<int>(i + 1));
    }
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff131418));
    presetBox.setColour(juce::ComboBox::textColourId, juce::Colour(0xfff7efe0));
    presetBox.setColour(juce::ComboBox::outlineColourId, juce::Colour(0x88d7b36a));
    presetBox.setTooltip(u8("JSFX пресеты: Groove, Wah Lead, Drop Octave, Initial"));
    addAndMakeVisible(presetBox);

    applyPresetButton.setTooltip(u8("Загрузить выбранный пресет"));
    applyPresetButton.onClick = [this]() {
        const int id = presetBox.getSelectedId();
        if (id > 0)
            applyFactoryPreset(id - 1);
    };
    addAndMakeVisible(applyPresetButton);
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

void Roots96AudioProcessorEditor::applyFactoryPreset(int presetIndex) {
    const auto& presets = getFactoryPresets();
    if (presetIndex < 0 || presetIndex >= static_cast<int>(presets.size()))
        return;

    const auto& pr = presets[static_cast<size_t>(presetIndex)];

    setChoiceIndex("channel", pr.channelIdx);
    setChoiceIndex("boost_en", pr.boostEnIdx);
    setChoiceIndex("boost_char", pr.boostCharIdx);
    setChoiceIndex("atk_step", pr.atkStepIdx);
    setChoiceIndex("wah_en", pr.wahEnIdx);
    setChoiceIndex("oct_en", pr.octEnIdx);
    setChoiceIndex("ps_en", pr.psEnIdx);

    setParamValue("input_trim", pr.inputTrim);
    setParamValue("preamp_gain", pr.preampGain);
    setParamValue("headroom", pr.headroom);
    setParamValue("grind", pr.grind);
    setParamValue("thump", pr.thump);
    setParamValue("bite", pr.bite);
    setParamValue("clank", pr.clank);
    setParamValue("mid_roar", pr.midRoar);
    setParamValue("tight", pr.tight);
    setParamValue("amp_sag", pr.ampSag);
    setParamValue("air", pr.air);
    setParamValue("output", pr.output);

    setParamValue("bass", pr.bass);
    setParamValue("mid", pr.mid);
    setParamValue("treble", pr.treble);
    setParamValue("presence", pr.presence);
    setParamValue("low_mid_cut", pr.lowMidCut);
    setParamValue("gate_thr", pr.gateThr);
    setParamValue("gate_rel", pr.gateRel);

    setParamValue("boost_drv", pr.boostDrv);
    setParamValue("boost_lvl", pr.boostLvl);
    setParamValue("boost_tone", pr.boostTone);
    setParamValue("wah_sens", pr.wahSens);
    setParamValue("wah_peak", pr.wahPeak);
    setParamValue("wah_mix", pr.wahMix);
    setParamValue("ps_sens", pr.psSens);
    setParamValue("ps_depth", pr.psDepth);

    repaint();
}

void Roots96AudioProcessorEditor::timerCallback() {
    const int chIdx = [&]() -> int {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->getIndex();
        }
        return 0;
    }();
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

    if (chIdx != lastChannelIndex || pwr != lastPowerState) {
        lastChannelIndex = chIdx;
        lastPowerState = pwr;
        if (spriteLookAndFeel) {
            spriteLookAndFeel->setAccentColour(
                pwr ? getChannelColour(chIdx, chName) : juce::Colour(0xff6b707a));
        }
        repaint();
    }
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
               ? juce::Colour(0xffff3b30) // Rage — красный
               : juce::Colour(0xffe0b84c); // Jungle — жёлтый/золото
}

void Roots96AudioProcessorEditor::loadSprites() {
    backgroundSprite   = loadImageFromBinary("roots96_panel_bg_png");
    plateBgSprite      = loadImageFromBinary("roots96_plate_bg_png");
    plateDarkBgSprite  = loadImageFromBinary("roots96_plate_dark_bg_png");
    logoSprite         = loadImageFromBinary("roots96_logo_strip_png");
    logoBezelSprite    = loadImageFromBinary("roots96_logo_bezel_strip_png");
    dividerStripSprite = loadImageFromBinary("roots96_divider_strip_png");
    screwStripSprite   = loadImageFromBinary("roots96_screw_strip_png");
    ledStripSprite     = loadImageFromBinary("roots96_led_strip_png");
    badgeStripSprite   = loadImageFromBinary("roots96_badge_strip_png");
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
        }

        if (toggleSprite.isValid()) {
            presetBox.setLookAndFeel(spriteLookAndFeel.get());
            applyPresetButton.setLookAndFeel(spriteLookAndFeel.get());

            for (auto& c : choices) {
                if (c.combo)
                    c.combo->setLookAndFeel(spriteLookAndFeel.get());
            }
            for (auto& t : toggles) {
                if (t.button)
                    t.button->setLookAndFeel(spriteLookAndFeel.get());
            }
        }
    }
}

void Roots96AudioProcessorEditor::addToggle(const char* paramId, const char* label) {
    ToggleSlot slot;
    slot.paramId = paramId;
    slot.label = label;

    slot.button = std::make_unique<juce::ToggleButton>(label);
    slot.button->setColour(juce::ToggleButton::textColourId, juce::Colour(0xfff2ece1));
    slot.button->setColour(juce::ToggleButton::tickColourId, juce::Colour(0xffe0b84c));

    if (spriteLookAndFeel && toggleSprite.isValid())
        slot.button->setLookAndFeel(spriteLookAndFeel.get());

    addAndMakeVisible(*slot.button);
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
        slot.combo->setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff131418));
        slot.combo->setColour(juce::ComboBox::textColourId, juce::Colour(0xfff2ece1));
        slot.combo->setColour(juce::ComboBox::outlineColourId, juce::Colour(0x55d7b36a));

        addAndMakeVisible(*slot.combo);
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

void Roots96AudioProcessorEditor::configureTooltips() {
    auto tipForParam = [](const juce::String& id, const juce::String& fallback) -> juce::String {
        if (id == "power")       return u8("Питание / байпас");
        if (id == "channel")     return u8("Канал: Jungle (светлый, жёлтый LED) / Rage (чёрный, красный LED)");
        if (id == "boost_en")    return u8("Входной бустер");
        if (id == "boost_char")  return u8("Характер бустера");
        if (id == "atk_step")    return u8("Шаг детектора атаки");
        if (id == "wah_en")      return u8("Авто-квакушка");
        if (id == "oct_en")      return u8("Октавер");
        if (id == "ps_en")       return u8("Питч-хаос / шум");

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

    for (auto& t : toggles) {
        if (t.button)
            t.button->setTooltip(t.label + ": " + tipForParam(t.paramId, t.label));
    }
    for (auto& c : choices) {
        if (c.combo)
            c.combo->setTooltip(c.label + ": " + tipForParam(c.paramId, c.label));
    }
    for (auto& k : knobs) {
        if (k.slider) {
            const auto range = k.slider->getRange();
            k.slider->setTooltip(k.label + ": " + tipForParam(k.paramId, k.label)
                                 + " (" + juce::String(range.getStart(), 1) + ".."
                                 + juce::String(range.getEnd(), 1) + ")");
        }
    }
}

void Roots96AudioProcessorEditor::drawVentSlots(juce::Graphics& g,
                                                 const juce::Rectangle<int>& area,
                                                 juce::Colour tint) const {
    const int slotW = 4;
    const int gap = 7;
    const int padY = 14;
    const int h = juce::jmax(10, area.getHeight() - padY * 2);
    const int y = area.getY() + padY;

    int x = area.getX() + 10;
    while (x + slotW <= area.getRight() - 10) {
        g.setColour(juce::Colour(0xaa090a0d));
        g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y),
                               static_cast<float>(slotW), static_cast<float>(h), 1.5f);
        g.setColour(tint.withAlpha(0.22f));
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

void Roots96AudioProcessorEditor::paint(juce::Graphics& g) {
    const auto full = getLocalBounds().toFloat();

    if (backgroundSprite.isValid()) {
        g.drawImage(backgroundSprite, full, juce::RectanglePlacement::stretchToFit);
    } else {
        drawSpriteFallbackBackground(g);
    }

    const int channelIndex = [&]() -> int {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->getIndex();
        }
        return 0;
    }();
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

    if (!headBannerRect.isEmpty()) {
        if (plateBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(0.92f);
            g.drawImage(plateBgSprite, headBannerRect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }

        if (rageMode) {
            g.setColour(juce::Colour(0xc8090a0d));
            g.fillRect(headBannerRect);
        }

        g.setColour(juce::Colour(0x88000000));
        g.drawRect(headBannerRect.toFloat(), 1.5f);

        if (!headBadgeRect.isEmpty()) {
            const auto leftVents = juce::Rectangle<int>(
                headBannerRect.getX() + 14, headBadgeRect.getY() + 8,
                juce::jmax(0, headBadgeRect.getX() - headBannerRect.getX() - 26),
                headBadgeRect.getHeight() - 16);
            const auto rightVents = juce::Rectangle<int>(
                headBadgeRect.getRight() + 12, headBadgeRect.getY() + 8,
                juce::jmax(0, headBannerRect.getRight() - headBadgeRect.getRight() - 26),
                headBadgeRect.getHeight() - 16);

            if (!leftVents.isEmpty())
                drawVentSlots(g, leftVents, chanColour);
            if (!rightVents.isEmpty())
                drawVentSlots(g, rightVents, chanColour);

            if (powerOn) {
                juce::Graphics::ScopedSaveState s(g);
                if (glowStripSprite.isValid()) {
                    g.setOpacity(0.45f);
                    g.drawImage(Roots96Ui::extractStripFrame(glowStripSprite, 0),
                                headBadgeRect.toFloat().expanded(28.0f, 16.0f),
                                juce::RectanglePlacement::stretchToFit);
                }
                juce::ColourGradient halo(chanColour.withAlpha(0.32f),
                                          headBadgeRect.toFloat().getCentreX(),
                                          headBadgeRect.toFloat().getCentreY(),
                                          juce::Colours::transparentBlack,
                                          headBadgeRect.toFloat().getCentreX(),
                                          headBadgeRect.toFloat().getBottom() + 30.0f,
                                          true);
                g.setGradientFill(halo);
                g.fillRoundedRectangle(headBadgeRect.toFloat().expanded(18.0f, 10.0f), 10.0f);
            }

            if (logoBezelSprite.isValid()) {
                g.drawImage(Roots96Ui::extractStripFrame(logoBezelSprite, 0),
                            headBadgeRect.toFloat(), juce::RectanglePlacement::stretchToFit);
            } else {
                g.setColour(juce::Colour(0xf0101114));
                g.fillRoundedRectangle(headBadgeRect.toFloat(), 4.0f);
            }

            g.setColour(chanColour.withAlpha(0.95f));
            g.drawRoundedRectangle(headBadgeRect.toFloat().reduced(1.0f), 4.0f, 1.5f);

            g.setFont(Roots96Ui::makePanelFont(11.5f, true));
            g.drawText("CUSTOM SHOP // " + channelName.toUpperCase(),
                       headBadgeRect.getX(), headBadgeRect.getY() + 10,
                       headBadgeRect.getWidth(), 16, juce::Justification::centred);

            g.setColour(juce::Colour(0xfff7efe0));
            g.setFont(Roots96Ui::makePanelFont(29.0f, true));
            g.drawText("ROOTS-96",
                       headBadgeRect.getX(), headBadgeRect.getY() + 28,
                       headBadgeRect.getWidth(), 38, juce::Justification::centred);

            const auto ledStrip = headBadgeRect.toFloat().removeFromBottom(4.0f).reduced(12.0f, 0.0f);
            g.setColour(chanColour);
            g.fillRoundedRectangle(ledStrip, 2.0f);
        }

        const auto presetLabelRect = juce::Rectangle<int>(
            headBannerRect.getRight() - 236, headBannerRect.getY() + 10, 220, 16);
        g.setColour(rageMode ? juce::Colour(0xfff7efe0) : juce::Colour(0xff141519));
        g.setFont(Roots96Ui::makePanelFont(10.0f, true));
        g.drawText("PRESETS", presetLabelRect, juce::Justification::centredLeft);
    }

    // Единая металлическая планка эффектов в стиле JSFX
    if (!stripBarRect.isEmpty()) {
        g.setColour(juce::Colour(0xf00e0f12));
        g.fillRect(stripBarRect);
        g.setColour(chanColour.withAlpha(0.55f));
        g.drawRect(stripBarRect.toFloat(), 1.0f);

        // Тонкие вертикальные разделители между блоками внутри планки
        for (size_t i = 1; i < choices.size(); ++i) {
            const float x = static_cast<float>(choices[i].bounds.getX() - 4);
            g.setColour(juce::Colour(0x28ffffff));
            g.drawVerticalLine(static_cast<int>(x),
                               static_cast<float>(stripBarRect.getY() + 8),
                               static_cast<float>(stripBarRect.getBottom() - 8));
        }
    }

    auto drawSection = [&](const juce::Rectangle<int>& rect, const juce::String& title) {
        if (rect.isEmpty())
            return;

        if (plateDarkBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(0.94f);
            g.drawImage(plateDarkBgSprite, rect.toFloat(), juce::RectanglePlacement::stretchToFit);
        } else {
            g.setColour(juce::Colour(0xe60d0e11));
            g.fillRect(rect);
        }

        g.setColour(juce::Colour(0x66d7b36a));
        g.drawRect(rect.toFloat(), 1.0f);

        g.setColour(chanColour.withAlpha(0.9f));
        g.setFont(Roots96Ui::makePanelFont(10.5f, true));
        g.drawText(title, rect.getX() + 14, rect.getY() + 6, rect.getWidth() - 28, 16,
                   juce::Justification::centredLeft);

        if (dividerStripSprite.isValid()) {
            g.drawImage(Roots96Ui::extractStripFrame(dividerStripSprite, 0),
                        juce::Rectangle<float>(static_cast<float>(rect.getX() + 10),
                                               static_cast<float>(rect.getY() + 24),
                                               static_cast<float>(rect.getWidth() - 20), 4.0f),
                        juce::RectanglePlacement::stretchToFit);
        }
    };

    drawSection(preampSectionRect, "01 // PREAMP & VOICING");
    drawSection(dynamicsSectionRect, "02 // DYNAMICS, AUTO-WAH & DYNAMIC PITCH");

    if (knobs.size() >= 22) {
        const auto boostBox = knobs[19].bounds.getUnion(knobs[21].bounds).expanded(6, 20).toFloat();
        g.setColour(chanColour.withAlpha(0.55f));
        g.drawRoundedRectangle(boostBox, 4.0f, 1.0f);
    }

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

    if (!toggles.empty() && toggles[0].button != nullptr) {
        const auto tBounds = toggles[0].bounds;
        const juce::Rectangle<float> ledRect(static_cast<float>(tBounds.getX() - 16),
                                             static_cast<float>(tBounds.getCentreY() - 5),
                                             10.0f, 10.0f);
        if (powerOn) {
            juce::ColourGradient glow(chanColour.withAlpha(0.8f),
                                      ledRect.getCentreX(), ledRect.getCentreY(),
                                      juce::Colours::transparentBlack,
                                      ledRect.getCentreX(), ledRect.getCentreY() + 18.0f,
                                      true);
            g.setGradientFill(glow);
            g.fillEllipse(ledRect.expanded(11.0f));
        }

        if (ledStripSprite.isValid()) {
            g.drawImage(Roots96Ui::extractStripFrame(ledStripSprite, powerOn ? 1 : 0), ledRect,
                        juce::RectanglePlacement::centred);
        }
        g.setColour(powerOn ? chanColour : juce::Colour(0xff3a3c42));
        g.fillEllipse(ledRect.reduced(1.5f));
    }

    g.setFont(Roots96Ui::makePanelFont(10.0f, true));
    for (const auto& c : choices) {
        const auto lbl = c.bounds.withY(c.bounds.getY() - 15).withHeight(13);
        g.setColour(juce::Colour(0xffd7c8a8));
        g.drawFittedText(c.label, lbl, juce::Justification::centred, 1);
    }

    g.setFont(Roots96Ui::makePanelFont(9.5f, true));
    for (const auto& k : knobs) {
        const auto lbl = k.bounds.withY(k.bounds.getY() - 15).withHeight(14);
        g.setColour(juce::Colour(0xffe6dfd0));
        g.drawFittedText(k.label, lbl, juce::Justification::centred, 1);
    }
}

void Roots96AudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(14);

    const int bannerH = juce::jlimit(150, 260, area.getHeight() / 3);
    headBannerRect = area.removeFromTop(bannerH);

    const int badgeW = juce::jmin(420, headBannerRect.getWidth() / 2);
    const int badgeH = juce::jmin(84, headBannerRect.getHeight() - 36);
    headBadgeRect = juce::Rectangle<int>(
        headBannerRect.getCentreX() - badgeW / 2,
        headBannerRect.getCentreY() - badgeH / 2,
        badgeW, badgeH);

    const int presetBarW = 220;
    const int presetBarX = headBannerRect.getRight() - presetBarW - 16;
    const int presetBarY = headBannerRect.getY() + 28;
    presetBox.setBounds(presetBarX, presetBarY, presetBarW - 62, 30);
    applyPresetButton.setBounds(presetBarX + presetBarW - 56, presetBarY, 56, 30);

    area.removeFromTop(8);

    stripBarRect = area.removeFromTop(54);
    auto stripInner = stripBarRect.reduced(10, 5);

    if (!toggles.empty() && toggles[0].button) {
        auto pwrRect = stripInner.removeFromLeft(90).reduced(2, 6);
        toggles[0].bounds = pwrRect;
        toggles[0].button->setBounds(pwrRect);
    }

    stripInner.removeFromLeft(8);

    if (!choices.empty()) {
        const int colW = stripInner.getWidth() / static_cast<int>(choices.size());
        for (size_t i = 0; i < choices.size(); ++i) {
            const auto r = juce::Rectangle<int>(
                stripInner.getX() + static_cast<int>(i) * colW + 4,
                stripInner.getY() + 16,
                juce::jmax(56, colW - 8),
                juce::jmax(22, stripInner.getHeight() - 18));
            choices[i].bounds = r;
            if (choices[i].combo)
                choices[i].combo->setBounds(r);
        }
    }

    area.removeFromTop(8);

    const int gap = 8;
    const int secH = juce::jmax(130, (area.getHeight() - gap) / 2);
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

        const auto rowRect = sec.reduced(12, 0).withTrimmedTop(28).withTrimmedBottom(6);
        const int cellW = rowRect.getWidth() / n;

        for (int i = 0; i < n; ++i) {
            const auto& slot = list[startIdx + static_cast<size_t>(i)];
            const auto r = juce::Rectangle<int>(
                rowRect.getX() + i * cellW + 2,
                rowRect.getY() + 16,
                juce::jmax(48, cellW - 4),
                juce::jmax(64, rowRect.getHeight() - 18));
            list[startIdx + static_cast<size_t>(i)].bounds = r;
            if (slot.slider)
                slot.slider->setBounds(r);
        }
    };

    layoutRow(preampSectionRect, knobs, 0, 12);
    layoutRow(dynamicsSectionRect, knobs, 12, knobs.size() - 12);
}
