#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <deque>
#include <utility>

#include "PluginProcessor.h"

class DublerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit DublerAudioProcessorEditor(DublerAudioProcessor&);
    ~DublerAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    void drawNoteCard(juce::Graphics&, juce::Rectangle<int> area);
    void drawScopeAndLevel(juce::Graphics&, juce::Rectangle<int> area);
    void drawPiano(juce::Graphics&, juce::Rectangle<int> area);
    void drawDrumPads(juce::Graphics&, juce::Rectangle<int> area);
    void setupCombo(juce::ComboBox& box, const juce::String& paramId, const juce::StringArray& items);
    void setupSlider(juce::Slider& slider, juce::Label& label, const juce::String& text, const juce::String& suffix);

    DublerAudioProcessor& processor_;
    DublerAudioProcessor::UiTelemetry telem_;
    std::deque<std::pair<double, int>> history_;
    uint32_t lastDrumSeq_ = 0;
    std::array<int, 3> padFlash_{{0, 0, 0}}; // KICK, SNARE, HIHAT
    std::array<juce::Rectangle<int>, 3> padRects_;
    int silentTicks_ = 0;

    // Buttons
    juce::TextButton btnMicHelp_{"Mic Help ?"};
    juce::TextButton btnTest_{"Test C4"};
    juce::TextButton btnPanic_{"PANIC"};
    juce::ToggleButton btnMonitor_{"Dry Monitor"};
    juce::ToggleButton btnLegato_{"Legato"};

    // Choices
    juce::ComboBox cbMode_, cbKey_, cbScale_, cbChord_, cbBendMode_, cbBendRange_, cbCcMode_, cbInputCh_;
    juce::Label lblMode_, lblKey_, lblScale_, lblChord_, lblBend_, lblCc_, lblInputCh_;

    // Sliders
    juce::Slider slGate_, slInputGain_, slConf_, slDebounce_, slDrumSens_, slOctave_, slMelCh_, slDrumCh_;
    juce::Label lblGate_, lblInputGain_, lblConf_, lblDebounce_, lblDrumSens_, lblOctave_, lblMelCh_, lblDrumCh_;

    // APVTS attachments
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::vector<std::unique_ptr<ComboAtt>> comboAtts_;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts_;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DublerAudioProcessorEditor)
};
