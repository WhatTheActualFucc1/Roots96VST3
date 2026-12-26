#include "PluginEditor.h"

namespace {
juce::File findAssetsDirectory() {
    const juce::File exeFile = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const juce::File candidates[] = {
        exeFile.getParentDirectory().getChildFile("Assets"),
        exeFile.getParentDirectory().getParentDirectory().getChildFile("Assets"),
        juce::File::getCurrentWorkingDirectory().getChildFile("Assets")
    };

    for (const auto& dir : candidates) {
        if (dir.isDirectory())
            return dir;
    }
    return {};
}
} // namespace

Roots96AudioProcessorEditor::Roots96AudioProcessorEditor(Roots96AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {
    buildControls();
    loadSprites();

    setResizable(true, true);
    setResizeLimits(760, 460, 1920, 1152);
    setSize(1120, 660);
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
    const juce::File assetsDir = findAssetsDirectory();
    if (assetsDir.isDirectory()) {
        auto loadPng = [&](const char* name, juce::Image& target) {
            const juce::File file = assetsDir.getChildFile(name);
            if (file.existsAsFile()) {
                const juce::Image img = juce::ImageFileFormat::loadFrom(file);
                if (img.isValid())
                    target = img;
            }
        };

        loadPng("background.png", backgroundSprite);
        loadPng("knob.png", knobSprite);
        loadPng("toggle.png", toggleSprite);
    }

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
        slot.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
        slot.slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe05a2b));
        slot.slider->setColour(juce::Slider::thumbColourId, juce::Colour(0xfff2d0a4));
        slot.slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffeae6df));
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

    g.setColour(juce::Colour(0xff9aa1b0));
    g.setFont(juce::FontOptions(13.0f));
    g.drawText("APVTS LIVE + PNG SPRITE SLOT", 28, 48, 320, 20, juce::Justification::centredLeft);
}

void Roots96AudioProcessorEditor::paint(juce::Graphics& g) {
    if (backgroundSprite.isValid()) {
        g.drawImage(backgroundSprite, getLocalBounds().toFloat(),
                    juce::RectanglePlacement::stretchToFit);
    } else {
        drawSpriteFallbackBackground(g);
    }

    g.setColour(juce::Colour(0xffd6d9e0));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    for (const auto& c : choices) {
        const auto labelArea = c.bounds.withY(c.bounds.getY() - 18).withHeight(16);
        g.drawText(c.label, labelArea, juce::Justification::centred);
    }

    for (const auto& k : knobs) {
        const auto labelArea = k.bounds.withY(k.bounds.getY() - 18).withHeight(16);
        g.drawText(k.label, labelArea, juce::Justification::centred);
    }
}

void Roots96AudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(24);
    auto topBar = area.removeFromTop(64);
    juce::ignoreUnused(topBar);

    auto controlsRow = area.removeFromTop(68);
    auto toggleArea = controlsRow.removeFromLeft(juce::jmin(180, controlsRow.getWidth() / 4));

    if (!toggles.empty()) {
        const int colW = toggleArea.getWidth() / static_cast<int>(toggles.size());
        for (size_t i = 0; i < toggles.size(); ++i) {
            auto rect = juce::Rectangle<int>(
                toggleArea.getX() + static_cast<int>(i) * colW + 4,
                toggleArea.getY() + 18,
                juce::jmax(72, colW - 8),
                36);
            toggles[i].bounds = rect;
            if (toggles[i].button)
                toggles[i].button->setBounds(rect);
        }
    }

    if (!choices.empty()) {
        const int colW = controlsRow.getWidth() / static_cast<int>(choices.size());
        for (size_t i = 0; i < choices.size(); ++i) {
            auto slotRect = juce::Rectangle<int>(
                controlsRow.getX() + static_cast<int>(i) * colW + 6,
                controlsRow.getY() + 20,
                juce::jmax(60, colW - 12),
                32);
            choices[i].bounds = slotRect;
            if (choices[i].combo)
                choices[i].combo->setBounds(slotRect);
        }
    }

    area.removeFromTop(14);

    if (!knobs.empty()) {
        const int cols = juce::jmax(4, area.getWidth() / 118);
        const int rows = static_cast<int>((knobs.size() + static_cast<size_t>(cols) - 1) /
                                          static_cast<size_t>(cols));
        const int cellW = area.getWidth() / cols;
        const int cellH = juce::jmax(92, area.getHeight() / juce::jmax(1, rows));

        for (size_t i = 0; i < knobs.size(); ++i) {
            const int r = static_cast<int>(i) / cols;
            const int c = static_cast<int>(i) % cols;
            auto slotRect = juce::Rectangle<int>(
                area.getX() + c * cellW + 6,
                area.getY() + r * cellH + 20,
                juce::jmax(68, cellW - 12),
                juce::jmax(68, cellH - 24));
            knobs[i].bounds = slotRect;
            if (knobs[i].slider)
                knobs[i].slider->setBounds(slotRect);
        }
    }
}
