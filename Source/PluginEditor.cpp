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
    configureTooltips();

    setResizable(true, true);
    setResizeLimits(980, 560, 2100, 1200);
    setSize(1360, 740);

    startTimerHz(20);
}

Roots96AudioProcessorEditor::~Roots96AudioProcessorEditor() {
    stopTimer();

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

void Roots96AudioProcessorEditor::timerCallback() {
    const int chIdx = [&]() -> int {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(
                audioProcessor.apvts.getParameter("channel"))) {
            return p->getIndex();
        }
        return 0;
    }();

    const bool pwr = (!toggles.empty() && toggles[0].button)
                         ? toggles[0].button->getToggleState()
                         : true;

    if (chIdx != lastChannelIndex || pwr != lastPowerState) {
        lastChannelIndex = chIdx;
        lastPowerState = pwr;
        repaint();
    }
}

juce::Colour Roots96AudioProcessorEditor::getChannelColour(int channelIndex) const {
    switch (channelIndex) {
        case 0:  return juce::Colour(0xff38d97c); // Jungle / Clean-ish green
        case 1:  return juce::Colour(0xffe0a94e); // Groove / Amber
        case 2:  return juce::Colour(0xffff4d3a); // Rage / Red
        default: return juce::Colour(0xffd7b36a);
    }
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
    slot.button->setColour(juce::ToggleButton::tickColourId, juce::Colour(0xffe0a94e));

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
        slot.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe0a94e));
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
        slot.combo->setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1b1c20));
        slot.combo->setColour(juce::ComboBox::textColourId, juce::Colour(0xfff2ece1));
        slot.combo->setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff5b4b2b));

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
    for (auto& t : toggles) {
        if (t.button)
            t.button->setTooltip(t.label + " (" + t.paramId + ") - Toggle bypass/power");
    }

    for (auto& c : choices) {
        if (c.combo)
            c.combo->setTooltip(c.label + " (" + c.paramId + ") - Select mode");
    }

    for (auto& k : knobs) {
        if (k.slider) {
            const auto range = k.slider->getRange();
            k.slider->setTooltip(k.label + " (" + k.paramId + ") ["
                                 + juce::String(range.getStart(), 1) + " .. "
                                 + juce::String(range.getEnd(), 1) + "]");
        }
    }
}

void Roots96AudioProcessorEditor::drawSpriteFallbackBackground(juce::Graphics& g) const {
    juce::ColourGradient grad(juce::Colour(0xff23252a), 0.0f, 0.0f,
                             juce::Colour(0xff0b0c0e), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(grad);
    g.fillAll();

    juce::String status = "NO BINARY ASSETS";
#if ROOTS96_HAS_BINARY_ASSETS
    status = juce::String("BG:") + (backgroundSprite.isValid() ? "OK" : "FAIL")
           + " KNOB:" + (knobSprite.isValid() ? "OK" : "FAIL")
           + " TOG:" + (toggleSprite.isValid() ? "OK" : "FAIL");
#endif
    g.setColour(juce::Colour(0xffb5a27a));
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText(status, 24, 18, 420, 20, juce::Justification::centredLeft);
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
        return "CHANNEL";
    }();

    const bool powerOn = (!toggles.empty() && toggles[0].button)
                             ? toggles[0].button->getToggleState()
                             : true;
    const juce::Colour chanColour = powerOn ? getChannelColour(channelIndex)
                                            : juce::Colour(0xff5a5d66);

    // Верхняя полоса-голова с единой центральной плашкой канала
    if (!headBannerRect.isEmpty()) {
        if (plateBgSprite.isValid()) {
            juce::Graphics::ScopedSaveState s(g);
            g.setOpacity(0.85f);
            g.drawImage(plateBgSprite, headBannerRect.toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        g.setColour(juce::Colour(0x66000000));
        g.drawRect(headBannerRect.toFloat(), 1.5f);

        if (!headBadgeRect.isEmpty()) {
            // Мягкое LED-свечение за плашкой по цвету канала
            {
                juce::Graphics::ScopedSaveState s(g);
                if (glowStripSprite.isValid() && powerOn) {
                    g.setOpacity(0.55f);
                    g.drawImage(Roots96Ui::extractStripFrame(glowStripSprite, 0),
                                headBadgeRect.toFloat().expanded(26.0f, 16.0f),
                                juce::RectanglePlacement::stretchToFit);
                }
                juce::ColourGradient halo(chanColour.withAlpha(powerOn ? 0.34f : 0.0f),
                                          headBadgeRect.toFloat().getCentreX(),
                                          headBadgeRect.toFloat().getCentreY(),
                                          juce::Colours::transparentBlack,
                                          headBadgeRect.toFloat().getCentreX(),
                                          headBadgeRect.toFloat().getBottom() + 28.0f,
                                          true);
                g.setGradientFill(halo);
                g.fillRoundedRectangle(headBadgeRect.toFloat().expanded(18.0f, 12.0f), 10.0f);
            }

            if (logoBezelSprite.isValid()) {
                g.drawImage(Roots96Ui::extractStripFrame(logoBezelSprite, 0),
                            headBadgeRect.toFloat(), juce::RectanglePlacement::stretchToFit);
            } else {
                g.setColour(juce::Colour(0xee111215));
                g.fillRoundedRectangle(headBadgeRect.toFloat(), 4.0f);
            }

            // Берем один кадр из вертикального strip-логотипа (если там 3 кадра), иначе рисуем текст
            juce::Image singleLogoFrame;
            if (logoSprite.isValid()) {
                const int lw = logoSprite.getWidth();
                const int lh = logoSprite.getHeight();
                if (lh > lw * 2) {
                    singleLogoFrame = Roots96Ui::extractVerticalFrames(logoSprite, 3, channelIndex);
                }
            }

            if (singleLogoFrame.isValid()) {
                g.drawImage(singleLogoFrame,
                            headBadgeRect.reduced(16, 10).toFloat(),
                            juce::RectanglePlacement::centred);
            } else {
                g.setColour(chanColour.withAlpha(0.95f));
                g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
                g.drawText("CUSTOM SHOP // " + channelName.toUpperCase(),
                           headBadgeRect.getX(), headBadgeRect.getY() + 10,
                           headBadgeRect.getWidth(), 16, juce::Justification::centred);
                g.setColour(juce::Colour(0xfff5ebd6));
                g.setFont(juce::FontOptions(28.0f, juce::Font::bold));
                g.drawText("ROOTS-96",
                           headBadgeRect.getX(), headBadgeRect.getY() + 28,
                           headBadgeRect.getWidth(), 38, juce::Justification::centred);
            }

            // Окантовка и нижняя LED-полоса индикации канала
            g.setColour(chanColour.withAlpha(0.9f));
            g.drawRoundedRectangle(headBadgeRect.toFloat().reduced(1.0f), 4.0f, 1.6f);
            const auto bar = headBadgeRect.toFloat().removeFromBottom(4.0f).reduced(10.0f, 0.0f);
            g.fillRoundedRectangle(bar, 2.0f);
        }
    }

    if (!stripBarRect.isEmpty()) {
        if (plateDarkBgSprite.isValid()) {
            g.drawImage(plateDarkBgSprite, stripBarRect.toFloat(), juce::RectanglePlacement::stretchToFit);
        } else {
            g.setColour(juce::Colour(0xdd101114));
            g.fillRect(stripBarRect);
        }
        g.setColour(chanColour.withAlpha(0.65f));
        g.drawRect(stripBarRect.toFloat(), 1.0f);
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

        g.setColour(juce::Colour(0xffcbb07a));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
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
        g.setColour(juce::Colour(0x55d7b36a));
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

    // LED-подсветка у PWR
    if (!toggles.empty() && toggles[0].button != nullptr) {
        const auto tBounds = toggles[0].bounds;
        const juce::Rectangle<float> ledRect(static_cast<float>(tBounds.getX() - 16),
                                             static_cast<float>(tBounds.getCentreY() - 5),
                                             10.0f, 10.0f);

        if (powerOn) {
            juce::ColourGradient glow(chanColour.withAlpha(0.75f),
                                      ledRect.getCentreX(), ledRect.getCentreY(),
                                      juce::Colours::transparentBlack,
                                      ledRect.getCentreX(), ledRect.getCentreY() + 18.0f,
                                      true);
            g.setGradientFill(glow);
            g.fillEllipse(ledRect.expanded(10.0f));
        }

        if (ledStripSprite.isValid()) {
            g.drawImage(Roots96Ui::extractStripFrame(ledStripSprite, powerOn ? 1 : 0), ledRect,
                        juce::RectanglePlacement::centred);
        }
        g.setColour(powerOn ? chanColour : juce::Colour(0xff3a3c42));
        g.fillEllipse(ledRect.reduced(1.5f));
    }

    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    for (const auto& c : choices) {
        const auto lbl = c.bounds.withY(c.bounds.getY() - 16).withHeight(14);
        g.setColour(juce::Colour(0xffd7b36a));
        g.drawFittedText(c.label, lbl, juce::Justification::centred, 1);
    }

    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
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

    area.removeFromTop(8);

    stripBarRect = area.removeFromTop(58);
    auto stripInner = stripBarRect.reduced(10, 6);

    if (!toggles.empty() && toggles[0].button) {
        auto pwrRect = stripInner.removeFromLeft(96).reduced(2, 6);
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
                juce::jmax(24, stripInner.getHeight() - 18));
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
