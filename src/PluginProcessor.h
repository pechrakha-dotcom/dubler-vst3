#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

#include "DirectMidiSender.h"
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

    int getNumPrograms() override { return 5; }
    int getCurrentProgram() override { return currentPresetIndex_; }
    void setCurrentProgram(int index) override { applyPreset(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Presets
    void applyPreset(int index);
    void resetToDefaults();
    bool savePresetToFile(const juce::File& file);
    bool loadPresetFromFile(const juce::File& file);
    static juce::StringArray getPresetNames();

    // Direct MIDI Output (loopMIDI / DublerMIDI -> FL Studio red Record button!)
    juce::StringArray getDirectMidiPortNames() const { return directMidi_.getAvailablePortNames(); }
    bool selectDirectMidiPort(int index); // -1 = Off (VST Host Wrapper only)
    bool autoConnectLoopMidi();
    bool isDirectMidiOpen() const { return directMidi_.isOpen(); }
    juce::String getActiveDirectMidiPortName() const { return directMidi_.getActivePortName(); }
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

    // Thread-safe GUI actions
    void requestPanic() { panicRequested_.store(true, std::memory_order_relaxed); }
    void requestTestC4() { testNoteRequested_.store(true, std::memory_order_relaxed); }
    void triggerManualDrum(int kind) { manualDrumRequest_.store(kind, std::memory_order_relaxed); }

    void setLiveEnabled(bool live) { liveEnabled_.store(live, std::memory_order_relaxed); if (!live) requestPanic(); }
    bool isLiveEnabled() const { return liveEnabled_.load(std::memory_order_relaxed); }
    void setBypassed(bool b) { bypassed_.store(b, std::memory_order_relaxed); if (b) requestPanic(); }
    bool isBypassed() const { return bypassed_.load(std::memory_order_relaxed); }

    // Noise floor auto-calibration
    void startNoiseCalibration();
    bool isCalibrating() const { return calibrating_.load(std::memory_order_relaxed); }
    float getLastCalibratedGateDb() const { return lastCalibGateDb_.load(std::memory_order_relaxed); }
    bool consumeCalibrationFinished() { return calibFinished_.exchange(false, std::memory_order_relaxed); }

    // Live MIDI Recorder -> .mid export for FL Studio Drag & Drop
    void setRecording(bool rec);
    bool isRecording() const { return recording_.load(std::memory_order_relaxed); }
    int getRecordedNoteCount() const { return recordedNotes_.load(std::memory_order_relaxed); }
    double getRecordedDurationSec() const;
    juce::File exportRecordedMidiToTemp();
    bool exportRecordedMidiToFile(const juce::File& target);

    // Lock-free telemetry for UI timer
    struct UiTelemetry {
        double freqHz = 0.0;
        double midiFloat = -1.0;
        int activeNote = -1;
        uint64_t chordMaskLow = 0;
        uint64_t chordMaskHigh = 0;
        float centsOffset = 0.0f;
        float confidence = 0.0f;
        float rmsDb = -96.0f;
        float leftDb = -96.0f;
        float rightDb = -96.0f;
        int inputChannels = 0;
        int sampleRate = 44100;
        int latencyMs = 12;
        int pitchBend = 0;
        int ccValue = 0;
        bool gateOpen = false;
        bool clipping = false;
        int lastDrumKind = 0;
        uint32_t drumSeq = 0;
    };

    UiTelemetry getTelemetry() const;
    dubler::EngineParams readCurrentParams() const;

    static constexpr int kWindowSize = 2048;

private:
    struct RecordedEvent {
        int64_t sampleOffset = 0;
        dubler::MidiEvent ev;
    };

    void pushMidiEvent(const dubler::MidiEvent& ev, juce::MidiBuffer& midiOut, int samplePos);
    void emitMidiEvent(const dubler::MidiEvent& ev, juce::MidiBuffer& midiOut, int samplePos);
    void applyVocalRangeParam(int rangeIndex);
    void setParamNormalized(const juce::String& id, float plainValue);
    void recordMidiEvent(const dubler::MidiEvent& ev);
    void writeMidiFile(juce::MidiFile& outFile) const;

    DirectMidiSender directMidi_;
    juce::String savedMidiPortName_;
    dubler::BiquadHighPass hpf_;
    dubler::YinPitchDetector yin_;
    dubler::NoteTracker tracker_;
    dubler::BeatboxDetector beatbox_;

    std::vector<float> ring_;
    std::vector<float> monoBlock_;
    std::vector<dubler::MidiEvent> scratchEvents_;
    double currentSampleRate_ = 44100.0;
    int lastBlockSize_ = 512;
    int currentPresetIndex_ = 0;
    int lastVocalRange_ = 0;
    int lastEngineMode_ = 0;

    // One-shot pulse states
    int testNoteSamplesLeft_ = 0;
    int testNoteChannel_ = 0;
    int manualDrumSamplesLeft_ = 0;
    int manualDrumNote_ = 36;
    int manualDrumCh_ = 9;

    // Noise calibration state
    std::atomic<bool> calibrating_{false};
    std::atomic<bool> calibFinished_{false};
    std::atomic<float> lastCalibGateDb_{-42.0f};
    int calibSamplesLeft_ = 0;
    float calibPeakDb_ = -96.0f;

    // Recorder state
    std::atomic<bool> recording_{false};
    std::atomic<int> recordedNotes_{0};
    int64_t recSampleCounter_ = 0;
    double hostBpm_ = 120.0;
    mutable std::mutex recMutex_;
    std::vector<RecordedEvent> recEvents_;

    // Atomic requests & modes
    std::atomic<bool> liveEnabled_{true};
    std::atomic<bool> bypassed_{false};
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
    std::atomic<int> tLatencyMs_{12};
    std::atomic<int> tBend_{0};
    std::atomic<int> tCc_{0};
    std::atomic<bool> tGateOpen_{false};
    std::atomic<bool> tClipping_{false};
    std::atomic<int> tLastDrumKind_{0};
    std::atomic<uint32_t> tDrumSeq_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DublerAudioProcessor)
};
