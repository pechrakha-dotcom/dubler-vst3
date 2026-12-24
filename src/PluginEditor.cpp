#include "PluginEditor.h"

namespace {
const juce::Colour kBgObsidian (0xff111216);
const juce::Colour kBgMidnight (0xff0c101a);
const juce::Colour kSurface    (0xff16181d);
const juce::Colour kSurfaceAlt (0xff1d2028);
const juce::Colour kBorder     (0xff272b35);
const juce::Colour kDivider    (0xff21242d);
const juce::Colour kAmber      (0xfff0b35a);
const juce::Colour kAmberDim   (0xff78592d);
const juce::Colour kRed        (0xffe8635a);
const juce::Colour kRedBg      (0xff241618);
const juce::Colour kGreen      (0xff34d399);
const juce::Colour kTextMain   (0xfff2f4f8);
const juce::Colour kTextMuted  (0xff8e95a5);
const juce::Colour kTextDim    (0xff525866);
} // namespace

// ── Custom Flat Studio LookAndFeel ───────────────────────────────────────────
void DublerVoxLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPos, float, float,
                                            juce::Slider::SliderStyle, juce::Slider&) {
    const float trackH = 4.0f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    g.setColour(kBorder);
    g.fillRoundedRectangle(static_cast<float>(x), cy - trackH * 0.5f, static_cast<float>(width), trackH, 2.0f);

    const float fillW = std::max(0.0f, sliderPos - static_cast<float>(x));
    g.setColour(kAmber);
    g.fillRoundedRectangle(static_cast<float>(x), cy - trackH * 0.5f, fillW, trackH, 2.0f);
}

void DublerVoxLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool,
                                        int, int, int, int, juce::ComboBox& box) {
    auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
    if (box.getProperties().contains("rowless")) {
        // Clean right-aligned inline dropdown inside a row box
    } else {
        g.setColour(kSurface);
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(kBorder);
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    }

    // Small minimal caret arrow
    juce::Path p;
    const float ax = static_cast<float>(width) - 14.0f;
    const float ay = static_cast<float>(height) * 0.5f - 1.5f;
    p.startNewSubPath(ax, ay);
    p.lineTo(ax + 3.5f, ay + 3.5f);
    p.lineTo(ax + 7.0f, ay);
    g.setColour(kTextMuted);
    g.strokePath(p, juce::PathStrokeType(1.4f));
}

void DublerVoxLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& btn,
                                                const juce::Colour& bg, bool hovered, bool down) {
    auto bounds = btn.getLocalBounds().toFloat().reduced(0.5f);
    auto col = bg;
    if (down) col = col.brighter(0.14f);
    else if (hovered) col = col.brighter(0.08f);

    float radius = btn.getProperties().contains("pill") ? 8.0f : 7.0f;
    g.setColour(col);
    g.fillRoundedRectangle(bounds, radius);

    if (btn.getProperties().contains("borderColour")) {
        g.setColour(juce::Colour::fromString(btn.getProperties()["borderColour"].toString()));
        g.drawRoundedRectangle(bounds, radius, 1.0f);
    } else if (!btn.getProperties().contains("noBorder")) {
        g.setColour(kBorder);
        g.drawRoundedRectangle(bounds, radius, 1.0f);
    }
}

// ── DublerAudioProcessorEditor ───────────────────────────────────────────────
DublerAudioProcessorEditor::DublerAudioProcessorEditor(DublerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor_(p) {
    setLookAndFeel(&lnf_);
    setSize(960, 600);

    // Header controls
    cbPreset_.addItemList(DublerAudioProcessor::getPresetNames(), 1);
    cbPreset_.setSelectedItemIndex(processor_.getCurrentProgram(), juce::dontSendNotification);
    cbPreset_.setColour(juce::ComboBox::textColourId, kTextMain);
    cbPreset_.onChange = [this] {
        int idx = cbPreset_.getSelectedItemIndex();
        if (idx >= 0) {
            processor_.applyPreset(idx);
            cbSetPreset_.setSelectedItemIndex(idx, juce::dontSendNotification);
        }
    };
    addAndMakeVisible(cbPreset_);

    auto styleHeaderBtn = [this](juce::TextButton& b, const juce::Colour& bg, const juce::Colour& fg, bool pill = false) {
        b.setColour(juce::TextButton::buttonColourId, bg);
        b.setColour(juce::TextButton::textColourOffId, fg);
        if (pill) b.getProperties().set("pill", true);
        addAndMakeVisible(b);
    };

    styleHeaderBtn(btnUndo_, kSurface, kTextMain);
    btnUndo_.onClick = [this] { processor_.undoManager.undo(); };

    styleHeaderBtn(btnBypass_, kSurface, kTextMain);
    btnBypass_.onClick = [this] {
        bool next = !processor_.isBypassed();
        processor_.setBypassed(next);
        btnBypass_.setColour(juce::TextButton::buttonColourId, next ? kAmberDim : kSurface);
        btnBypass_.setColour(juce::TextButton::textColourOffId, kTextMain);
    };

    styleHeaderBtn(btnPanic_, kSurface, kTextMain);
    btnPanic_.onClick = [this] {
        processor_.requestPanic();
        for (auto& bar : noteBars_) bar.active = false;
        lastBarNote_ = -1;
    };

    styleHeaderBtn(btnSettings_, kSurface, kTextMain);
    btnSettings_.onClick = [this] {
        showSettings_ = !showSettings_;
        updateViewVisibility();
        repaint();
    };

    styleHeaderBtn(btnLive_, kAmber, kBgObsidian, true);
    btnLive_.getProperties().set("noBorder", true);
    btnLive_.onClick = [this] {
        bool next = !processor_.isLiveEnabled();
        processor_.setLiveEnabled(next);
        btnLive_.setButtonText(next ? "LIVE" : "PAUSED");
        btnLive_.setColour(juce::TextButton::buttonColourId, next ? kAmber : kSurface);
        btnLive_.setColour(juce::TextButton::textColourOffId, next ? kBgObsidian : kTextMuted);
        if (!next) {
            for (auto& bar : noteBars_) bar.active = false;
            lastBarNote_ = -1;
        }
    };

    // Left INPUT Column
    setupFlatCombo(cbInputCh_, "inputChannel", {"Auto (L/R)", "Mono 1 (L)", "Mono 2 (R)", "Sum L+R"});
    setupMinimalSlider(slInputGain_);
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "inputGainDb", slInputGain_));
    setupMinimalSlider(slGate_);
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "gateDb", slGate_));

    // Intuitive Sensitivity slider (0..100% -> RIGHT = MORE sensitive = lower minConfidence!)
    setupMinimalSlider(slSens_);
    slSens_.setRange(0.0, 100.0, 1.0);
    syncSensitivitySliderFromConfidence();
    slSens_.onValueChange = [this] {
        if (auto* param = processor_.apvts.getParameter("confidence")) {
            float sens01 = static_cast<float>(slSens_.getValue() / 100.0);
            float confPlain = 0.95f - sens01 * (0.95f - 0.40f);
            param->setValueNotifyingHost(param->convertTo0to1(confPlain));
        }
    };

    setupMinimalSlider(slSmooth_);
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "debounceMs", slSmooth_));

    setupFlatCombo(cbMode_, "mode", {"Melody", "Beatbox", "Both"});

    // Right MELODY / MIDI Column (inline rowless dropdowns!)
    juce::StringArray scales;
    for (const auto& s : dubler::getScales()) scales.add(s.name);
    juce::StringArray octaves{"-3", "-2", "-1", "0", "+1", "+2", "+3"};
    juce::StringArray midiChs;
    for (int i = 1; i <= 16; ++i) midiChs.add("Port 1 · Ch " + juce::String(i));

    auto makeRowCombo = [this](juce::ComboBox& cb, const juce::String& id, const juce::StringArray& items) {
        cb.getProperties().set("rowless", true);
        cb.setJustificationType(juce::Justification::centredRight);
        cb.setColour(juce::ComboBox::textColourId, kTextMain);
        cb.setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
        cb.setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setupFlatCombo(cb, id, items);
    };

    makeRowCombo(cbKey_, "keyRoot", {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"});
    makeRowCombo(cbScale_, "scale", scales);
    makeRowCombo(cbOctave_, "octave", octaves);
    makeRowCombo(cbBendMode_, "bendMode", {"Off", "Vibrato", "Free"});
    makeRowCombo(cbVelocity_, "velocityMode", {"Dynamic", "Soft", "Hard", "Fixed"});
    makeRowCombo(cbChord_, "chordMode", {"Off", "Power (5th)", "Triad", "Seventh"});
    makeRowCombo(cbMidiCh_, "midiChannel", midiChs);

    // Bottom REC / Drag MIDI controls
    btnRecMidi_.setColour(juce::TextButton::buttonColourId, kRedBg);
    btnRecMidi_.setColour(juce::TextButton::textColourOffId, kRed);
    btnRecMidi_.getProperties().set("borderColour", "ff7f3633");
    btnRecMidi_.onClick = [this] {
        bool next = !processor_.isRecording();
        if (next) noteBars_.clear();
        processor_.setRecording(next);
        btnRecMidi_.setButtonText(next ? "STOP REC" : "REC MIDI");
        btnRecMidi_.setColour(juce::TextButton::buttonColourId, next ? kRed : kRedBg);
        btnRecMidi_.setColour(juce::TextButton::textColourOffId, next ? kTextMain : kRed);
    };
    addAndMakeVisible(btnRecMidi_);

    btnDragMidi_.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    btnDragMidi_.setColour(juce::TextButton::textColourOffId, kTextMain);
    btnDragMidi_.getProperties().set("noBorder", true);
    btnDragMidi_.setTooltip("Click to save .mid, or drag straight into FL Studio Piano Roll!");
    btnDragMidi_.addMouseListener(this, false);
    btnDragMidi_.onClick = [this] {
        if (!dragMidiLaunched_) handleSaveOrDragMidi();
        dragMidiLaunched_ = false;
    };
    addAndMakeVisible(btnDragMidi_);

    // ── Settings View Controls ───────────────────────────────────────────────
    btnCloseSettings_.setColour(juce::TextButton::buttonColourId, kSurface);
    btnCloseSettings_.setColour(juce::TextButton::textColourOffId, kTextMain);
    btnCloseSettings_.onClick = [this] {
        showSettings_ = false;
        updateViewVisibility();
        repaint();
    };
    addAndMakeVisible(btnCloseSettings_);

    auto makeSetCombo = [this](juce::ComboBox& cb, const juce::String& id, const juce::StringArray& items) {
        cb.getProperties().set("rowless", true);
        cb.setJustificationType(juce::Justification::centredRight);
        cb.setColour(juce::ComboBox::textColourId, kTextMain);
        cb.setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
        cb.setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setupFlatCombo(cb, id, items);
    };

    juce::StringArray drumChs;
    for (int i = 1; i <= 16; ++i) drumChs.add("Ch " + juce::String(i));

    makeSetCombo(cbSetChannel_, "inputChannel", {"Auto (L/R)", "Mono 1 (L)", "Mono 2 (R)", "Sum L+R"});
    makeSetCombo(cbSetBendRange_, "bendRange", {"±2 st", "±12 st", "±24 st"});
    makeSetCombo(cbSetCc_, "ccMode", {"Off", "Vol->CC11", "Vol->CC1", "Vowel->CC74"});
    makeSetCombo(cbSetVocalRange_, "vocalRange", {"C2 - C#6", "C3 - G4", "E2 - E4", "C4 - C6"});
    makeSetCombo(cbSetDrumCh_, "drumChannel", drumChs);
    makeSetCombo(cbSetMode_, "mode", {"Melody", "Beatbox", "Both"});
    makeSetCombo(cbSetTheme_, "theme", {"Dark", "Midnight"});

    cbSetPreset_.addItemList(DublerAudioProcessor::getPresetNames(), 1);
    cbSetPreset_.setSelectedId(1, juce::dontSendNotification);
    cbSetPreset_.getProperties().set("rowless", true);
    cbSetPreset_.setJustificationType(juce::Justification::centredRight);
    cbSetPreset_.setColour(juce::ComboBox::textColourId, kTextMain);
    cbSetPreset_.onChange = [this] {
        int idx = cbSetPreset_.getSelectedItemIndex();
        if (idx >= 0) {
            processor_.applyPreset(idx);
            cbPreset_.setSelectedItemIndex(idx, juce::dontSendNotification);
        }
    };
    addAndMakeVisible(cbSetPreset_);

    setupMinimalSlider(slSetGain_);
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "inputGainDb", slSetGain_));
    setupMinimalSlider(slSetConf_);
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "confidence", slSetConf_));
    setupMinimalSlider(slSetMinLen_);
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "debounceMs", slSetMinLen_));
    setupMinimalSlider(slSetDrumSens_);
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "drumSens", slSetDrumSens_));

    btnSetMonitor_.setColour(juce::ToggleButton::textColourId, kTextMain);
    addAndMakeVisible(btnSetMonitor_);
    buttonAtts_.push_back(std::make_unique<ButtonAtt>(processor_.apvts, "monitorDry", btnSetMonitor_));

    btnSetLegato_.setColour(juce::ToggleButton::textColourId, kTextMain);
    addAndMakeVisible(btnSetLegato_);
    buttonAtts_.push_back(std::make_unique<ButtonAtt>(processor_.apvts, "legato", btnSetLegato_));

    auto styleInlineAction = [this](juce::TextButton& b, const juce::Colour& fg) {
        b.setColour(juce::TextButton::buttonColourId, kSurfaceAlt);
        b.setColour(juce::TextButton::textColourOffId, fg);
        addAndMakeVisible(b);
    };

    styleInlineAction(btnCalibrate_, kAmber);
    btnCalibrate_.onClick = [this] {
        processor_.startNoiseCalibration();
        btnCalibrate_.setButtonText("Measuring...");
    };

    styleInlineAction(btnPresetSave_, kTextMain);
    btnPresetSave_.onClick = [this] { handleSavePreset(); };
    styleInlineAction(btnPresetLoad_, kTextMain);
    btnPresetLoad_.onClick = [this] { handleLoadPreset(); };
    styleInlineAction(btnPresetReset_, kTextMuted);
    btnPresetReset_.onClick = [this] {
        processor_.resetToDefaults();
        cbPreset_.setSelectedItemIndex(0, juce::dontSendNotification);
        cbSetPreset_.setSelectedItemIndex(0, juce::dontSendNotification);
    };

    styleInlineAction(btnSetupGuide_, kAmber);
    btnSetupGuide_.onClick = [this] { showSetupGuide(); };

    styleInlineAction(btnTestC4_, kGreen);
    btnTestC4_.onClick = [this] { processor_.requestTestC4(); };

    // Direct loopMIDI port picker (for FL Studio red Record button -> Piano Roll!)
    cbSetLoopMidi_.getProperties().set("rowless", true);
    cbSetLoopMidi_.setJustificationType(juce::Justification::centredRight);
    cbSetLoopMidi_.setColour(juce::ComboBox::textColourId, kTextMain);
    cbSetLoopMidi_.setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    cbSetLoopMidi_.setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    cbSetLoopMidi_.onChange = [this] {
        int sel = cbSetLoopMidi_.getSelectedItemIndex();
        processor_.selectDirectMidiPort(sel - 1); // 0 = Off (Host Wrapper), 1..N = MIDI output device
        repaint();
    };
    addAndMakeVisible(cbSetLoopMidi_);

    styleInlineAction(btnRefreshMidi_, kAmber);
    btnRefreshMidi_.onClick = [this] { refreshDirectMidiPorts(); };

    refreshDirectMidiPorts();
    updateViewVisibility();
    startTimerHz(30);
}

void DublerAudioProcessorEditor::refreshDirectMidiPorts() {
    auto names = processor_.getDirectMidiPortNames();
    cbSetLoopMidi_.clear(juce::dontSendNotification);
    cbSetLoopMidi_.addItem("Off (VST Host)", 1);
    for (int i = 0; i < names.size(); ++i) {
        cbSetLoopMidi_.addItem(names[i], i + 2);
    }
    auto active = processor_.getActiveDirectMidiPortName();
    int activeIdx = names.indexOf(active);
    cbSetLoopMidi_.setSelectedId(activeIdx >= 0 ? activeIdx + 2 : 1, juce::dontSendNotification);
}

DublerAudioProcessorEditor::~DublerAudioProcessorEditor() {
    btnDragMidi_.removeMouseListener(this);
    setLookAndFeel(nullptr);
}

juce::Colour DublerAudioProcessorEditor::bgColour() const {
    return midnightTheme_ ? kBgMidnight : kBgObsidian;
}

juce::Colour DublerAudioProcessorEditor::cardColour() const {
    return midnightTheme_ ? juce::Colour(0xff121a2c) : kSurface;
}

juce::Colour DublerAudioProcessorEditor::borderColour() const {
    return midnightTheme_ ? juce::Colour(0xff24324d) : kBorder;
}

void DublerAudioProcessorEditor::syncSensitivitySliderFromConfidence() {
    float conf = processor_.apvts.getRawParameterValue("confidence")->load();
    float sensPct = std::clamp(((0.95f - conf) / (0.95f - 0.40f)) * 100.0f, 0.0f, 100.0f);
    slSens_.setValue(std::round(sensPct), juce::dontSendNotification);
}

void DublerAudioProcessorEditor::setupFlatCombo(juce::ComboBox& box, const juce::String& paramId,
                                                const juce::StringArray& items) {
    box.addItemList(items, 1);
    box.setColour(juce::ComboBox::backgroundColourId, kSurface);
    box.setColour(juce::ComboBox::textColourId, kTextMain);
    box.setColour(juce::ComboBox::outlineColourId, kBorder);
    addAndMakeVisible(box);
    comboAtts_.push_back(std::make_unique<ComboAtt>(processor_.apvts, paramId, box));
}

void DublerAudioProcessorEditor::setupMinimalSlider(juce::Slider& slider) {
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible(slider);
}

void DublerAudioProcessorEditor::updateViewVisibility() {
    const bool m = !showSettings_;
    const bool s = showSettings_;

    // Main controls
    cbPreset_.setVisible(m);
    btnUndo_.setVisible(m);
    btnBypass_.setVisible(m);
    btnPanic_.setVisible(m);
    btnSettings_.setVisible(m);
    btnLive_.setVisible(m);
    cbInputCh_.setVisible(m);
    slInputGain_.setVisible(m);
    slGate_.setVisible(m);
    slSens_.setVisible(m);
    slSmooth_.setVisible(m);
    cbMode_.setVisible(m);
    cbKey_.setVisible(m);
    cbScale_.setVisible(m);
    cbOctave_.setVisible(m);
    cbBendMode_.setVisible(m);
    cbVelocity_.setVisible(m);
    cbChord_.setVisible(m);
    cbMidiCh_.setVisible(m);
    btnRecMidi_.setVisible(m);
    btnDragMidi_.setVisible(m);

    // Settings controls
    btnCloseSettings_.setVisible(s);
    cbSetChannel_.setVisible(s);
    cbSetBendRange_.setVisible(s);
    cbSetCc_.setVisible(s);
    cbSetVocalRange_.setVisible(s);
    cbSetDrumCh_.setVisible(s);
    cbSetMode_.setVisible(s);
    cbSetTheme_.setVisible(s);
    cbSetPreset_.setVisible(s);
    slSetGain_.setVisible(s);
    slSetConf_.setVisible(s);
    slSetMinLen_.setVisible(s);
    slSetDrumSens_.setVisible(s);
    btnSetMonitor_.setVisible(s);
    btnSetLegato_.setVisible(s);
    btnCalibrate_.setVisible(s);
    btnPresetSave_.setVisible(s);
    btnPresetLoad_.setVisible(s);
    btnPresetReset_.setVisible(s);
    btnSetupGuide_.setVisible(s);
    btnTestC4_.setVisible(s);
    cbSetLoopMidi_.setVisible(s);
    btnRefreshMidi_.setVisible(s);
}

void DublerAudioProcessorEditor::resized() {
    const int W = getWidth();
    const int H = getHeight();

    // Header (58 px)
    auto header = juce::Rectangle<int>(0, 0, W, 58);
    cbPreset_.setBounds(118, 13, 184, 32);
    int rx = W - 16;
    btnLive_.setBounds(rx - 86, 11, 86, 36);
    rx -= 96;
    rx -= 52; // latency readout slot
    btnSettings_.setBounds(rx - 90, 12, 90, 34);
    rx -= 98;
    btnPanic_.setBounds(rx - 66, 12, 66, 34);
    rx -= 74;
    btnBypass_.setBounds(rx - 72, 12, 72, 34);
    rx -= 80;
    btnUndo_.setBounds(rx - 70, 12, 70, 34);

    // Footer (68 px)
    footerRect_ = juce::Rectangle<int>(0, H - 68, W, 68);
    btnRecMidi_.setBounds(18, H - 52, 108, 36);
    btnDragMidi_.setBounds(W - 116, H - 50, 98, 32);
    pianoRollRect_ = juce::Rectangle<int>(142, H - 60, W - 270, 52);

    // 3 Columns
    const int bodyY = header.getBottom();
    const int bodyH = footerRect_.getY() - bodyY;
    leftColRect_ = juce::Rectangle<int>(0, bodyY, 226, bodyH);
    rightColRect_ = juce::Rectangle<int>(W - 226, bodyY, 226, bodyH);
    centerColRect_ = juce::Rectangle<int>(leftColRect_.getRight(), bodyY, W - 452, bodyH);

    // Left INPUT controls
    int lx = 18;
    int lw = 190;
    cbInputCh_.setBounds(lx, bodyY + 42, lw, 30);
    levelBarRect_ = juce::Rectangle<int>(lx, bodyY + 104, lw, 6);
    slInputGain_.setBounds(lx, bodyY + 146, lw, 20);
    slGate_.setBounds(lx, bodyY + 196, lw, 20);
    slSens_.setBounds(lx, bodyY + 246, lw, 20);
    slSmooth_.setBounds(lx, bodyY + 296, lw, 20);

    // Bottom of Left column: Beatbox mode + mini K/S/H pads
    cbMode_.setBounds(lx, bodyY + bodyH - 86, lw, 28);
    int pw = (lw - 12) / 3;
    for (int i = 0; i < 3; ++i) {
        miniPadRects_[static_cast<size_t>(i)] = juce::Rectangle<int>(lx + i * (pw + 6), bodyY + bodyH - 48, pw, 32);
    }

    // Right MELODY / MIDI row cards
    const int rStart = bodyY + 42;
    const int rowH = 38;
    const int rowGap = 10;
    juce::ComboBox* rCombos[7] = {&cbKey_, &cbScale_, &cbOctave_, &cbBendMode_, &cbVelocity_, &cbChord_, &cbMidiCh_};
    for (int i = 0; i < 7; ++i) {
        rightRows_[static_cast<size_t>(i)] = juce::Rectangle<int>(rightColRect_.getX() + 14, rStart + i * (rowH + rowGap), 198, rowH);
        auto inner = rightRows_[static_cast<size_t>(i)].reduced(6, 4);
        rCombos[i]->setBounds(inner.removeFromRight(120));
    }

    // Settings 2x3 card layout
    btnCloseSettings_.setBounds(W - 108, 22, 84, 34);
    const int padX = 28;
    const int topY = 76;
    const int gap = 16;
    const int cardW = (W - padX * 2 - gap) / 2;
    const int cardH = 154;
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 2; ++col) {
            settingsCards_[static_cast<size_t>(row * 2 + col)] = juce::Rectangle<int>(
                padX + col * (cardW + gap), topY + row * (cardH + gap), cardW, cardH);
        }
    }

    auto placeRight = [](juce::Rectangle<int> card, int rowIdx, int w) {
        return juce::Rectangle<int>(card.getRight() - 18 - w, card.getY() + 40 + rowIdx * 28, w, 24);
    };

    // Card 0: AUDIO INPUT
    cbSetChannel_.setBounds(placeRight(settingsCards_[0], 0, 140));
    slSetGain_.setBounds(placeRight(settingsCards_[0], 1, 140));
    btnSetMonitor_.setBounds(placeRight(settingsCards_[0], 2, 60));
    btnCalibrate_.setBounds(placeRight(settingsCards_[0], 3, 120));

    // Card 1: MIDI OUTPUT (loopMIDI Direct Out + Drum Ch + Bend Range + CC)
    auto loopRow = placeRight(settingsCards_[1], 0, 190);
    btnRefreshMidi_.setBounds(loopRow.removeFromRight(28));
    loopRow.removeFromRight(4);
    cbSetLoopMidi_.setBounds(loopRow);
    cbSetDrumCh_.setBounds(placeRight(settingsCards_[1], 1, 86));
    cbSetBendRange_.setBounds(placeRight(settingsCards_[1], 2, 100));
    cbSetCc_.setBounds(placeRight(settingsCards_[1], 3, 130));

    // Card 2: NOTE DETECTION
    cbSetVocalRange_.setBounds(placeRight(settingsCards_[2], 0, 120));
    slSetConf_.setBounds(placeRight(settingsCards_[2], 1, 130));
    slSetMinLen_.setBounds(placeRight(settingsCards_[2], 2, 130));
    slSetDrumSens_.setBounds(placeRight(settingsCards_[2], 3, 130));

    // Card 3: PRESETS + Legato toggle
    cbSetPreset_.setBounds(placeRight(settingsCards_[3], 0, 170));
    auto actArea = placeRight(settingsCards_[3], 1, 198);
    btnPresetSave_.setBounds(actArea.removeFromLeft(62));
    actArea.removeFromLeft(6);
    btnPresetLoad_.setBounds(actArea.removeFromLeft(62));
    actArea.removeFromLeft(6);
    btnPresetReset_.setBounds(actArea);
    btnSetLegato_.setBounds(placeRight(settingsCards_[3], 3, 60));

    // Card 5: GENERAL
    cbSetMode_.setBounds(placeRight(settingsCards_[5], 0, 120));
    cbSetTheme_.setBounds(placeRight(settingsCards_[5], 1, 120));
    btnSetupGuide_.setBounds(placeRight(settingsCards_[5], 2, 124));
    btnTestC4_.setBounds(placeRight(settingsCards_[5], 3, 96));
}

void DublerAudioProcessorEditor::mouseDown(const juce::MouseEvent& e) {
    if (e.eventComponent == &btnDragMidi_) {
        draggingMidi_ = true;
        dragMidiLaunched_ = false;
        return;
    }
    if (showSettings_) return;
    auto pt = e.getPosition();

    // Check mini drum pads (K / S / H)
    for (int i = 0; i < 3; ++i) {
        if (miniPadRects_[static_cast<size_t>(i)].contains(pt)) {
            processor_.triggerManualDrum(i + 1);
            padFlash_[static_cast<size_t>(i)] = 6;
            drumCenterTicks_ = 18;
            lastDrumCenterKind_ = i + 1;
            repaint();
            return;
        }
    }

    // Check clicking a Note Wheel circle -> sets Key Root!
    for (int i = 0; i < 12; ++i) {
        if (wheelNodeCenters_[static_cast<size_t>(i)].getDistanceFrom(pt.toFloat()) <= wheelNodeRadius_) {
            cbKey_.setSelectedItemIndex(i, juce::sendNotificationSync);
            repaint();
            return;
        }
    }
}

void DublerAudioProcessorEditor::mouseDrag(const juce::MouseEvent& e) {
    if (e.eventComponent == &btnDragMidi_ && draggingMidi_ && !dragMidiLaunched_) {
        if (e.getDistanceFromDragStart() >= 6 && processor_.getRecordedNoteCount() > 0) {
            dragMidiLaunched_ = true;
            if (processor_.isRecording()) {
                processor_.setRecording(false);
                btnRecMidi_.setButtonText("REC MIDI");
                btnRecMidi_.setColour(juce::TextButton::buttonColourId, kRedBg);
                btnRecMidi_.setColour(juce::TextButton::textColourOffId, kRed);
            }
            auto tempFile = processor_.exportRecordedMidiToTemp();
            if (tempFile.existsAsFile()) {
                performExternalDragDropOfFiles({tempFile.getFullPathName()}, false);
            }
        }
    }
}

void DublerAudioProcessorEditor::mouseUp(const juce::MouseEvent& e) {
    if (e.eventComponent == &btnDragMidi_) {
        draggingMidi_ = false;
    }
}

void DublerAudioProcessorEditor::timerCallback() {
    telem_ = processor_.getTelemetry();
    midnightTheme_ = (processor_.apvts.getRawParameterValue("theme")->load() > 0.5f);

    // Keep Undo button visual enabled state synced
    const bool canUndo = processor_.undoManager.canUndo();
    btnUndo_.setEnabled(canUndo);
    btnUndo_.setAlpha(canUndo ? 1.0f : 0.45f);

    // Keep Sensitivity slider bidirectionally synced when Confidence moves in Settings
    if (!slSens_.isMouseButtonDown()) {
        syncSensitivitySliderFromConfidence();
    }

    if (telem_.leftDb <= -88.0f && telem_.rightDb <= -88.0f) {
        if (silentTicks_ < 300) ++silentTicks_;
    } else {
        silentTicks_ = 0;
    }

    // Calibration confirmation text
    if (processor_.consumeCalibrationFinished()) {
        btnCalibrate_.setButtonText("Set " + juce::String(processor_.getLastCalibratedGateDb(), 0) + " dB");
        calibMsgTicks_ = 75; // ~2.5s
    } else if (calibMsgTicks_ > 0) {
        --calibMsgTicks_;
    } else if (!processor_.isCalibrating() && btnCalibrate_.getButtonText() != "Start") {
        btnCalibrate_.setButtonText("Start");
    }

    // Drum pad flash + drum piano-roll bar
    if (telem_.drumSeq != lastDrumSeq_) {
        lastDrumSeq_ = telem_.drumSeq;
        if (telem_.lastDrumKind >= 1 && telem_.lastDrumKind <= 3) {
            padFlash_[static_cast<size_t>(telem_.lastDrumKind - 1)] = 6;
            drumCenterTicks_ = 18;
            lastDrumCenterKind_ = telem_.lastDrumKind;
            int drumRowNote = (telem_.lastDrumKind == 1) ? 44 : ((telem_.lastDrumKind == 2) ? 54 : 68);
            noteBars_.push_back({drumRowNote, 0.985f, 0.02f, false, telem_.lastDrumKind});
        }
    }
    for (int& f : padFlash_) if (f > 0) --f;
    if (drumCenterTicks_ > 0) --drumCenterTicks_;

    // Update scrolling piano-roll bars in footer
    const float scrollSpeed = 0.0085f;
    for (auto& bar : noteBars_) {
        if (bar.active) {
            bar.wNorm += scrollSpeed;
            bar.xNorm -= scrollSpeed;
        } else {
            bar.xNorm -= scrollSpeed;
        }
    }
    noteBars_.erase(std::remove_if(noteBars_.begin(), noteBars_.end(),
                                   [](const NoteBar& b) { return b.xNorm + b.wNorm < 0.0f; }),
                    noteBars_.end());

    if (telem_.activeNote >= 0) {
        if (telem_.activeNote != lastBarNote_) {
            for (auto& bar : noteBars_) bar.active = false;
            noteBars_.push_back({telem_.activeNote, 0.99f, 0.01f, true, 0});
            lastBarNote_ = telem_.activeNote;
        }
    } else {
        for (auto& bar : noteBars_) bar.active = false;
        lastBarNote_ = -1;
    }

    repaint();
}

void DublerAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(bgColour());
    if (showSettings_) {
        drawSettingsView(g);
    } else {
        drawMainView(g);
    }
}

void DublerAudioProcessorEditor::drawMainView(juce::Graphics& g) {
    const int W = getWidth();

    // Header divider & logo
    g.setColour(kDivider);
    g.drawHorizontalLine(58, 0.0f, static_cast<float>(W));
    g.setColour(kTextMain);
    g.setFont(juce::Font(juce::FontOptions(17.5f, juce::Font::bold)));
    g.drawText("DublerVox", 18, 0, 100, 58, juce::Justification::centredLeft);

    // Latency readout before LIVE button
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(12.5f)));
    g.drawText(juce::String(telem_.latencyMs) + " ms", W - 156, 0, 48, 58, juce::Justification::centredRight);

    // Column dividers
    g.setColour(kDivider);
    g.drawVerticalLine(leftColRect_.getRight(), static_cast<float>(leftColRect_.getY()), static_cast<float>(leftColRect_.getBottom()));
    g.drawVerticalLine(rightColRect_.getX(), static_cast<float>(rightColRect_.getY()), static_cast<float>(rightColRect_.getBottom()));
    g.drawHorizontalLine(footerRect_.getY(), 0.0f, static_cast<float>(W));

    // Left INPUT Column labels & live readouts
    const int lx = 18;
    const int lw = 190;
    const int by = leftColRect_.getY();
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("INPUT", lx, by + 16, lw, 16, juce::Justification::left);

    auto drawStatLbl = [&](const juce::String& name, const juce::String& val, int y) {
        g.setColour(kTextMain);
        g.setFont(juce::Font(juce::FontOptions(12.5f)));
        g.drawText(name, lx, y, 110, 18, juce::Justification::left);
        g.setColour(kTextMuted);
        g.drawText(val, lx + 110, y, lw - 110, 18, juce::Justification::right);
    };

    float gainVal = processor_.apvts.getRawParameterValue("inputGainDb")->load();
    float gateVal = processor_.apvts.getRawParameterValue("gateDb")->load();
    int sensPct = static_cast<int>(std::lround(slSens_.getValue()));
    int smoothMs = static_cast<int>(std::lround(processor_.apvts.getRawParameterValue("debounceMs")->load()));

    drawStatLbl("Level", juce::String(telem_.rmsDb, 0) + " dB", by + 84);
    drawLevelBar(g, levelBarRect_);

    drawStatLbl("Input Gain", (gainVal >= 0 ? "+" : "") + juce::String(gainVal, 1) + " dB", by + 126);
    drawStatLbl("Noise Gate", juce::String(gateVal, 0) + " dB", by + 176);
    drawStatLbl("Sensitivity", juce::String(sensPct) + "%", by + 226);
    drawStatLbl("Smoothing", juce::String(smoothMs) + " ms", by + 276);

    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText("BEATBOX / MODE", lx, by + leftColRect_.getHeight() - 106, lw, 16, juce::Justification::left);
    drawMiniDrumPads(g);

    // Center NOTE WHEEL PRO
    drawNoteWheel(g, centerColRect_);

    // Right MELODY / MIDI Column
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("MELODY / MIDI", rightColRect_.getX() + 14, rightColRect_.getY() + 16, 180, 16, juce::Justification::left);

    static const char* kRowLabels[7] = {"Key", "Scale", "Octave", "Pitch Bend", "Velocity", "Chords", "MIDI Out"};
    for (int i = 0; i < 7; ++i) {
        drawRowBox(g, rightRows_[static_cast<size_t>(i)], kRowLabels[i]);
    }

    // Bottom Piano-Roll Strip
    drawPianoRollStrip(g, pianoRollRect_);
}

void DublerAudioProcessorEditor::drawRowBox(juce::Graphics& g, juce::Rectangle<int> row, const juce::String& label) {
    g.setColour(cardColour());
    g.fillRoundedRectangle(row.toFloat(), 7.0f);
    g.setColour(borderColour());
    g.drawRoundedRectangle(row.toFloat(), 7.0f, 1.0f);
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText(label, row.getX() + 12, row.getY(), 76, row.getHeight(), juce::Justification::centredLeft);
}

void DublerAudioProcessorEditor::drawLevelBar(juce::Graphics& g, juce::Rectangle<int> area) {
    g.setColour(borderColour());
    g.fillRoundedRectangle(area.toFloat(), 2.5f);
    float norm = std::clamp((telem_.rmsDb + 70.0f) / 70.0f, 0.0f, 1.0f);
    g.setColour(telem_.clipping ? kRed : kAmber);
    g.fillRoundedRectangle(static_cast<float>(area.getX()), static_cast<float>(area.getY()),
                           norm * static_cast<float>(area.getWidth()), static_cast<float>(area.getHeight()), 2.5f);
}

void DublerAudioProcessorEditor::drawMiniDrumPads(juce::Graphics& g) {
    static const char* kLabels[3] = {"K #36", "S #38", "H #42"};
    const juce::Colour kCols[3] = {kRed, kAmber, kGreen};
    for (int i = 0; i < 3; ++i) {
        auto r = miniPadRects_[static_cast<size_t>(i)];
        bool lit = padFlash_[static_cast<size_t>(i)] > 0;
        g.setColour(lit ? kCols[i] : cardColour());
        g.fillRoundedRectangle(r.toFloat(), 6.0f);
        g.setColour(lit ? kCols[i] : borderColour());
        g.drawRoundedRectangle(r.toFloat(), 6.0f, 1.0f);
        g.setColour(lit ? kBgObsidian : kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(kLabels[i], r, juce::Justification::centred);
    }
}

void DublerAudioProcessorEditor::drawNoteWheel(juce::Graphics& g, juce::Rectangle<int> area) {
    const float cx = static_cast<float>(area.getCentreX());
    const float cy = static_cast<float>(area.getCentreY());
    const float maxR = std::min(static_cast<float>(area.getWidth()), static_cast<float>(area.getHeight())) * 0.43f;
    const float nodeRingR = maxR * 0.80f;
    const float innerR = maxR * 0.56f;
    wheelNodeRadius_ = std::max(18.0f, maxR * 0.145f);

    // Subtle concentric rings
    g.setColour(cardColour());
    g.fillEllipse(cx - maxR, cy - maxR, maxR * 2.0f, maxR * 2.0f);
    g.setColour(borderColour());
    g.drawEllipse(cx - maxR, cy - maxR, maxR * 2.0f, maxR * 2.0f, 1.2f);
    g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

    auto p = processor_.readCurrentParams();
    auto allowed = dubler::allowedPitchClasses(p.keyRoot, p.scaleIndex);
    int activePc = (telem_.activeNote >= 0) ? (telem_.activeNote % 12) : -1;

    auto isChordPc = [this](int pc) {
        for (int n = 0; n < 128; ++n) {
            if (n % 12 != pc) continue;
            bool on = (n < 64) ? ((telem_.chordMaskLow & (1ULL << n)) != 0)
                               : ((telem_.chordMaskHigh & (1ULL << (n - 64))) != 0);
            if (on) return true;
        }
        return false;
    };

    for (int i = 0; i < 12; ++i) {
        const double angle = (static_cast<double>(i) / 12.0) * 2.0 * dubler::kPi - dubler::kPi * 0.5;
        const float nx = cx + static_cast<float>(std::cos(angle)) * nodeRingR;
        const float ny = cy + static_cast<float>(std::sin(angle)) * nodeRingR;
        wheelNodeCenters_[static_cast<size_t>(i)] = {nx, ny};

        bool isActive = (i == activePc);
        bool inChord = isChordPc(i);
        bool inScale = allowed[static_cast<size_t>(i)];

        if (isActive) {
            g.setColour(kAmber.withAlpha(0.22f));
            g.fillEllipse(nx - wheelNodeRadius_ - 5.0f, ny - wheelNodeRadius_ - 5.0f,
                          (wheelNodeRadius_ + 5.0f) * 2.0f, (wheelNodeRadius_ + 5.0f) * 2.0f);
            g.setColour(kAmber);
            g.fillEllipse(nx - wheelNodeRadius_, ny - wheelNodeRadius_, wheelNodeRadius_ * 2.0f, wheelNodeRadius_ * 2.0f);
            g.setColour(kBgObsidian);
        } else if (inChord) {
            g.setColour(kSurfaceAlt);
            g.fillEllipse(nx - wheelNodeRadius_, ny - wheelNodeRadius_, wheelNodeRadius_ * 2.0f, wheelNodeRadius_ * 2.0f);
            g.setColour(kAmber);
            g.drawEllipse(nx - wheelNodeRadius_, ny - wheelNodeRadius_, wheelNodeRadius_ * 2.0f, wheelNodeRadius_ * 2.0f, 1.8f);
            g.setColour(kAmber);
        } else if (inScale) {
            g.setColour(kSurfaceAlt);
            g.fillEllipse(nx - wheelNodeRadius_, ny - wheelNodeRadius_, wheelNodeRadius_ * 2.0f, wheelNodeRadius_ * 2.0f);
            g.setColour(borderColour().brighter(0.2f));
            g.drawEllipse(nx - wheelNodeRadius_, ny - wheelNodeRadius_, wheelNodeRadius_ * 2.0f, wheelNodeRadius_ * 2.0f, 1.0f);
            g.setColour(kTextMain);
        } else {
            g.setColour(juce::Colour(0xff14161b));
            g.fillEllipse(nx - wheelNodeRadius_, ny - wheelNodeRadius_, wheelNodeRadius_ * 2.0f, wheelNodeRadius_ * 2.0f);
            g.setColour(kDivider);
            g.drawEllipse(nx - wheelNodeRadius_, ny - wheelNodeRadius_, wheelNodeRadius_ * 2.0f, wheelNodeRadius_ * 2.0f, 1.0f);
            g.setColour(kTextDim);
        }

        g.setFont(juce::Font(juce::FontOptions(13.5f, isActive ? juce::Font::bold : juce::Font::plain)));
        g.drawText(dubler::kNoteNames[static_cast<size_t>(i)],
                   static_cast<int>(nx - wheelNodeRadius_), static_cast<int>(ny - wheelNodeRadius_),
                   static_cast<int>(wheelNodeRadius_ * 2.0f), static_cast<int>(wheelNodeRadius_ * 2.0f),
                   juce::Justification::centred);
    }

    // Center Note / Beatbox Readout
    bool voiced = telem_.activeNote >= 0;
    bool noSig = silentTicks_ >= 35;
    bool beatboxActive = (p.engineMode == 1 && drumCenterTicks_ > 0 && lastDrumCenterKind_ >= 1);

    if (beatboxActive) {
        static const char* kDrumNames[3] = {"KICK", "SNARE", "HI-HAT"};
        const juce::Colour kCols[3] = {kRed, kAmber, kGreen};
        int di = lastDrumCenterKind_ - 1;
        g.setColour(kCols[di]);
        g.setFont(juce::Font(juce::FontOptions(40.0f, juce::Font::bold)));
        g.drawText(kDrumNames[di],
                   static_cast<int>(cx - innerR), static_cast<int>(cy - 48),
                   static_cast<int>(innerR * 2.0f), 58, juce::Justification::centred);
        g.setColour(kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(13.5f)));
        g.drawText("Drum Ch " + juce::String(p.drumChannel + 1) + " (FPC)",
                   static_cast<int>(cx - innerR), static_cast<int>(cy + 12),
                   static_cast<int>(innerR * 2.0f), 20, juce::Justification::centred);
        return;
    }

    g.setColour(voiced ? kTextMain : kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(56.0f, juce::Font::bold)));
    g.drawText(voiced ? dubler::midiToName(telem_.activeNote) : (p.engineMode == 1 ? "DRUM" : "--"),
               static_cast<int>(cx - innerR), static_cast<int>(cy - 54),
               static_cast<int>(innerR * 2.0f), 62, juce::Justification::centred);

    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(14.5f)));
    juce::String freqText = voiced ? (juce::String(telem_.freqHz, 1) + " Hz")
                                   : (!processor_.isLiveEnabled() ? "Paused"
                                     : (noSig ? "No mic signal" : (p.engineMode == 1 ? "Beatbox ready" : "Listening...")));
    g.drawText(freqText, static_cast<int>(cx - innerR), static_cast<int>(cy + 8),
               static_cast<int>(innerR * 2.0f), 20, juce::Justification::centred);

    // Sleek Cents Bar + Glowing Amber Dot
    const float barW = std::min(118.0f, innerR * 1.25f);
    const float barY = cy + 38.0f;
    g.setColour(borderColour());
    g.fillRoundedRectangle(cx - barW * 0.5f, barY, barW, 4.0f, 2.0f);

    float cl = voiced ? std::clamp(telem_.centsOffset, -50.0f, 50.0f) : 0.0f;
    float dotX = cx + (cl / 50.0f) * (barW * 0.48f);
    g.setColour(voiced ? kAmber : kTextDim);
    g.fillEllipse(dotX - 5.5f, barY - 3.5f, 11.0f, 11.0f);

    juce::String centsText = noSig ? ("L:" + juce::String(telem_.leftDb, 0) + " R:" + juce::String(telem_.rightDb, 0) + " dB")
                                   : (voiced ? ((telem_.centsOffset >= 0 ? "+" : "") + juce::String(telem_.centsOffset, 0) + " cents")
                                             : "0 cents");
    g.setColour(noSig ? kAmber : kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText(centsText, static_cast<int>(cx - innerR), static_cast<int>(barY + 14),
               static_cast<int>(innerR * 2.0f), 18, juce::Justification::centred);
}

void DublerAudioProcessorEditor::drawPianoRollStrip(juce::Graphics& g, juce::Rectangle<int> area) {
    const float loM = 40.0f, hiM = 78.0f;
    const juce::Colour drumCols[3] = {kRed, kAmber, kGreen};
    for (const auto& bar : noteBars_) {
        float x = static_cast<float>(area.getX()) + bar.xNorm * static_cast<float>(area.getWidth());
        float w = std::max(6.0f, bar.wNorm * static_cast<float>(area.getWidth()));
        float normY = std::clamp((static_cast<float>(bar.midiNote) - loM) / (hiM - loM), 0.0f, 1.0f);
        float y = static_cast<float>(area.getBottom()) - 6.0f - normY * (static_cast<float>(area.getHeight()) - 14.0f);
        g.setColour(bar.drumKind >= 1 && bar.drumKind <= 3 ? drumCols[bar.drumKind - 1] : kAmber);
        g.fillRoundedRectangle(x, y, w, 6.5f, 2.0f);
    }

    if (processor_.isRecording()) {
        g.setColour(kRed);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText("REC " + juce::String(processor_.getRecordedDurationSec(), 1) + "s · " +
                       juce::String(processor_.getRecordedNoteCount()) + " notes",
                   area.getX() + 4, area.getY() + 2, 180, 14, juce::Justification::left);
    } else if (processor_.getRecordedNoteCount() > 0) {
        g.setColour(kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText("Take ready: " + juce::String(processor_.getRecordedNoteCount()) + " notes (drag/click ->)",
                   area.getX() + 4, area.getY() + 2, 240, 14, juce::Justification::left);
    }
}

void DublerAudioProcessorEditor::drawSettingsView(juce::Graphics& g) {
    g.setColour(kTextMain);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("Settings", 28, 18, 300, 40, juce::Justification::centredLeft);

    drawSettingsCard(g, settingsCards_[0], "AUDIO INPUT");
    drawSettingsCard(g, settingsCards_[1], "MIDI OUTPUT");
    drawSettingsCard(g, settingsCards_[2], "NOTE DETECTION");
    drawSettingsCard(g, settingsCards_[3], "PRESETS");
    drawSettingsCard(g, settingsCards_[4], "STATUS MESSAGES");
    drawSettingsCard(g, settingsCards_[5], "GENERAL");

    auto drawSetRow = [&](int cardIdx, int rowIdx, const juce::String& label, const juce::String& rightVal = {}) {
        const auto& c = settingsCards_[static_cast<size_t>(cardIdx)];
        int ry = c.getY() + 40 + rowIdx * 28;
        g.setColour(kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(12.5f)));
        g.drawText(label, c.getX() + 18, ry, 195, 24, juce::Justification::centredLeft);
        if (rightVal.isNotEmpty()) {
            g.setColour(kTextMain);
            g.drawText(rightVal, c.getRight() - 210, ry, 192, 24, juce::Justification::centredRight);
        }
    };

    float gDb = processor_.apvts.getRawParameterValue("inputGainDb")->load();
    drawSetRow(0, 0, "Channel");
    drawSetRow(0, 1, "Input gain (" + juce::String(gDb, 1) + " dB)");
    drawSetRow(0, 2, "Dry monitor");
    drawSetRow(0, 3, "Calibrate noise");

    drawSetRow(1, 0, "loopMIDI Port");
    drawSetRow(1, 1, "Drum channel (FPC)");
    drawSetRow(1, 2, "Pitch bend range");
    drawSetRow(1, 3, "Expression CC");

    int cPct = static_cast<int>(std::lround(processor_.apvts.getRawParameterValue("confidence")->load() * 100.0f));
    int ms = static_cast<int>(std::lround(processor_.apvts.getRawParameterValue("debounceMs")->load()));
    int dPct = static_cast<int>(std::lround(processor_.apvts.getRawParameterValue("drumSens")->load() * 100.0f));
    drawSetRow(2, 0, "Vocal range");
    drawSetRow(2, 1, "Min confidence (" + juce::String(cPct) + "%)");
    drawSetRow(2, 2, "Min note length (" + juce::String(ms) + " ms)");
    drawSetRow(2, 3, "Drum sensitivity (" + juce::String(dPct) + "%)");

    drawSetRow(3, 0, "Current");
    drawSetRow(3, 1, "Actions");
    drawSetRow(3, 2, "Sample rate", juce::String(telem_.sampleRate / 1000.0, 1) + " kHz · " + juce::String(telem_.inputChannels) + " in");
    drawSetRow(3, 3, "Legato overlap");

    // Status Messages card (live dots!)
    const auto& sc = settingsCards_[4];
    bool noSig = (silentTicks_ >= 35);
    bool clip = telem_.clipping;
    bool loopOpen = processor_.isDirectMidiOpen();
    auto drawStatusLine = [&](int rowIdx, bool active, const juce::Colour& col, const juce::String& title, const juce::String& hint) {
        int ry = sc.getY() + 44 + rowIdx * 28;
        g.setColour(active ? col : kTextDim);
        g.fillEllipse(static_cast<float>(sc.getX() + 18), static_cast<float>(ry + 6), 8.0f, 8.0f);
        g.setColour(active ? kTextMain : kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(12.5f)));
        g.drawText(title, sc.getX() + 34, ry, 160, 20, juce::Justification::centredLeft);
        g.setColour(active ? col : kTextMuted);
        g.drawText(hint, sc.getRight() - 220, ry, 202, 20, juce::Justification::centredRight);
    };

    drawStatusLine(0, noSig, kAmber, "No signal", noSig ? "Check Mic / FL Mixer" : "OK");
    drawStatusLine(1, clip, kRed, "Clipping", clip ? "Lower input gain" : "OK");
    drawStatusLine(2, true, loopOpen ? kGreen : kAmber,
                   loopOpen ? "loopMIDI live" : "No loopMIDI",
                   loopOpen ? (processor_.getActiveDirectMidiPortName() + " (FL Rec!)") : "Pick port for FL Rec");
    drawStatusLine(3, false, kTextMuted, "Input L / R",
                   juce::String(telem_.leftDb, 0) + " / " + juce::String(telem_.rightDb, 0) + " dB");

    drawSetRow(5, 0, "Mode");
    drawSetRow(5, 1, "Theme");
    drawSetRow(5, 2, "Help");
    drawSetRow(5, 3, "MIDI check");
}

void DublerAudioProcessorEditor::drawSettingsCard(juce::Graphics& g, juce::Rectangle<int> card, const juce::String& title) {
    g.setColour(cardColour());
    g.fillRoundedRectangle(card.toFloat(), 10.0f);
    g.setColour(borderColour());
    g.drawRoundedRectangle(card.toFloat(), 10.0f, 1.0f);
    g.setColour(kAmber);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText(title, card.getX() + 18, card.getY() + 14, 220, 18, juce::Justification::centredLeft);
}

void DublerAudioProcessorEditor::showSetupGuide() {
    juce::AlertWindow::showMessageBoxAsync(
        juce::AlertWindow::InfoIcon,
        "DublerVox — FL Studio Red Record Button (Real-Time Piano Roll)",
        "1. Open loopMIDI on Windows -> create port named: DublerMIDI\n\n"
        "2. In DublerVox.exe (Standalone):\n"
        "   - Top 'Options -> Audio/MIDI Settings' -> pick your Microphone (128/256 buf)\n"
        "   - Inside DublerVox 'Settings -> MIDI OUTPUT -> loopMIDI Port': pick 'DublerMIDI'\n"
        "   (Tip: click the refresh icon if you opened loopMIDI after launching DublerVox!)\n\n"
        "3. In FL Studio:\n"
        "   - Press F10 (MIDI Settings) -> Input -> select 'DublerMIDI' -> Enable!\n"
        "   - Select any Synth / Piano / FPC in Channel Rack\n"
        "   - Press FL Studio's RED RECORD BUTTON -> Play -> Sing or Beatbox!\n"
        "   - Notes record LIVE straight into the active Pattern's Piano Roll!\n\n"
        "4. Also works inside DublerVox.vst3 via 'REC MIDI' -> 'Drag MIDI'!");
}

void DublerAudioProcessorEditor::handleSavePreset() {
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Save DublerVox Preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.dvox");
    fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc) {
            auto f = fc.getResult();
            if (f != juce::File{}) processor_.savePresetToFile(f.withFileExtension(".dvox"));
        });
}

void DublerAudioProcessorEditor::handleLoadPreset() {
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Load DublerVox Preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.dvox");
    fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc) {
            auto f = fc.getResult();
            if (f.existsAsFile()) processor_.loadPresetFromFile(f);
        });
}

void DublerAudioProcessorEditor::handleSaveOrDragMidi() {
    if (processor_.isRecording()) {
        processor_.setRecording(false);
        btnRecMidi_.setButtonText("REC MIDI");
        btnRecMidi_.setColour(juce::TextButton::buttonColourId, kRedBg);
        btnRecMidi_.setColour(juce::TextButton::textColourOffId, kRed);
    }
    if (processor_.getRecordedNoteCount() <= 0) {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::InfoIcon, "No MIDI Recorded",
            "Click 'REC MIDI', sing or beatbox a take, then click 'Drag MIDI' to save/drag .mid into FL Studio!");
        return;
    }

    auto tempFile = processor_.exportRecordedMidiToTemp();
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Save DublerVox MIDI Take for FL Studio",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile("dublervox_take.mid"),
        "*.mid");
    fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, tempFile](const juce::FileChooser& fc) {
            auto dest = fc.getResult();
            if (dest != juce::File{}) {
                processor_.exportRecordedMidiToFile(dest.withFileExtension(".mid"));
            }
        });
}
