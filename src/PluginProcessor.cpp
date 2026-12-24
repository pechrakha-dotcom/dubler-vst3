#include "PluginProcessor.h"
#include "PluginEditor.h"

DublerAudioProcessor::DublerAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undoManager, "DublerVoxParams", createParameterLayout()) {
    ring_.assign(kWindowSize, 0.0f);
    monoBlock_.reserve(4096);
    scratchEvents_.reserve(64);
    recEvents_.reserve(2048);
    if (isStandalone()) {
        autoConnectLoopMidi();
    }
}

bool DublerAudioProcessor::selectDirectMidiPort(int index) {
    bool ok = directMidi_.openPortByIndex(index);
    savedMidiPortName_ = ok ? directMidi_.getActivePortName() : juce::String{};
    return ok;
}

bool DublerAudioProcessor::autoConnectLoopMidi() {
    bool ok = directMidi_.autoConnectPreferred();
    if (ok) savedMidiPortName_ = directMidi_.getActivePortName();
    return ok;
}

juce::StringArray DublerAudioProcessor::getPresetNames() {
    return {"Default Melody", "Lead Key Lock", "Chord Triad", "Beatbox (FPC)", "Wide Vibrato"};
}

const juce::String DublerAudioProcessor::getProgramName(int index) {
    auto names = getPresetNames();
    return juce::isPositiveAndBelow(index, names.size()) ? names[index] : names[0];
}

void DublerAudioProcessor::setParamNormalized(const juce::String& id, float plainValue) {
    if (auto* param = apvts.getParameter(id)) {
        param->setValueNotifyingHost(param->convertTo0to1(plainValue));
    }
}

void DublerAudioProcessor::applyPreset(int index) {
    auto names = getPresetNames();
    currentPresetIndex_ = std::clamp(index, 0, names.size() - 1);
    undoManager.beginNewTransaction("Preset: " + names[currentPresetIndex_]);

    switch (currentPresetIndex_) {
        case 0: // Default Melody
            setParamNormalized("mode", 0);
            setParamNormalized("keyRoot", 0);     // C
            setParamNormalized("scale", 7);       // Dorian (matches reference mockup!)
            setParamNormalized("chordMode", 0);   // Off
            setParamNormalized("bendMode", 1);    // Vibrato
            setParamNormalized("bendRange", 0);   // ±2
            setParamNormalized("velocityMode", 0);// Dynamic
            setParamNormalized("gateDb", -42.0f);
            setParamNormalized("confidence", 0.72f);
            setParamNormalized("debounceMs", 28.0f);
            break;
        case 1: // Lead Key Lock
            setParamNormalized("mode", 0);
            setParamNormalized("keyRoot", 0);
            setParamNormalized("scale", 2);       // Natural Minor
            setParamNormalized("chordMode", 0);
            setParamNormalized("bendMode", 0);    // Off (hard lock)
            setParamNormalized("velocityMode", 2);// Hard
            setParamNormalized("legato", 1.0f);
            setParamNormalized("debounceMs", 20.0f);
            break;
        case 2: // Chord Triad
            setParamNormalized("mode", 0);
            setParamNormalized("keyRoot", 0);
            setParamNormalized("scale", 1);       // Major
            setParamNormalized("chordMode", 2);   // Triad
            setParamNormalized("bendMode", 0);
            setParamNormalized("velocityMode", 3);// Fixed
            setParamNormalized("debounceMs", 36.0f);
            break;
        case 3: // Beatbox (FPC)
            setParamNormalized("mode", 1);        // Beatbox
            setParamNormalized("drumChannel", 10);
            setParamNormalized("drumSens", 0.72f);
            setParamNormalized("gateDb", -44.0f);
            break;
        case 4: // Wide Vibrato
            setParamNormalized("mode", 0);
            setParamNormalized("scale", 0);       // Chromatic
            setParamNormalized("chordMode", 0);
            setParamNormalized("bendMode", 2);    // Free bend
            setParamNormalized("bendRange", 1);   // ±12
            setParamNormalized("velocityMode", 0);
            setParamNormalized("ccMode", 1);      // Vol->CC11
            break;
    }
    requestPanic();
}

void DublerAudioProcessor::resetToDefaults() {
    applyPreset(0);
    setParamNormalized("inputGainDb", 6.0f);
    setParamNormalized("inputChannel", 0);
    setParamNormalized("octave", 0);
    setParamNormalized("midiChannel", 1);
    setParamNormalized("drumChannel", 10);
    setParamNormalized("monitorDry", 0.0f);
    setParamNormalized("legato", 0.0f);
    setParamNormalized("ccMode", 0);
    setParamNormalized("vocalRange", 0);
}

bool DublerAudioProcessor::savePresetToFile(const juce::File& file) {
    auto state = apvts.copyState();
    if (auto xml = state.createXml()) {
        return xml->writeTo(file);
    }
    return false;
}

bool DublerAudioProcessor::loadPresetFromFile(const juce::File& file) {
    if (auto xml = juce::parseXML(file)) {
        if (xml->hasTagName(apvts.state.getType())) {
            undoManager.beginNewTransaction("Load Preset");
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            return true;
        }
    }
    return false;
}

juce::AudioProcessorValueTreeState::ParameterLayout DublerAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray scaleNames;
    for (const auto& s : dubler::getScales()) scaleNames.add(s.name);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"mode", 1}, "Mode",
        juce::StringArray{"Melody", "Beatbox", "Both"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"keyRoot", 1}, "Key",
        juce::StringArray{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"scale", 1}, "Scale", scaleNames, 7)); // Dorian default

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chordMode", 1}, "Chords",
        juce::StringArray{"Off", "Power (5th)", "Triad", "Seventh"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"velocityMode", 1}, "Velocity",
        juce::StringArray{"Dynamic", "Soft", "Hard", "Fixed"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"vocalRange", 1}, "Vocal Range",
        juce::StringArray{"C2 - C#6", "C3 - G4", "E2 - E4", "C4 - C6"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"midiChannel", 1}, "Melody Ch", 1, 16, 1));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"drumChannel", 1}, "Drum Ch", 1, 16, 10));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"octave", 1}, "Octave", -3, 3, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"gateDb", 1}, "Noise Gate (dB)",
        juce::NormalisableRange<float>(-70.0f, -10.0f, 0.5f), -42.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"inputGainDb", 1}, "Input Gain (dB)",
        juce::NormalisableRange<float>(-12.0f, 24.0f, 0.5f), 6.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"inputChannel", 1}, "Input Channel",
        juce::StringArray{"Auto (L/R)", "Mono 1 (L)", "Mono 2 (R)", "Sum L+R"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"confidence", 1}, "Sensitivity",
        juce::NormalisableRange<float>(0.40f, 0.95f, 0.01f), 0.70f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"debounceMs", 1}, "Smoothing (ms)",
        juce::NormalisableRange<float>(0.0f, 90.0f, 1.0f), 25.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"bendMode", 1}, "Pitch Bend",
        juce::StringArray{"Off", "Vibrato", "Free"}, 1));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"bendRange", 1}, "Bend Range",
        juce::StringArray{"±2 st", "±12 st", "±24 st"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ccMode", 1}, "Expression CC",
        juce::StringArray{"Off", "Vol->CC11", "Vol->CC1", "Vowel->CC74"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"drumSens", 1}, "Drum Sens",
        juce::NormalisableRange<float>(0.10f, 1.00f, 0.01f), 0.65f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"legato", 1}, "Legato Overlap", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"monitorDry", 1}, "Monitor Dry Audio", false));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"theme", 1}, "Theme",
        juce::StringArray{"Dark", "Midnight"}, 0));

    return {params.begin(), params.end()};
}

void DublerAudioProcessor::applyVocalRangeParam(int rangeIndex) {
    if (rangeIndex == lastVocalRange_) return;
    lastVocalRange_ = rangeIndex;
    switch (rangeIndex) {
        case 1: yin_.setFreqRange(130.0, 415.0); break;  // C3 - G4
        case 2: yin_.setFreqRange(80.0,  340.0); break;  // E2 - E4
        case 3: yin_.setFreqRange(260.0, 1060.0); break; // C4 - C6
        default: yin_.setFreqRange(65.0, 1120.0); break; // C2 - C#6
    }
}

dubler::EngineParams DublerAudioProcessor::readCurrentParams() const {
    dubler::EngineParams p;
    p.sampleRate = currentSampleRate_;
    p.engineMode = static_cast<int>(apvts.getRawParameterValue("mode")->load());
    p.keyRoot = static_cast<int>(apvts.getRawParameterValue("keyRoot")->load());
    p.scaleIndex = static_cast<int>(apvts.getRawParameterValue("scale")->load());
    p.chordMode = static_cast<int>(apvts.getRawParameterValue("chordMode")->load());
    p.velocityMode = static_cast<int>(apvts.getRawParameterValue("velocityMode")->load());
    p.midiChannel = static_cast<int>(apvts.getRawParameterValue("midiChannel")->load()) - 1;
    p.drumChannel = static_cast<int>(apvts.getRawParameterValue("drumChannel")->load()) - 1;
    p.octaveShift = static_cast<int>(apvts.getRawParameterValue("octave")->load());
    p.gateDb = apvts.getRawParameterValue("gateDb")->load();
    p.minConfidence = apvts.getRawParameterValue("confidence")->load();
    p.debounceMs = apvts.getRawParameterValue("debounceMs")->load();
    p.bendMode = static_cast<int>(apvts.getRawParameterValue("bendMode")->load());
    int brIdx = static_cast<int>(apvts.getRawParameterValue("bendRange")->load());
    p.bendRange = (brIdx == 0) ? 2 : ((brIdx == 1) ? 12 : 24);
    p.ccMode = static_cast<int>(apvts.getRawParameterValue("ccMode")->load());
    p.drumSens = apvts.getRawParameterValue("drumSens")->load();
    p.legatoOverlap = apvts.getRawParameterValue("legato")->load() > 0.5f;
    return p;
}

void DublerAudioProcessor::startNoiseCalibration() {
    calibSamplesLeft_ = static_cast<int>(currentSampleRate_ * 1.4);
    calibPeakDb_ = -96.0f;
    calibrating_.store(true, std::memory_order_relaxed);
}

void DublerAudioProcessor::setRecording(bool rec) {
    std::lock_guard<std::mutex> lock(recMutex_);
    if (rec) {
        recEvents_.clear();
        recSampleCounter_ = 0;
        recordedNotes_.store(0, std::memory_order_relaxed);
        recording_.store(true, std::memory_order_relaxed);
    } else {
        recording_.store(false, std::memory_order_relaxed);
    }
}

double DublerAudioProcessor::getRecordedDurationSec() const {
    return (currentSampleRate_ > 0.0) ? (static_cast<double>(recSampleCounter_) / currentSampleRate_) : 0.0;
}

void DublerAudioProcessor::recordMidiEvent(const dubler::MidiEvent& ev) {
    if (!recording_.load(std::memory_order_relaxed)) return;
    std::lock_guard<std::mutex> lock(recMutex_);
    if (recEvents_.size() < 20000) {
        recEvents_.push_back({recSampleCounter_, ev});
        if (ev.kind == dubler::MidiEvent::Kind::NoteOn && ev.velocity > 0) {
            recordedNotes_.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

void DublerAudioProcessor::writeMidiFile(juce::MidiFile& outFile) const {
    constexpr int tpq = 480;
    outFile.setTicksPerQuarterNote(tpq);
    juce::MidiMessageSequence seq;
    double bpm = std::clamp(hostBpm_, 40.0, 260.0);
    int microsecPerQuarter = static_cast<int>(std::llround(60000000.0 / bpm));
    seq.addEvent(juce::MidiMessage::tempoMetaEvent(microsecPerQuarter), 0.0);

    std::vector<RecordedEvent> copy;
    {
        std::lock_guard<std::mutex> lock(recMutex_);
        copy = recEvents_;
    }

    std::array<bool, 16 * 128> openMap{};
    double lastTick = 0.0;
    for (const auto& item : copy) {
        double sec = static_cast<double>(item.sampleOffset) / std::max(8000.0, currentSampleRate_);
        double tick = sec * (bpm / 60.0) * tpq;
        lastTick = std::max(lastTick, tick);
        int ch = std::clamp(item.ev.channel + 1, 1, 16);
        int note = std::clamp(item.ev.note, 0, 127);

        if (item.ev.kind == dubler::MidiEvent::Kind::NoteOn && item.ev.velocity > 0) {
            seq.addEvent(juce::MidiMessage::noteOn(ch, note, static_cast<juce::uint8>(item.ev.velocity)), tick);
            openMap[static_cast<size_t>((ch - 1) * 128 + note)] = true;
        } else if (item.ev.kind == dubler::MidiEvent::Kind::NoteOff) {
            seq.addEvent(juce::MidiMessage::noteOff(ch, note), tick);
            openMap[static_cast<size_t>((ch - 1) * 128 + note)] = false;
        } else if (item.ev.kind == dubler::MidiEvent::Kind::PitchWheel) {
            seq.addEvent(juce::MidiMessage::pitchWheel(ch, std::clamp(item.ev.pitch + 8192, 0, 16383)), tick);
        } else if (item.ev.kind == dubler::MidiEvent::Kind::CC) {
            seq.addEvent(juce::MidiMessage::controllerEvent(ch, item.ev.control, item.ev.value), tick);
        }
    }

    // Close any still-held notes cleanly
    for (int ch = 0; ch < 16; ++ch) {
        for (int n = 0; n < 128; ++n) {
            if (openMap[static_cast<size_t>(ch * 128 + n)]) {
                seq.addEvent(juce::MidiMessage::noteOff(ch + 1, n), lastTick + 10.0);
            }
        }
    }
    seq.updateMatchedPairs();
    outFile.addTrack(seq);
}

juce::File DublerAudioProcessor::exportRecordedMidiToTemp() {
    auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                    .getChildFile("dublervox_take.mid");
    exportRecordedMidiToFile(file);
    return file;
}

bool DublerAudioProcessor::exportRecordedMidiToFile(const juce::File& target) {
    juce::MidiFile mf;
    writeMidiFile(mf);
    target.deleteFile();
    juce::FileOutputStream stream(target);
    if (!stream.openedOk()) return false;
    return mf.writeTo(stream);
}

void DublerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate_ = (sampleRate > 8000.0) ? sampleRate : 44100.0;
    lastBlockSize_ = std::max(64, samplesPerBlock);
    tSampleRate_.store(static_cast<int>(currentSampleRate_), std::memory_order_relaxed);
    tLatencyMs_.store(std::max(1, static_cast<int>(std::lround((lastBlockSize_ / currentSampleRate_) * 1000.0))),
                      std::memory_order_relaxed);

    hpf_.configure(75.0, currentSampleRate_);
    yin_.configure(currentSampleRate_, kWindowSize);
    lastVocalRange_ = -1;
    applyVocalRangeParam(static_cast<int>(apvts.getRawParameterValue("vocalRange")->load()));
    beatbox_.configure(currentSampleRate_);
    ring_.assign(kWindowSize, 0.0f);
    monoBlock_.reserve(static_cast<size_t>(std::max(4096, samplesPerBlock)));
    scratchEvents_.clear();
    tracker_.reset(scratchEvents_);
    beatbox_.reset(scratchEvents_);
    scratchEvents_.clear();
}

void DublerAudioProcessor::releaseResources() {
    scratchEvents_.clear();
    tracker_.reset(scratchEvents_);
    beatbox_.reset(scratchEvents_);
}

bool DublerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;
    if (mainOut != mainIn && mainOut != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void DublerAudioProcessor::pushMidiEvent(const dubler::MidiEvent& ev,
                                         juce::MidiBuffer& midiOut, int samplePos) {
    int ch = std::clamp(ev.channel + 1, 1, 16);
    switch (ev.kind) {
        case dubler::MidiEvent::Kind::NoteOn:
            midiOut.addEvent(juce::MidiMessage::noteOn(ch, std::clamp(ev.note, 0, 127),
                                                       static_cast<juce::uint8>(std::clamp(ev.velocity, 0, 127))),
                             samplePos);
            break;
        case dubler::MidiEvent::Kind::NoteOff:
            midiOut.addEvent(juce::MidiMessage::noteOff(ch, std::clamp(ev.note, 0, 127)), samplePos);
            break;
        case dubler::MidiEvent::Kind::PitchWheel:
            midiOut.addEvent(juce::MidiMessage::pitchWheel(ch, std::clamp(ev.pitch + 8192, 0, 16383)), samplePos);
            break;
        case dubler::MidiEvent::Kind::CC:
            midiOut.addEvent(juce::MidiMessage::controllerEvent(ch, std::clamp(ev.control, 0, 127),
                                                                std::clamp(ev.value, 0, 127)),
                             samplePos);
            break;
    }
}

void DublerAudioProcessor::emitMidiEvent(const dubler::MidiEvent& ev,
                                         juce::MidiBuffer& midiOut, int samplePos) {
    pushMidiEvent(ev, midiOut, samplePos);
    directMidi_.push(ev);
    recordMidiEvent(ev);
}

void DublerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    midiMessages.clear();
    scratchEvents_.clear();

    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto bpm = pos->getBpm()) hostBpm_ = *bpm;
        }
    }

    if (recording_.load(std::memory_order_relaxed)) {
        recSampleCounter_ += numSamples;
    }

    if (numSamples > 0) {
        tLatencyMs_.store(std::max(1, static_cast<int>(std::lround((numSamples / currentSampleRate_) * 1000.0))),
                          std::memory_order_relaxed);
    }

    const dubler::EngineParams p = readCurrentParams();
    applyVocalRangeParam(static_cast<int>(apvts.getRawParameterValue("vocalRange")->load()));

    // Cleanly release notes when switching Melody / Beatbox / Both mid-note
    if (p.engineMode != lastEngineMode_) {
        if (p.engineMode == 1) tracker_.reset(scratchEvents_);
        else if (p.engineMode == 0) beatbox_.reset(scratchEvents_);
        for (const auto& ev : scratchEvents_) emitMidiEvent(ev, midiMessages, 0);
        scratchEvents_.clear();
        lastEngineMode_ = p.engineMode;
    }

    // Handle Panic (also clears active test/drum pulses, loopMIDI & stale telemetry)
    if (panicRequested_.exchange(false, std::memory_order_relaxed)) {
        tracker_.reset(scratchEvents_);
        beatbox_.reset(scratchEvents_);
        testNoteSamplesLeft_ = 0;
        manualDrumSamplesLeft_ = 0;
        for (const auto& ev : scratchEvents_) emitMidiEvent(ev, midiMessages, 0);
        scratchEvents_.clear();
        for (int ch = 1; ch <= 16; ++ch) {
            midiMessages.addEvent(juce::MidiMessage::pitchWheel(ch, 8192), 0);
            midiMessages.addEvent(juce::MidiMessage::allNotesOff(ch), 0);
        }
        directMidi_.pushPanic();
        tActiveNote_.store(-1, std::memory_order_relaxed);
        tChordLow_.store(0, std::memory_order_relaxed);
        tChordHigh_.store(0, std::memory_order_relaxed);
        tFreqHz_.store(0.0, std::memory_order_relaxed);
        tMidiFloat_.store(-1.0, std::memory_order_relaxed);
        tCents_.store(0.0f, std::memory_order_relaxed);
        tBend_.store(0, std::memory_order_relaxed);
        tGateOpen_.store(false, std::memory_order_relaxed);
    }

    // Bypass mode passes audio untouched and skips MIDI generation
    if (bypassed_.load(std::memory_order_relaxed)) {
        return;
    }

    // Test C4 button
    if (testNoteRequested_.exchange(false, std::memory_order_relaxed)) {
        if (testNoteSamplesLeft_ > 0) {
            emitMidiEvent({dubler::MidiEvent::Kind::NoteOff, testNoteChannel_, 60, 0, 0, 0, 0}, midiMessages, 0);
        }
        testNoteChannel_ = p.midiChannel;
        emitMidiEvent({dubler::MidiEvent::Kind::NoteOn, testNoteChannel_, 60, 100, 0, 0, 0}, midiMessages, 0);
        testNoteSamplesLeft_ = static_cast<int>(currentSampleRate_ * 0.28);
    } else if (testNoteSamplesLeft_ > 0) {
        testNoteSamplesLeft_ -= numSamples;
        if (testNoteSamplesLeft_ <= 0) {
            emitMidiEvent({dubler::MidiEvent::Kind::NoteOff, testNoteChannel_, 60, 0, 0, 0, 0}, midiMessages, 0);
            testNoteSamplesLeft_ = 0;
        }
    }

    // Manual Drum Pad click
    int manualKind = manualDrumRequest_.exchange(0, std::memory_order_relaxed);
    if (manualKind > 0) {
        if (manualDrumSamplesLeft_ > 0) {
            emitMidiEvent({dubler::MidiEvent::Kind::NoteOff, manualDrumCh_, manualDrumNote_, 0, 0, 0, 0}, midiMessages, 0);
        }
        manualDrumCh_ = p.drumChannel;
        manualDrumNote_ = (manualKind == 1) ? p.kickNote : ((manualKind == 2) ? p.snareNote : p.hihatNote);
        emitMidiEvent({dubler::MidiEvent::Kind::NoteOn, manualDrumCh_, manualDrumNote_, 112, 0, 0, 0}, midiMessages, 0);
        manualDrumSamplesLeft_ = static_cast<int>(currentSampleRate_ * 0.06);
        tLastDrumKind_.store(manualKind, std::memory_order_relaxed);
        tDrumSeq_.fetch_add(1, std::memory_order_relaxed);
    } else if (manualDrumSamplesLeft_ > 0) {
        manualDrumSamplesLeft_ -= numSamples;
        if (manualDrumSamplesLeft_ <= 0) {
            emitMidiEvent({dubler::MidiEvent::Kind::NoteOff, manualDrumCh_, manualDrumNote_, 0, 0, 0, 0}, midiMessages, 0);
            manualDrumSamplesLeft_ = 0;
        }
    }

    const int numInCh = std::min(getTotalNumInputChannels(), buffer.getNumChannels());
    tInChannels_.store(numInCh, std::memory_order_relaxed);
    tSampleRate_.store(static_cast<int>(currentSampleRate_), std::memory_order_relaxed);

    if (numSamples > 0 && numInCh > 0) {
        monoBlock_.resize(static_cast<size_t>(numSamples));
        const float* ch0 = buffer.getReadPointer(0);
        const float* ch1 = (numInCh >= 2) ? buffer.getReadPointer(1) : nullptr;

        const float leftDb = dubler::rmsDbfs(ch0, numSamples);
        const float rightDb = ch1 ? dubler::rmsDbfs(ch1, numSamples) : -96.0f;
        tLeftDb_.store(leftDb, std::memory_order_relaxed);
        tRightDb_.store(rightDb, std::memory_order_relaxed);

        const int chMode = static_cast<int>(apvts.getRawParameterValue("inputChannel")->load());
        const float gainDb = apvts.getRawParameterValue("inputGainDb")->load();
        const float gainLin = juce::Decibels::decibelsToGain(gainDb);

        float maxAbs = 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            const auto idx = static_cast<size_t>(i);
            float sample = ch0[i];
            if (ch1 != nullptr) {
                if (chMode == 1) sample = ch0[i];
                else if (chMode == 2) sample = ch1[i];
                else if (chMode == 3) sample = 0.5f * (ch0[i] + ch1[i]);
                else {
                    if (leftDb > rightDb + 9.0f) sample = ch0[i];
                    else if (rightDb > leftDb + 9.0f) sample = ch1[i];
                    else sample = 0.5f * (ch0[i] + ch1[i]);
                }
            }
            float boosted = sample * gainLin;
            maxAbs = std::max(maxAbs, std::abs(boosted));
            monoBlock_[idx] = std::clamp(boosted, -1.0f, 1.0f);
        }
        tClipping_.store(maxAbs >= 0.98f, std::memory_order_relaxed);

        const float blockDb = dubler::rmsDbfs(monoBlock_.data(), numSamples);
        // Noise floor calibration
        if (calibrating_.load(std::memory_order_relaxed)) {
            calibPeakDb_ = std::max(calibPeakDb_, blockDb);
            calibSamplesLeft_ -= numSamples;
            if (calibSamplesLeft_ <= 0) {
                float suggestedGate = std::clamp(calibPeakDb_ + 6.0f, -66.0f, -15.0f);
                if (auto* gParam = apvts.getParameter("gateDb")) {
                    gParam->setValueNotifyingHost(gParam->convertTo0to1(suggestedGate));
                }
                lastCalibGateDb_.store(suggestedGate, std::memory_order_relaxed);
                calibFinished_.store(true, std::memory_order_relaxed);
                calibrating_.store(false, std::memory_order_relaxed);
            }
        }

        const float hopMs = static_cast<float>((numSamples / currentSampleRate_) * 1000.0);

        if (liveEnabled_.load(std::memory_order_relaxed)) {
            if (p.engineMode == 1 || p.engineMode == 2) {
                int drumKind = beatbox_.process(monoBlock_.data(), numSamples, hopMs, p, scratchEvents_);
                if (drumKind > 0) {
                    tLastDrumKind_.store(drumKind, std::memory_order_relaxed);
                    tDrumSeq_.fetch_add(1, std::memory_order_relaxed);
                }
            }

            const int win = static_cast<int>(ring_.size());
            if (numSamples >= win) {
                for (int i = 0; i < win; ++i) {
                    ring_[static_cast<size_t>(i)] = hpf_.processSample(monoBlock_[static_cast<size_t>(numSamples - win + i)]);
                }
            } else {
                std::move(ring_.begin() + numSamples, ring_.end(), ring_.begin());
                for (int i = 0; i < numSamples; ++i) {
                    ring_[static_cast<size_t>(win - numSamples + i)] = hpf_.processSample(monoBlock_[static_cast<size_t>(i)]);
                }
            }

            dubler::TelemetrySnapshot snap;
            if (p.engineMode == 0 || p.engineMode == 2) {
                auto frame = yin_.detect(ring_.data(), win);
                tracker_.process(frame, hopMs, p, scratchEvents_, snap);
            } else {
                snap.rmsDb = blockDb;
                snap.gateOpen = blockDb >= p.gateDb;
            }

            for (const auto& ev : scratchEvents_) {
                emitMidiEvent(ev, midiMessages, 0);
            }

            uint64_t lowMask = 0, highMask = 0;
            for (int n : snap.activeChord) {
                if (n >= 0 && n < 64) lowMask |= (1ULL << n);
                else if (n >= 64 && n < 128) highMask |= (1ULL << (n - 64));
            }
            tFreqHz_.store(snap.rawFreqHz, std::memory_order_relaxed);
            tMidiFloat_.store(snap.rawMidiFloat, std::memory_order_relaxed);
            tActiveNote_.store(snap.activeNote, std::memory_order_relaxed);
            tChordLow_.store(lowMask, std::memory_order_relaxed);
            tChordHigh_.store(highMask, std::memory_order_relaxed);
            tCents_.store(snap.centsOffset, std::memory_order_relaxed);
            tConf_.store(snap.confidence, std::memory_order_relaxed);
            tRmsDb_.store(snap.rmsDb, std::memory_order_relaxed);
            tBend_.store(snap.pitchBend, std::memory_order_relaxed);
            tCc_.store(snap.ccValue, std::memory_order_relaxed);
            tGateOpen_.store(snap.gateOpen, std::memory_order_relaxed);
        } else {
            tRmsDb_.store(blockDb, std::memory_order_relaxed);
            tFreqHz_.store(0.0, std::memory_order_relaxed);
            tMidiFloat_.store(-1.0, std::memory_order_relaxed);
            tCents_.store(0.0f, std::memory_order_relaxed);
            tConf_.store(0.0f, std::memory_order_relaxed);
            tGateOpen_.store(false, std::memory_order_relaxed);
            tActiveNote_.store(-1, std::memory_order_relaxed);
            tChordLow_.store(0, std::memory_order_relaxed);
            tChordHigh_.store(0, std::memory_order_relaxed);
        }
    }

    bool monitorDry = apvts.getRawParameterValue("monitorDry")->load() > 0.5f;
    if (!monitorDry) {
        buffer.clear();
    }
}

DublerAudioProcessor::UiTelemetry DublerAudioProcessor::getTelemetry() const {
    UiTelemetry t;
    t.freqHz = tFreqHz_.load(std::memory_order_relaxed);
    t.midiFloat = tMidiFloat_.load(std::memory_order_relaxed);
    t.activeNote = tActiveNote_.load(std::memory_order_relaxed);
    t.chordMaskLow = tChordLow_.load(std::memory_order_relaxed);
    t.chordMaskHigh = tChordHigh_.load(std::memory_order_relaxed);
    t.centsOffset = tCents_.load(std::memory_order_relaxed);
    t.confidence = tConf_.load(std::memory_order_relaxed);
    t.rmsDb = tRmsDb_.load(std::memory_order_relaxed);
    t.leftDb = tLeftDb_.load(std::memory_order_relaxed);
    t.rightDb = tRightDb_.load(std::memory_order_relaxed);
    t.inputChannels = tInChannels_.load(std::memory_order_relaxed);
    t.sampleRate = tSampleRate_.load(std::memory_order_relaxed);
    t.latencyMs = tLatencyMs_.load(std::memory_order_relaxed);
    t.pitchBend = tBend_.load(std::memory_order_relaxed);
    t.ccValue = tCc_.load(std::memory_order_relaxed);
    t.gateOpen = tGateOpen_.load(std::memory_order_relaxed);
    t.clipping = tClipping_.load(std::memory_order_relaxed);
    t.lastDrumKind = tLastDrumKind_.load(std::memory_order_relaxed);
    t.drumSeq = tDrumSeq_.load(std::memory_order_relaxed);
    return t;
}

juce::AudioProcessorEditor* DublerAudioProcessor::createEditor() {
    return new DublerAudioProcessorEditor(*this);
}

void DublerAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("directMidiPort", savedMidiPortName_, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void DublerAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType())) {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        savedMidiPortName_ = vt.getProperty("directMidiPort").toString();
        apvts.replaceState(vt);
        if (savedMidiPortName_.isNotEmpty()) {
            directMidi_.openPortByName(savedMidiPortName_);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new DublerAudioProcessor();
}
