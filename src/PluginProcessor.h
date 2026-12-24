#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

#include "dsp/DspCore.h"

class DublerAudioProcessor : public juce::AudioProcessor {
public:
    DublerAudioProcessor();
    ~DublerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Thread-safe GUI actions
    void requestPanic() { panicRequested_.store(true, std::memory_order_relaxed); }
    void requestTestC4() { testNoteRequested_.store(true, std::memory_order_relaxed); }
    void triggerManualDrum(int kind) { manualDrumRequest_.store(kind, std::memory_order_relaxed); } // 1=K, 2=S, 3=H

    // Lock-free telemetry for UI timer
    struct UiTelemetry {
        double freqHz = 0.0;
        double midiFloat = -1.0;
        int activeNote = -1;
        uint64_t chordMaskLow = 0;  // notes 0..63
        uint64_t chordMaskHigh = 0; // notes 64..127
        float centsOffset = 0.0f;
        float confidence = 0.0f;
        float rmsDb = -96.0f;
        float leftDb = -96.0f;
        float rightDb = -96.0f;
        int inputChannels = 0;
        int sampleRate = 44100;
        int pitchBend = 0;
        int ccValue = 0;
        bool gateOpen = false;
        int lastDrumKind = 0;
        uint32_t drumSeq = 0;
    };

    UiTelemetry getTelemetry() const;
    dubler::EngineParams readCurrentParams() const;

    static constexpr int kWindowSize = 2048;

private:
    void pushMidiEvent(const dubler::MidiEvent& ev, juce::MidiBuffer& midiOut, int samplePos);

    dubler::BiquadHighPass hpf_;
    dubler::YinPitchDetector yin_;
    dubler::NoteTracker tracker_;
    dubler::BeatboxDetector beatbox_;

    std::vector<float> ring_;
    std::vector<float> monoBlock_;
    std::vector<dubler::MidiEvent> scratchEvents_;
    double currentSampleRate_ = 44100.0;

    // One-shot pulse states for UI Test C4 / Manual Drum clicks
    int testNoteSamplesLeft_ = 0;
    int testNoteChannel_ = 0;
    int manualDrumSamplesLeft_ = 0;
    int manualDrumNote_ = 36;
    int manualDrumCh_ = 9;

    // Atomic requests
    std::atomic<bool> panicRequested_{false};
    std::atomic<bool> testNoteRequested_{false};
    std::atomic<int> manualDrumRequest_{0};

    // Atomic telemetry
    std::atomic<double> tFreqHz_{0.0};
    std::atomic<double> tMidiFloat_{-1.0};
    std::atomic<int> tActiveNote_{-1};
    std::atomic<uint64_t> tChordLow_{0};
    std::atomic<uint64_t> tChordHigh_{0};
    std::atomic<float> tCents_{0.0f};
    std::atomic<float> tConf_{0.0f};
    std::atomic<float> tRmsDb_{-96.0f};
    std::atomic<float> tLeftDb_{-96.0f};
    std::atomic<float> tRightDb_{-96.0f};
    std::atomic<int> tInChannels_{0};
    std::atomic<int> tSampleRate_{44100};
    std::atomic<int> tBend_{0};
    std::atomic<int> tCc_{0};
    std::atomic<bool> tGateOpen_{false};
    std::atomic<int> tLastDrumKind_{0};
    std::atomic<uint32_t> tDrumSeq_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DublerAudioProcessor)
};
