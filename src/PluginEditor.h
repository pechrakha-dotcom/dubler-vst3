#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <deque>
#include <utility>
#include <vector>

#include "PluginProcessor.h"

class DublerVoxLookAndFeel : public juce::LookAndFeel_V4 {
public:
    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class DublerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   public juce::DragAndDropContainer,
                                   private juce::Timer {
public:
    explicit DublerAudioProcessorEditor(DublerAudioProcessor&);
    ~DublerAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    struct NoteBar {
        int midiNote = -1;
        float xNorm = 1.0f; // 0 (left) .. 1 (right)
        float wNorm = 0.0f;
        bool active = false;
        int drumKind = 0;   // 0=melody, 1=KICK, 2=SNARE, 3=HIHAT
    };

    void timerCallback() override;
    void updateViewVisibility();
    void showSetupGuide();
    void handleSavePreset();
    void handleLoadPreset();
    void handleSaveOrDragMidi();
    void syncSensitivitySliderFromConfidence();
    void refreshDirectMidiPorts();
    juce::Colour bgColour() const;
    juce::Colour cardColour() const;
    juce::Colour borderColour() const;

    void drawMainView(juce::Graphics&);
    void drawSettingsView(juce::Graphics&);
    void drawNoteWheel(juce::Graphics&, juce::Rectangle<int> area);
    void drawLevelBar(juce::Graphics&, juce::Rectangle<int> area);
    void drawPianoRollStrip(juce::Graphics&, juce::Rectangle<int> area);
    void drawMiniDrumPads(juce::Graphics&);
    void drawRowBox(juce::Graphics&, juce::Rectangle<int> row, const juce::String& label);
    void drawSettingsCard(juce::Graphics&, juce::Rectangle<int> card, const juce::String& title);

    void setupFlatCombo(juce::ComboBox& box, const juce::String& paramId, const juce::StringArray& items);
    void setupMinimalSlider(juce::Slider& slider);

    DublerAudioProcessor& processor_;
    DublerVoxLookAndFeel lnf_;
    DublerAudioProcessor::UiTelemetry telem_;

    bool showSettings_ = false;
    bool midnightTheme_ = false;
    bool dragMidiLaunched_ = false;
    bool draggingMidi_ = false;
    int silentTicks_ = 0;
    int calibMsgTicks_ = 0;
    int drumCenterTicks_ = 0;
    int lastDrumCenterKind_ = 0;
    uint32_t lastDrumSeq_ = 0;
    std::array<int, 3> padFlash_{{0, 0, 0}};
    std::array<juce::Rectangle<int>, 3> miniPadRects_;
    std::array<juce::Point<float>, 12> wheelNodeCenters_;
    float wheelNodeRadius_ = 22.0f;

    std::vector<NoteBar> noteBars_;
    int lastBarNote_ = -1;

    // ── Header Controls ──────────────────────────────────────────────────────
    juce::ComboBox cbPreset_;
    juce::TextButton btnUndo_{"Undo"};
    juce::TextButton btnBypass_{"Bypass"};
    juce::TextButton btnPanic_{"Panic"};
    juce::TextButton btnSettings_{"Settings"};
    juce::TextButton btnLive_{"LIVE"};

    // ── Left INPUT Column ────────────────────────────────────────────────────
    juce::ComboBox cbInputCh_;
    juce::Slider slInputGain_, slGate_, slSens_, slSmooth_;
    juce::ComboBox cbMode_;
    juce::Rectangle<int> levelBarRect_;

    // ── Right MELODY / MIDI Column ───────────────────────────────────────────
    juce::ComboBox cbKey_, cbScale_, cbOctave_, cbBendMode_, cbVelocity_, cbChord_, cbMidiCh_;

    // ── Bottom REC / Drag MIDI Bar ───────────────────────────────────────────
    juce::TextButton btnRecMidi_{"REC MIDI"};
    juce::TextButton btnDragMidi_{"Drag MIDI"};
    juce::Rectangle<int> pianoRollRect_;

    // ── Settings View Controls ───────────────────────────────────────────────
    juce::TextButton btnCloseSettings_{"Close"};
    juce::ComboBox cbSetChannel_, cbSetBendRange_, cbSetCc_, cbSetVocalRange_, cbSetTheme_, cbSetMode_, cbSetDrumCh_, cbSetPreset_;
    juce::Slider slSetGain_, slSetConf_, slSetMinLen_, slSetDrumSens_;
    juce::ToggleButton btnSetMonitor_{"On"}, btnSetLegato_{"On"};
    juce::TextButton btnCalibrate_{"Start"};
    juce::TextButton btnPresetSave_{"Save"}, btnPresetLoad_{"Load"}, btnPresetReset_{"Reset"};
    juce::TextButton btnSetupGuide_{"Setup guide ->"};
    juce::TextButton btnTestC4_{"Test C4"};
    juce::ComboBox cbSetLoopMidi_;
    juce::TextButton btnRefreshMidi_{"↻"};

    // Layout rects for paint()
    juce::Rectangle<int> leftColRect_, centerColRect_, rightColRect_, footerRect_;
    std::array<juce::Rectangle<int>, 7> rightRows_;
    std::array<juce::Rectangle<int>, 6> settingsCards_;

    // Cached APVTS attachments
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::vector<std::unique_ptr<ComboAtt>> comboAtts_;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts_;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts_;
    std::unique_ptr<juce::FileChooser> fileChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DublerAudioProcessorEditor)
};
