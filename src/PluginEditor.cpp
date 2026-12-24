#include "PluginEditor.h"

namespace {
const juce::Colour kBgDark     (0xff0f1218);
const juce::Colour kBgCard     (0xff171c26);
const juce::Colour kBgInput    (0xff212836);
const juce::Colour kBorder     (0xff2a3346);
const juce::Colour kTextMain   (0xfff1f5f9);
const juce::Colour kTextMuted  (0xff94a3b8);
const juce::Colour kCyan       (0xff22d3ee);
const juce::Colour kGreen      (0xff10b981);
const juce::Colour kAmber      (0xfff59e0b);
const juce::Colour kRed        (0xffef4444);

inline bool isBlackPc(int pc) {
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}
} // namespace

DublerAudioProcessorEditor::DublerAudioProcessorEditor(DublerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor_(p) {
    setSize(880, 588);

    // Header buttons
    btnMicHelp_.setColour(juce::TextButton::buttonColourId, kBgInput);
    btnMicHelp_.setColour(juce::TextButton::textColourOffId, kAmber);
    btnMicHelp_.onClick = [this] {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::InfoIcon,
            "FL Studio Microphone Setup Checklist",
            "1. FL Studio -> Options -> Audio settings:\n"
            "   Device = FL Studio ASIO (or ASIO4ALL)\n"
            "   Click 'Show ASIO panel' -> Input = Your Microphone!\n\n"
            "2. Load DublerPy on a MIXER Track (NOT Channel Rack!).\n"
            "   Top-right of that Mixer Track -> Input dropdown -> pick 'In 1' (or Mic).\n"
            "   Keep input mode on 'External input only' / armed.\n\n"
            "3. Windows Settings -> Privacy & security -> Microphone:\n"
            "   Turn ON 'Microphone access' AND 'Let desktop apps access your mic'.\n\n"
            "4. MIDI Routing inside FL Studio (no loopMIDI needed):\n"
            "   DublerPy Gear Icon -> Settings -> MIDI Output Port = 1\n"
            "   Synth / FPC Gear Icon -> Settings -> MIDI Input Port = 1\n\n"
            "5. If mic level is low, raise 'Input Gain' (+6 to +18 dB) and lower 'Noise Gate'!");
    };
    addAndMakeVisible(btnMicHelp_);

    btnTest_.setColour(juce::TextButton::buttonColourId, kBgInput);
    btnTest_.setColour(juce::TextButton::textColourOffId, kTextMain);
    btnTest_.onClick = [this] { processor_.requestTestC4(); };
    addAndMakeVisible(btnTest_);

    btnPanic_.setColour(juce::TextButton::buttonColourId, kRed);
    btnPanic_.setColour(juce::TextButton::textColourOffId, kTextMain);
    btnPanic_.onClick = [this] { processor_.requestPanic(); };
    addAndMakeVisible(btnPanic_);

    btnMonitor_.setColour(juce::ToggleButton::textColourId, kTextMuted);
    addAndMakeVisible(btnMonitor_);
    buttonAtts_.push_back(std::make_unique<ButtonAtt>(processor_.apvts, "monitorDry", btnMonitor_));

    btnLegato_.setColour(juce::ToggleButton::textColourId, kTextMuted);
    addAndMakeVisible(btnLegato_);
    buttonAtts_.push_back(std::make_unique<ButtonAtt>(processor_.apvts, "legato", btnLegato_));

    // Combos
    juce::StringArray scales;
    for (const auto& s : dubler::getScales()) scales.add(s.name);

    setupCombo(cbMode_, "mode", {"Melody", "Beatbox", "Both"});
    setupCombo(cbKey_, "keyRoot", {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"});
    setupCombo(cbScale_, "scale", scales);
    setupCombo(cbChord_, "chordMode", {"Off", "Power (5th)", "Triad", "Seventh"});
    setupCombo(cbBendMode_, "bendMode", {"Off", "Vibrato", "Free"});
    setupCombo(cbBendRange_, "bendRange", {"±2", "±12", "±24"});
    setupCombo(cbCcMode_, "ccMode", {"Off", "Vol->CC11", "Vol->CC1", "Vowel->CC74"});
    setupCombo(cbInputCh_, "inputChannel", {"Auto", "In 1 (L)", "In 2 (R)", "Sum L+R"});

    auto initLbl = [this](juce::Label& l, const juce::String& t) {
        l.setText(t, juce::dontSendNotification);
        l.setColour(juce::Label::textColourId, kTextMuted);
        l.setFont(juce::Font(juce::FontOptions(11.5f)));
        addAndMakeVisible(l);
    };
    initLbl(lblMode_, "Mode");
    initLbl(lblKey_, "Key");
    initLbl(lblScale_, "Scale");
    initLbl(lblChord_, "Chord");
    initLbl(lblBend_, "Pitch Bend / Range");
    initLbl(lblCc_, "Expression CC");
    initLbl(lblInputCh_, "Input Ch");

    // Sliders
    setupSlider(slInputGain_, lblInputGain_, "Input Gain", " dB");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "inputGainDb", slInputGain_));

    setupSlider(slGate_, lblGate_, "Noise Gate", " dB");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "gateDb", slGate_));

    setupSlider(slConf_, lblConf_, "Confidence", "");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "confidence", slConf_));

    setupSlider(slDebounce_, lblDebounce_, "Stability", " ms");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "debounceMs", slDebounce_));

    setupSlider(slDrumSens_, lblDrumSens_, "Drum Sens", "");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "drumSens", slDrumSens_));

    setupSlider(slOctave_, lblOctave_, "Octave", "");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "octave", slOctave_));

    setupSlider(slMelCh_, lblMelCh_, "Melody Ch", "");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "midiChannel", slMelCh_));

    setupSlider(slDrumCh_, lblDrumCh_, "Drum Ch", "");
    sliderAtts_.push_back(std::make_unique<SliderAtt>(processor_.apvts, "drumChannel", slDrumCh_));

    startTimerHz(30);
}

void DublerAudioProcessorEditor::setupCombo(juce::ComboBox& box, const juce::String& paramId,
                                            const juce::StringArray& items) {
    box.addItemList(items, 1);
    box.setColour(juce::ComboBox::backgroundColourId, kBgInput);
    box.setColour(juce::ComboBox::textColourId, kTextMain);
    box.setColour(juce::ComboBox::outlineColourId, kBorder);
    addAndMakeVisible(box);
    comboAtts_.push_back(std::make_unique<ComboAtt>(processor_.apvts, paramId, box));
}

void DublerAudioProcessorEditor::setupSlider(juce::Slider& slider, juce::Label& label,
                                             const juce::String& text, const juce::String& suffix) {
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 20);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::trackColourId, kCyan);
    slider.setColour(juce::Slider::thumbColourId, kTextMain);
    slider.setColour(juce::Slider::backgroundColourId, kBgInput);
    slider.setColour(juce::Slider::textBoxTextColourId, kTextMain);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, kBgInput);
    slider.setColour(juce::Slider::textBoxOutlineColourId, kBorder);
    addAndMakeVisible(slider);

    label.setText(text, juce::dontSendNotification);
    label.setColour(juce::Label::textColourId, kTextMuted);
    label.setFont(juce::Font(juce::FontOptions(11.5f)));
    addAndMakeVisible(label);
}

void DublerAudioProcessorEditor::resized() {
    auto b = getLocalBounds().reduced(12);
    // Header
    auto header = b.removeFromTop(42);
    btnPanic_.setBounds(header.removeFromRight(66).reduced(2, 6));
    btnTest_.setBounds(header.removeFromRight(72).reduced(2, 6));
    btnMicHelp_.setBounds(header.removeFromRight(84).reduced(2, 6));
    btnMonitor_.setBounds(header.removeFromRight(104).reduced(2, 8));

    b.removeFromTop(10);
    // Visual row (Note Card + Scope)
    b.removeFromTop(148);
    b.removeFromTop(8);
    // Piano row
    b.removeFromTop(58);
    b.removeFromTop(8);
    // Drum pads row
    auto drumRow = b.removeFromTop(50);
    auto padsArea = drumRow.removeFromLeft(410);
    int pw = (padsArea.getWidth() - 16) / 3;
    for (int i = 0; i < 3; ++i) {
        padRects_[i] = juce::Rectangle<int>(padsArea.getX() + i * (pw + 8), padsArea.getY(), pw, padsArea.getHeight());
    }
    auto drumRight = drumRow.reduced(12, 4);
    auto inChArea = drumRight.removeFromLeft(110);
    lblInputCh_.setBounds(inChArea.removeFromTop(15));
    cbInputCh_.setBounds(inChArea);
    drumRight.removeFromLeft(10);
    lblDrumSens_.setBounds(drumRight.removeFromTop(15));
    slDrumSens_.setBounds(drumRight);

    b.removeFromTop(10);
    // Controls grid (3 columns)
    auto ctrl = b;
    ctrl.removeFromBottom(28); // footer + mic diagnostic
    int cw = (ctrl.getWidth() - 16) / 3;

    auto col1 = ctrl.removeFromLeft(cw).reduced(10, 8);
    ctrl.removeFromLeft(8);
    auto col2 = ctrl.removeFromLeft(cw).reduced(10, 8);
    ctrl.removeFromLeft(8);
    auto col3 = ctrl.reduced(10, 8);

    // Col 1: Mode, Key/Scale, Chord
    lblMode_.setBounds(col1.removeFromTop(15));
    cbMode_.setBounds(col1.removeFromTop(24));
    col1.removeFromTop(8);
    auto keyRow = col1.removeFromTop(40);
    auto keyL = keyRow.removeFromLeft(74);
    lblKey_.setBounds(keyL.removeFromTop(15));
    cbKey_.setBounds(keyL);
    keyRow.removeFromLeft(6);
    lblScale_.setBounds(keyRow.removeFromTop(15));
    cbScale_.setBounds(keyRow);
    col1.removeFromTop(8);
    lblChord_.setBounds(col1.removeFromTop(15));
    cbChord_.setBounds(col1.removeFromTop(24));

    // Col 2: Bend, CC, Legato, Oct
    lblBend_.setBounds(col2.removeFromTop(15));
    auto br = col2.removeFromTop(24);
    cbBendMode_.setBounds(br.removeFromLeft(br.getWidth() / 2 - 3));
    br.removeFromLeft(6);
    cbBendRange_.setBounds(br);
    col2.removeFromTop(8);
    lblCc_.setBounds(col2.removeFromTop(15));
    cbCcMode_.setBounds(col2.removeFromTop(24));
    col2.removeFromTop(10);
    btnLegato_.setBounds(col2.removeFromTop(22));
    col2.removeFromTop(8);
    auto octRow = col2.removeFromTop(24);
    lblOctave_.setBounds(octRow.removeFromLeft(56));
    slOctave_.setBounds(octRow);

    // Col 3: Input Gain, Gate, Confidence, Stability, Channels
    lblInputGain_.setBounds(col3.removeFromTop(15));
    slInputGain_.setBounds(col3.removeFromTop(21));
    col3.removeFromTop(4);
    lblGate_.setBounds(col3.removeFromTop(15));
    slGate_.setBounds(col3.removeFromTop(21));
    col3.removeFromTop(4);
    lblConf_.setBounds(col3.removeFromTop(15));
    slConf_.setBounds(col3.removeFromTop(21));
    col3.removeFromTop(4);
    lblDebounce_.setBounds(col3.removeFromTop(15));
    slDebounce_.setBounds(col3.removeFromTop(21));
    col3.removeFromTop(8);
    auto chRow = col3.removeFromTop(22);
    lblMelCh_.setBounds(chRow.removeFromLeft(56));
    slMelCh_.setBounds(chRow.removeFromLeft(chRow.getWidth() / 2 - 4));
    chRow.removeFromLeft(6);
    lblDrumCh_.setBounds(chRow.removeFromLeft(52));
    slDrumCh_.setBounds(chRow);
}

void DublerAudioProcessorEditor::mouseDown(const juce::MouseEvent& e) {
    auto pt = e.getPosition();
    for (int i = 0; i < 3; ++i) {
        if (padRects_[i].contains(pt)) {
            processor_.triggerManualDrum(i + 1);
            padFlash_[i] = 6;
            repaint();
            return;
        }
    }
}

void DublerAudioProcessorEditor::timerCallback() {
    telem_ = processor_.getTelemetry();
    if (telem_.leftDb <= -88.0f && telem_.rightDb <= -88.0f) {
        if (silentTicks_ < 300) ++silentTicks_;
    } else {
        silentTicks_ = 0;
    }
    history_.emplace_back(telem_.midiFloat, telem_.activeNote);
    while (history_.size() > 140) history_.pop_front();

    if (telem_.drumSeq != lastDrumSeq_) {
        lastDrumSeq_ = telem_.drumSeq;
        if (telem_.lastDrumKind >= 1 && telem_.lastDrumKind <= 3) {
            padFlash_[telem_.lastDrumKind - 1] = 6;
        }
    }
    for (int& f : padFlash_) if (f > 0) --f;
    repaint();
}

void DublerAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(kBgDark);

    auto b = getLocalBounds().reduced(12);
    // Header card
    auto header = b.removeFromTop(42);
    g.setColour(kBgCard);
    g.fillRoundedRectangle(header.toFloat(), 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(header.toFloat(), 6.0f, 1.0f);
    g.setColour(kCyan);
    g.setFont(juce::Font(juce::FontOptions(18.0f, juce::Font::bold)));
    g.drawText("DUBLERPY VST3", header.getX() + 14, header.getY(), 170, header.getHeight(), juce::Justification::centredLeft);
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawText("Direct Audio -> MIDI Out (FL Studio Mixer)", header.getX() + 162, header.getY(), 290, header.getHeight(), juce::Justification::centredLeft);

    b.removeFromTop(10);
    auto visRow = b.removeFromTop(148);
    auto noteArea = visRow.removeFromLeft(230);
    visRow.removeFromLeft(10);
    drawNoteCard(g, noteArea);
    drawScopeAndLevel(g, visRow);

    b.removeFromTop(8);
    drawPiano(g, b.removeFromTop(58));

    b.removeFromTop(8);
    drawDrumPads(g, b.removeFromTop(50));

    b.removeFromTop(10);
    auto footer = b.removeFromBottom(28);
    auto ctrl = b;
    int cw = (ctrl.getWidth() - 16) / 3;
    for (int i = 0; i < 3; ++i) {
        auto card = juce::Rectangle<int>(ctrl.getX() + i * (cw + 8), ctrl.getY(), cw, ctrl.getHeight());
        g.setColour(kBgCard);
        g.fillRoundedRectangle(card.toFloat(), 6.0f);
        g.setColour(kBorder);
        g.drawRoundedRectangle(card.toFloat(), 6.0f, 1.0f);
    }

    bool noSignal = (silentTicks_ >= 35);
    juce::String diag = "IN: " + juce::String(telem_.inputChannels) + "ch " +
                        juce::String(telem_.sampleRate / 1000) + "kHz  |  L:" +
                        juce::String(telem_.leftDb, 0) + " R:" + juce::String(telem_.rightDb, 0) + " dB";
    if (noSignal) {
        g.setColour(kAmber);
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText("NO MIC SIGNAL -> FL Audio=ASIO + Mixer Input=Mic (Click 'Mic Help ?')",
                   footer.removeFromLeft(footer.getWidth() - 250), juce::Justification::centredLeft);
    } else {
        g.setColour(kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.drawText("FL: Wrapper Settings -> MIDI Out Port = 1 -> Synth/FPC MIDI In Port = 1",
                   footer.removeFromLeft(footer.getWidth() - 250), juce::Justification::centredLeft);
    }
    g.setColour(noSignal ? kAmber : kCyan);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText(diag, footer, juce::Justification::centredRight);
}

void DublerAudioProcessorEditor::drawNoteCard(juce::Graphics& g, juce::Rectangle<int> area) {
    g.setColour(kBgCard);
    g.fillRoundedRectangle(area.toFloat(), 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(area.toFloat(), 6.0f, 1.0f);

    bool voiced = telem_.activeNote >= 0;
    bool noSig = silentTicks_ >= 35;
    g.setColour(voiced ? kGreen : (telem_.gateOpen ? kAmber : (noSig ? kAmber : kTextMuted)));
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(voiced ? "● VOICED" : (telem_.gateOpen ? "● LISTENING" : (noSig ? "● NO INPUT" : "● IDLE")),
               area.getX() + 12, area.getY() + 8, 140, 16, juce::Justification::left);

    g.setColour(voiced ? kGreen : kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(48.0f, juce::Font::bold)));
    g.drawText(voiced ? dubler::midiToName(telem_.activeNote) : "--",
               area.getX(), area.getY() + 26, area.getWidth(), 56, juce::Justification::centred);

    juce::String freqTxt = juce::String(telem_.freqHz, 1) + " Hz  |  Conf " +
                           juce::String(static_cast<int>(telem_.confidence * 100.0f)) + "%";
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawText(freqTxt, area.getX(), area.getY() + 86, area.getWidth(), 18, juce::Justification::centred);

    juce::String bendTxt = "Bend " + juce::String(telem_.pitchBend) + "  |  CC " + juce::String(telem_.ccValue);
    g.setColour(kCyan);
    g.drawText(bendTxt, area.getX(), area.getY() + 104, area.getWidth(), 16, juce::Justification::centred);

    // Cents bar
    auto bar = juce::Rectangle<int>(area.getX() + 16, area.getBottom() - 22, area.getWidth() - 32, 12);
    g.setColour(kBgInput);
    g.fillRoundedRectangle(bar.toFloat(), 3.0f);
    int mid = bar.getCentreX();
    g.setColour(kBorder);
    g.fillRect(mid - 1, bar.getY(), 2, bar.getHeight());
    if (voiced) {
        float cl = std::clamp(telem_.centsOffset, -50.0f, 50.0f);
        int x = mid + static_cast<int>((cl / 50.0f) * (bar.getWidth() * 0.5f - 4.0f));
        g.setColour(std::abs(cl) <= 12.0f ? kGreen : (std::abs(cl) <= 30.0f ? kAmber : kRed));
        g.fillRect(std::min(mid, x), bar.getY() + 2, std::max(2, std::abs(x - mid)), bar.getHeight() - 4);
    }
}

void DublerAudioProcessorEditor::drawScopeAndLevel(juce::Graphics& g, juce::Rectangle<int> area) {
    g.setColour(kBgCard);
    g.fillRoundedRectangle(area.toFloat(), 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(area.toFloat(), 6.0f, 1.0f);

    auto inner = area.reduced(10, 8);
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("LIVE PITCH & QUANTIZED MIDI TRACE", inner.removeFromTop(16), juce::Justification::left);

    auto lvlRow = inner.removeFromBottom(20);
    inner.removeFromBottom(6);

    // Scope box
    g.setColour(juce::Colour(0xff0b0e14));
    g.fillRect(inner);
    g.setColour(kBorder);
    g.drawRect(inner);

    constexpr double lo = 36.0, hi = 84.0;
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    for (int refM : {48, 60, 72}) {
        float y = static_cast<float>(inner.getBottom() - ((refM - lo) / (hi - lo)) * inner.getHeight());
        g.setColour(juce::Colour(0xff1e2430));
        g.drawHorizontalLine(static_cast<int>(y), static_cast<float>(inner.getX()), static_cast<float>(inner.getRight()));
        g.setColour(kTextMuted);
        g.drawText(dubler::midiToName(refM), inner.getX() + 4, static_cast<int>(y) - 12, 28, 12, juce::Justification::left);
    }

    if (history_.size() >= 2) {
        float step = static_cast<float>(inner.getWidth()) / 140.0f;
        juce::Path qPath, rPath;
        bool qStarted = false, rStarted = false;
        for (size_t i = 0; i < history_.size(); ++i) {
            float x = inner.getX() + i * step;
            int qm = history_[i].second;
            double rm = history_[i].first;
            if (qm >= 0) {
                float yq = std::clamp(static_cast<float>(inner.getBottom() - ((qm - lo) / (hi - lo)) * inner.getHeight()),
                                      static_cast<float>(inner.getY()), static_cast<float>(inner.getBottom()));
                if (!qStarted) { qPath.startNewSubPath(x, yq); qStarted = true; }
                else qPath.lineTo(x, yq);
            } else qStarted = false;
            if (rm >= 0.0) {
                float yr = std::clamp(static_cast<float>(inner.getBottom() - ((rm - lo) / (hi - lo)) * inner.getHeight()),
                                      static_cast<float>(inner.getY()), static_cast<float>(inner.getBottom()));
                if (!rStarted) { rPath.startNewSubPath(x, yr); rStarted = true; }
                else rPath.lineTo(x, yr);
            } else rStarted = false;
        }
        g.setColour(kGreen);
        g.strokePath(qPath, juce::PathStrokeType(2.8f));
        g.setColour(kCyan);
        g.strokePath(rPath, juce::PathStrokeType(1.4f));
    }

    // Level meter with gate line
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText("LEVEL", lvlRow.removeFromLeft(44), juce::Justification::centredLeft);
    auto dbTxt = lvlRow.removeFromRight(58);
    g.drawText(juce::String(telem_.rmsDb, 1) + " dB", dbTxt, juce::Justification::centredRight);

    g.setColour(juce::Colour(0xff0b0e14));
    g.fillRect(lvlRow);
    float norm = std::clamp((telem_.rmsDb + 70.0f) / 70.0f, 0.0f, 1.0f);
    g.setColour(telem_.rmsDb > -3.0f ? kRed : (telem_.gateOpen ? kGreen : kTextMuted));
    g.fillRect(lvlRow.getX(), lvlRow.getY(), static_cast<int>(norm * lvlRow.getWidth()), lvlRow.getHeight());
    float gateDb = processor_.apvts.getRawParameterValue("gateDb")->load();
    float gNorm = std::clamp((gateDb + 70.0f) / 70.0f, 0.0f, 1.0f);
    int gx = lvlRow.getX() + static_cast<int>(gNorm * lvlRow.getWidth());
    g.setColour(kAmber);
    g.fillRect(gx - 1, lvlRow.getY(), 2, lvlRow.getHeight());
}

void DublerAudioProcessorEditor::drawPiano(juce::Graphics& g, juce::Rectangle<int> area) {
    g.setColour(kBgCard);
    g.fillRoundedRectangle(area.toFloat(), 6.0f);
    auto inner = area.reduced(8, 6);

    auto p = processor_.readCurrentParams();
    auto allowed = dubler::allowedPitchClasses(p.keyRoot, p.scaleIndex);
    auto isActive = [this](int n) {
        if (n >= 0 && n < 64) return (telem_.chordMaskLow & (1ULL << n)) != 0;
        if (n >= 64 && n < 128) return (telem_.chordMaskHigh & (1ULL << (n - 64))) != 0;
        return false;
    };

    std::vector<int> whites;
    for (int n = 36; n <= 84; ++n) if (!isBlackPc(n % 12)) whites.push_back(n);
    float kw = static_cast<float>(inner.getWidth()) / static_cast<float>(whites.size());
    std::array<float, 128> whiteX{};

    for (size_t i = 0; i < whites.size(); ++i) {
        int n = whites[i];
        float x = inner.getX() + i * kw;
        whiteX[n] = x;
        g.setColour(isActive(n) ? kGreen : (allowed[n % 12] ? juce::Colour(0xffe2e8f0) : juce::Colour(0xff64748b)));
        g.fillRect(x, static_cast<float>(inner.getY()), kw - 1.0f, static_cast<float>(inner.getHeight()));
    }
    float bw = kw * 0.62f;
    float bh = inner.getHeight() * 0.58f;
    for (int n = 36; n <= 84; ++n) {
        if (isBlackPc(n % 12)) {
            float x = whiteX[n - 1] + kw - bw * 0.5f;
            g.setColour(isActive(n) ? kCyan : (allowed[n % 12] ? juce::Colour(0xff1e293b) : juce::Colour(0xff0f172a)));
            g.fillRect(x, static_cast<float>(inner.getY()), bw, bh);
        }
    }
}

void DublerAudioProcessorEditor::drawDrumPads(juce::Graphics& g, juce::Rectangle<int>) {
    static const char* kTitles[3] = {"KICK  (#36)", "SNARE  (#38)", "HI-HAT  (#42)"};
    static const char* kHints[3]  = {"B / P / D", "PF / K / CH", "TS / T / S"};
    const juce::Colour kColors[3] = {kRed, kAmber, kCyan};

    for (int i = 0; i < 3; ++i) {
        auto r = padRects_[i];
        bool lit = padFlash_[i] > 0;
        g.setColour(lit ? kColors[i] : kBgCard);
        g.fillRoundedRectangle(r.toFloat(), 6.0f);
        g.setColour(lit ? kColors[i] : kBorder);
        g.drawRoundedRectangle(r.toFloat(), 6.0f, 1.0f);

        g.setColour(lit ? juce::Colour(0xff0b0e14) : kTextMain);
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(kTitles[i], r.getX(), r.getY() + 8, r.getWidth(), 18, juce::Justification::centred);

        g.setColour(lit ? juce::Colour(0xff0b0e14) : kTextMuted);
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(kHints[i], r.getX(), r.getY() + 26, r.getWidth(), 16, juce::Justification::centred);
    }
}
