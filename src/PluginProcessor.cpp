#include "PluginProcessor.h"
#include "PluginEditor.h"

DublerAudioProcessor::DublerAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DublerPyParams", createParameterLayout()) {
    ring_.assign(kWindowSize, 0.0f);
    monoBlock_.reserve(2048);
    scratchEvents_.reserve(64);
}

juce::AudioProcessorValueTreeState::ParameterLayout DublerAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray scaleNames;
    for (const auto& s : dubler::getScales()) scaleNames.add(s.name);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"mode", 1}, "Mode",
        juce::StringArray{"Melody", "Beatbox", "Both"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"keyRoot", 1}, "Key Root",
        juce::StringArray{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"scale", 1}, "Scale", scaleNames, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"chordMode", 1}, "Chord Trigger",
        juce::StringArray{"Off", "Power (5th)", "Triad", "Seventh"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"midiChannel", 1}, "Melody Ch", 1, 16, 1));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"drumChannel", 1}, "Drum Ch", 1, 16, 10));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"octave", 1}, "Octave", -3, 3, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"gateDb", 1}, "Noise Gate (dB)",
        juce::NormalisableRange<float>(-70.0f, -10.0f, 0.5f), -48.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"inputGainDb", 1}, "Input Gain (dB)",
        juce::NormalisableRange<float>(-12.0f, 24.0f, 0.5f), 6.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"inputChannel", 1}, "Input Channel",
        juce::StringArray{"Auto", "In 1 (L)", "In 2 (R)", "Sum L+R"}, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"confidence", 1}, "Confidence",
        juce::NormalisableRange<float>(0.40f, 0.95f, 0.01f), 0.72f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"debounceMs", 1}, "Stability (ms)",
        juce::NormalisableRange<float>(0.0f, 90.0f, 1.0f), 28.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"bendMode", 1}, "Pitch Bend",
        juce::StringArray{"Off", "Vibrato", "Free"}, 1));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"bendRange", 1}, "Bend Range",
        juce::StringArray{"2", "12", "24"}, 0));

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

    return {params.begin(), params.end()};
}

dubler::EngineParams DublerAudioProcessor::readCurrentParams() const {
    dubler::EngineParams p;
    p.sampleRate = currentSampleRate_;
    p.engineMode = static_cast<int>(apvts.getRawParameterValue("mode")->load());
    p.keyRoot = static_cast<int>(apvts.getRawParameterValue("keyRoot")->load());
    p.scaleIndex = static_cast<int>(apvts.getRawParameterValue("scale")->load());
    p.chordMode = static_cast<int>(apvts.getRawParameterValue("chordMode")->load());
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

void DublerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate_ = (sampleRate > 8000.0) ? sampleRate : 44100.0;
    tSampleRate_.store(static_cast<int>(currentSampleRate_), std::memory_order_relaxed);
    hpf_.configure(75.0, currentSampleRate_);
    yin_.configure(currentSampleRate_, kWindowSize);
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
    int ch = std::clamp(ev.channel + 1, 1, 16); // JUCE channels are 1..16
    switch (ev.kind) {
        case dubler::MidiEvent::Kind::NoteOn:
            midiOut.addEvent(juce::MidiMessage::noteOn(ch, std::clamp(ev.note, 0, 127),
                                                       static_cast<juce::uint8>(std::clamp(ev.velocity, 0, 127))),
                             samplePos);
            break;
        case dubler::MidiEvent::Kind::NoteOff:
            midiOut.addEvent(juce::MidiMessage::noteOff(ch, std::clamp(ev.note, 0, 127)), samplePos);
            break;
        case dubler::MidiEvent::Kind::PitchWheel: {
            int wheel14 = std::clamp(ev.pitch + 8192, 0, 16383);
            midiOut.addEvent(juce::MidiMessage::pitchWheel(ch, wheel14), samplePos);
            break;
        }
        case dubler::MidiEvent::Kind::CC:
            midiOut.addEvent(juce::MidiMessage::controllerEvent(ch, std::clamp(ev.control, 0, 127),
                                                                std::clamp(ev.value, 0, 127)),
                             samplePos);
            break;
    }
}

void DublerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    midiMessages.clear();
    scratchEvents_.clear();

    const dubler::EngineParams p = readCurrentParams();

    // Handle Panic button request
    if (panicRequested_.exchange(false, std::memory_order_relaxed)) {
        tracker_.reset(scratchEvents_);
        beatbox_.reset(scratchEvents_);
        for (int ch = 1; ch <= 16; ++ch) {
            midiMessages.addEvent(juce::MidiMessage::pitchWheel(ch, 8192), 0);
            midiMessages.addEvent(juce::MidiMessage::allNotesOff(ch), 0);
        }
    }

    // Handle Test C4 button
    if (testNoteRequested_.exchange(false, std::memory_order_relaxed)) {
        if (testNoteSamplesLeft_ > 0) {
            midiMessages.addEvent(juce::MidiMessage::noteOff(testNoteChannel_ + 1, 60), 0);
        }
        testNoteChannel_ = p.midiChannel;
        midiMessages.addEvent(juce::MidiMessage::noteOn(testNoteChannel_ + 1, 60, static_cast<juce::uint8>(100)), 0);
        testNoteSamplesLeft_ = static_cast<int>(currentSampleRate_ * 0.28);
    } else if (testNoteSamplesLeft_ > 0) {
        testNoteSamplesLeft_ -= numSamples;
        if (testNoteSamplesLeft_ <= 0) {
            midiMessages.addEvent(juce::MidiMessage::noteOff(testNoteChannel_ + 1, 60), 0);
            testNoteSamplesLeft_ = 0;
        }
    }

    // Handle Manual Drum Pad click
    int manualKind = manualDrumRequest_.exchange(0, std::memory_order_relaxed);
    if (manualKind > 0) {
        if (manualDrumSamplesLeft_ > 0) {
            midiMessages.addEvent(juce::MidiMessage::noteOff(manualDrumCh_ + 1, manualDrumNote_), 0);
        }
        manualDrumCh_ = p.drumChannel;
        manualDrumNote_ = (manualKind == 1) ? p.kickNote : ((manualKind == 2) ? p.snareNote : p.hihatNote);
        midiMessages.addEvent(juce::MidiMessage::noteOn(manualDrumCh_ + 1, manualDrumNote_, static_cast<juce::uint8>(112)), 0);
        manualDrumSamplesLeft_ = static_cast<int>(currentSampleRate_ * 0.06);
        tLastDrumKind_.store(manualKind, std::memory_order_relaxed);
        tDrumSeq_.fetch_add(1, std::memory_order_relaxed);
    } else if (manualDrumSamplesLeft_ > 0) {
        manualDrumSamplesLeft_ -= numSamples;
        if (manualDrumSamplesLeft_ <= 0) {
            midiMessages.addEvent(juce::MidiMessage::noteOff(manualDrumCh_ + 1, manualDrumNote_), 0);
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

        for (int i = 0; i < numSamples; ++i) {
            const auto idx = static_cast<size_t>(i);
            float sample = ch0[i];
            if (ch1 != nullptr) {
                if (chMode == 1) {
                    sample = ch0[i]; // In 1 (L)
                } else if (chMode == 2) {
                    sample = ch1[i]; // In 2 (R)
                } else if (chMode == 3) {
                    sample = 0.5f * (ch0[i] + ch1[i]); // Sum L+R
                } else {
                    // Auto: avoid -6 dB loss when only a single mono mic channel is active!
                    if (leftDb > rightDb + 9.0f) sample = ch0[i];
                    else if (rightDb > leftDb + 9.0f) sample = ch1[i];
                    else sample = 0.5f * (ch0[i] + ch1[i]);
                }
            }
            monoBlock_[idx] = std::clamp(sample * gainLin, -1.0f, 1.0f);
        }

        const float hopMs = static_cast<float>((numSamples / currentSampleRate_) * 1000.0);

        // Beatbox / Drum Trigger (uses raw mono block to retain sub-bass kick energy)
        if (p.engineMode == 1 || p.engineMode == 2) {
            int drumKind = beatbox_.process(monoBlock_.data(), numSamples, hopMs, p, scratchEvents_);
            if (drumKind > 0) {
                tLastDrumKind_.store(drumKind, std::memory_order_relaxed);
                tDrumSeq_.fetch_add(1, std::memory_order_relaxed);
            }
        }

        // High-pass filter + push into ring buffer for YIN pitch detection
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
            snap.rmsDb = dubler::rmsDbfs(monoBlock_.data(), numSamples);
            snap.gateOpen = snap.rmsDb >= p.gateDb;
        }

        // Push all generated MIDI events out to FL Studio
        for (const auto& ev : scratchEvents_) {
            pushMidiEvent(ev, midiMessages, 0);
        }

        // Publish lock-free telemetry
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
    }

    // Mute dry vocal audio by default so FL Studio plays only the synth/FPC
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
    t.pitchBend = tBend_.load(std::memory_order_relaxed);
    t.ccValue = tCc_.load(std::memory_order_relaxed);
    t.gateOpen = tGateOpen_.load(std::memory_order_relaxed);
    t.lastDrumKind = tLastDrumKind_.load(std::memory_order_relaxed);
    t.drumSeq = tDrumSeq_.load(std::memory_order_relaxed);
    return t;
}

juce::AudioProcessorEditor* DublerAudioProcessor::createEditor() {
    return new DublerAudioProcessorEditor(*this);
}

void DublerAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void DublerAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new DublerAudioProcessor();
}
