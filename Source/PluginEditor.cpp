#include "PluginEditor.h"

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
} // namespace

Roots96AudioProcessorEditor::Roots96AudioProcessorEditor(Roots96AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    buildControls();
    loadSprites();

    setResizable(true, true);
    setResizeLimits(920, 580, 1920, 1152);
    setSize(1240, 740);
}

Roots96AudioProcessorEditor::~Roots96AudioProcessorEditor() {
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

void Roots96AudioProcessorEditor::loadSprites() {
    backgroundSprite = loadImageFromBinary("roots96_panel_bg_png");
    plateBgSprite = loadImageFromBinary("roots96_plate_bg_png");
    plateDarkBgSprite = loadImageFromBinary("roots96_plate_dark_bg_png");
    logoSprite = loadImageFromBinary("roots96_logo_strip_png");
    logoBezelSprite = loadImageFromBinary("roots96_logo_bezel_strip_png");
    dividerStripSprite = loadImageFromBinary("roots96_divider_strip_png");
    screwStripSprite = loadImageFromBinary("roots96_screw_strip_png");
    ledStripSprite = loadImageFromBinary("roots96_led_strip_png");
    badgeStripSprite = loadImageFromBinary("roots96_badge_strip_png");
    atkFrameSprite = loadImageFromBinary("roots96_atk_frame_png");
    boostFrameSprite = loadImageFromBinary("roots96_boost_frame_png");
    meterFrameSprite = loadImageFromBinary("roots96_meter_frame_strip_png");
    statusFrameSprite = loadImageFromBinary("roots96_status_frame_png");
    glowStripSprite = loadImageFromBinary("roots96_glow_strip_png");

    knobSprite = loadImageFromBinary("roots96_knob_strip_png");
    toggleSprite = loadImageFromBinary("roots96_btn_md_strip_png");

    if (knobSprite.isValid() || toggleSprite.isValid()) {
        spriteLookAndFeel = std::make_unique<SpriteLookAndFeel>(knobSprite, toggleSprite);

        if (knobSprite.isValid()) {
            for (auto& k : knobs) {
                if (k.slider)
                    k.slider->setLookAndFeel(spriteLookAndFeel.get());
            }
        }

        if (toggleSprite.isValid()) {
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
    slot.button->setColour(juce::ToggleButton::tickColourId, juce::Colour(0xffe05a2b));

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
        slot.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
        slot.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe05a2b));
        slot.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        slot.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xfff2ece1));
        slot.slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xaa111317));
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
        slot.combo->setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff23252a));
        slot.combo->setColour(juce::ComboBox::textColourId, juce::Colour(0xfff2ece1));
        slot.combo->setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff4a4f59));

        addAndMakeVisible(*slot.combo);
        slot.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.apvts, paramId, *slot.combo);

        choices.push_back(std::move(slot));
    };

    addToggle("power", "POWER");

    addKnob("input_trim", "INPUT TRIM");
    addKnob("preamp_gain", "PREAMP GAIN");
    addKnob("headroom", "HEADROOM");
    addKnob("grind", "GRIND");
    addKnob("thump", "THUMP");
    addKnob("bite", "BITE");
    addKnob("clank", "CLANK");
    addKnob("mid_roar", "MID ROAR");
    addKnob("tight", "TIGHT");
    addKnob("amp_sag", "AMP SAG");
    addKnob("air", "AIR");
    addKnob("output", "OUTPUT");

    addKnob("bass", "BASS");
    addKnob("mid", "MID");
    addKnob("treble", "TREBLE");
    addKnob("presence", "PRESENCE");
    addKnob("low_mid_cut", "LOW MID CUT");
    addKnob("gate_thr", "GATE THR");
    addKnob("gate_rel", "GATE REL");

    addKnob("boost_drv", "BOOST DRV");
    addKnob("boost_lvl", "BOOST LVL");
    addKnob("boost_tone", "BOOST TONE");
    addKnob("wah_sens", "WAH SENS");
    addKnob("wah_peak", "WAH PEAK");
    addKnob("wah_mix", "WAH MIX");
    addKnob("ps_sens", "PITCH SENS");
    addKnob("ps_depth", "PITCH DEPTH");

    addChoice("channel", "CHANNEL");
    addChoice("boost_en", "BOOST");
    addChoice("boost_char", "BOOST CHAR");
    addChoice("atk_step", "ATK STEP");
    addChoice("wah_en", "WAH");
    addChoice("oct_en", "OCTAVE");
    addChoice("ps_en", "PITCH");
}

void Roots96AudioProcessorEditor::drawSpriteFallbackBackground(juce::Graphics& g) const {
    juce::ColourGradient grad(juce::Colour(0xff1b1d22), 0.0f, 0.0f,
                             juce::Colour(0xff0f1014), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(grad);
    g.fillAll();

    g.setColour(juce::Colour(0xff292d36));
    g.drawRoundedRectangle(getLocalBounds().reduced(10).toFloat(), 10.0f, 1.5f);

    g.setColour(juce::Colour(0xfff2d0a4));
    g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    g.drawText("ROOTS-96 V6.7", 26, 18, 320, 34, juce::Justification::centredLeft);

    juce::String status = "NO BINARY ASSETS";
#if ROOTS96_HAS_BINARY_ASSETS
    status = juce::String("BG:") + (backgroundSprite.isValid() ? "OK" : "FAIL")
           + " KNOB:" + (knobSprite.isValid() ? "OK" : "FAIL")
           + " TOG:" + (toggleSprite.isValid() ? "OK" : "FAIL");
#endif
    g.setColour(juce::Colour(0xff9aa1b0));
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(status, 28, 48, 460, 20, juce::Justification::centredLeft);
}

void Roots96AudioProcessorEditor::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();

    if (backgroundSprite.isValid()) {
        g.drawImage(backgroundSprite, bounds, juce::RectanglePlacement::stretchToFit);
    } else {
        drawSpriteFallbackBackground(g);
    }

    const auto outer = getLocalBounds().reduced(18);
    const auto topHeader = outer.withHeight(56);
    const auto selectorsRow = juce::Rectangle<int>(outer.getX(), topHeader.getBottom() + 8,
                                                    outer.getWidth(), 74);
    const auto knobsArea = juce::Rectangle<int>(outer.getX(), selectorsRow.getBottom() + 18,
                                                outer.getWidth(),
                                                juce::jmax(160, outer.getBottom() - (selectorsRow.getBottom() + 18)));

    if (plateDarkBgSprite.isValid()) {
        juce::Graphics::ScopedSaveState state(g);
        g.setOpacity(0.82f);
        g.drawImage(plateDarkBgSprite, selectorsRow.toFloat(), juce::RectanglePlacement::stretchToFit);
    }
    if (plateBgSprite.isValid()) {
        juce::Graphics::ScopedSaveState state(g);
        g.setOpacity(0.92f);
        g.drawImage(plateBgSprite, knobsArea.toFloat(), juce::RectanglePlacement::stretchToFit);
    }

    // Логотип и статус в шапке
    const juce::Rectangle<int> logoRect(topHeader.getX() + 4, topHeader.getY() + 2, 260, 48);
    if (logoBezelSprite.isValid()) {
        g.drawImage(Roots96Ui::extractStripFrame(logoBezelSprite, 0), logoRect.toFloat(),
                    juce::RectanglePlacement::stretchToFit);
    }
    if (logoSprite.isValid()) {
        g.drawImage(Roots96Ui::extractStripFrame(logoSprite, 0), logoRect.reduced(8).toFloat(),
                    juce::RectanglePlacement::centred);
    }

    const juce::Rectangle<int> statusRect(outer.getRight() - 230, topHeader.getY() + 4, 224, 44);
    if (statusFrameSprite.isValid()) {
        g.drawImage(statusFrameSprite, statusRect.toFloat(), juce::RectanglePlacement::stretchToFit);
    }
    g.setColour(juce::Colour(0xfff2d0a4));
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    const bool powerOn = (!toggles.empty() && toggles[0].button) ? toggles[0].button->getToggleState() : true;
    g.drawText(powerOn ? "ROOTS-96 // ACTIVE" : "ROOTS-96 // BYPASS",
               statusRect.reduced(10, 0), juce::Justification::centred);

    // Разделитель
    if (dividerStripSprite.isValid()) {
        const juce::Rectangle<int> divRect(outer.getX() + 6, selectorsRow.getBottom() + 5,
                                           outer.getWidth() - 12, 8);
        g.drawImage(Roots96Ui::extractStripFrame(dividerStripSprite, 0), divRect.toFloat(),
                    juce::RectanglePlacement::stretchToFit);
    }

    // Рамка BOOST — рисуем полупрозрачно и только как контур вокруг группы (не глушим цифры)
    if (boostFrameSprite.isValid() && knobs.size() >= 22) {
        const auto boostBox = knobs[19].bounds.getUnion(knobs[21].bounds).expanded(8, 22);
        juce::Graphics::ScopedSaveState state(g);
        g.setOpacity(0.28f);
        g.drawImage(boostFrameSprite, boostBox.toFloat(), juce::RectanglePlacement::stretchToFit);
    }

    // Винты по углам
    if (screwStripSprite.isValid()) {
        const int s = 14;
        const juce::Point<int> corners[4] {
            { 6, 6 },
            { getWidth() - s - 6, 6 },
            { 6, getHeight() - s - 6 },
            { getWidth() - s - 6, getHeight() - s - 6 }
        };
        for (int i = 0; i < 4; ++i) {
            const auto frame = Roots96Ui::extractStripFrame(screwStripSprite, i);
            g.drawImage(frame, juce::Rectangle<float>(static_cast<float>(corners[i].x),
                                                      static_cast<float>(corners[i].y),
                                                      static_cast<float>(s),
                                                      static_cast<float>(s)),
                        juce::RectanglePlacement::centred);
        }
    }

    // LED у POWER
    if (ledStripSprite.isValid() && !toggles.empty() && toggles[0].button != nullptr) {
        const auto tBounds = toggles[0].bounds;
        const juce::Rectangle<float> ledRect(static_cast<float>(tBounds.getX() - 18),
                                             static_cast<float>(tBounds.getCentreY() - 6),
                                             12.0f, 12.0f);
        if (powerOn && glowStripSprite.isValid()) {
            g.drawImage(Roots96Ui::extractStripFrame(glowStripSprite, 0), ledRect.expanded(8.0f),
                        juce::RectanglePlacement::centred);
        }
        g.drawImage(Roots96Ui::extractStripFrame(ledStripSprite, powerOn ? 1 : 0), ledRect,
                    juce::RectanglePlacement::centred);
    }

    // Подписи к селекторам
    g.setColour(juce::Colour(0xffeae6df));
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    for (const auto& c : choices) {
        const auto labelArea = c.bounds.withY(c.bounds.getY() - 20).withHeight(17);
        if (badgeStripSprite.isValid()) {
            g.drawImage(Roots96Ui::extractStripFrame(badgeStripSprite, 0), labelArea.toFloat(),
                        juce::RectanglePlacement::stretchToFit);
        }
        g.drawText(c.label, labelArea, juce::Justification::centred);
    }

    // Подписи к ручкам (строго над слотом, без наезда на предыдущий ряд)
    for (const auto& k : knobs) {
        const auto labelArea = k.bounds.withY(k.bounds.getY() - 20).withHeight(17);
        g.drawText(k.label, labelArea, juce::Justification::centred);
    }
}

void Roots96AudioProcessorEditor::resized() {
    auto outer = getLocalBounds().reduced(18);
    auto topHeader = outer.removeFromTop(56);
    juce::ignoreUnused(topHeader);

    outer.removeFromTop(8);
    auto selectorsRow = outer.removeFromTop(74);

    // POWER слева, селекторы равномерно рядом
    auto toggleArea = selectorsRow.removeFromLeft(132);
    if (!toggles.empty()) {
        const auto rect = toggleArea.reduced(6, 18);
        toggles[0].bounds = rect;
        if (toggles[0].button)
            toggles[0].button->setBounds(rect);
    }

    if (!choices.empty()) {
        const int colW = selectorsRow.getWidth() / static_cast<int>(choices.size());
        for (size_t i = 0; i < choices.size(); ++i) {
            const auto slotRect = juce::Rectangle<int>(
                selectorsRow.getX() + static_cast<int>(i) * colW + 6,
                selectorsRow.getY() + 26,
                juce::jmax(76, colW - 12),
                34);
            choices[i].bounds = slotRect;
            if (choices[i].combo)
                choices[i].combo->setBounds(slotRect);
        }
    }

    outer.removeFromTop(18);

    if (!knobs.empty()) {
        const int cols = 9; // аккуратная сетка под 28 ручек (3x9 + 1 или подстрой под свои ручки)
        const int rows = static_cast<int>((knobs.size() + static_cast<size_t>(cols) - 1) /
                                          static_cast<size_t>(cols));
        const int cellW = outer.getWidth() / cols;
        const int cellH = juce::jmax(132, outer.getHeight() / juce::jmax(1, rows));

        for (size_t i = 0; i < knobs.size(); ++i) {
            const int r = static_cast<int>(i) / cols;
            const int c = static_cast<int>(i) % cols;

            // Оставляем 22px сверху под label и 20px снизу под текст значения
            const int slotX = outer.getX() + c * cellW + 4;
            const int slotY = outer.getY() + r * cellH + 22;
            const int slotW = juce::jmax(64, cellW - 8);
            const int slotH = juce::jmax(88, cellH - 36);

            const juce::Rectangle<int> slotRect(slotX, slotY, slotW, slotH);
            knobs[i].bounds = slotRect;
            if (knobs[i].slider)
                knobs[i].slider->setBounds(slotRect);
        }
    }
}
