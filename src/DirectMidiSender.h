#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "dsp/DspCore.h"

/**
 * Lock-free Direct MIDI Output sender (for loopMIDI / DublerMIDI / IAC / ALSA).
 * Allows FL Studio's red Record button to capture real-time notes straight into
 * the active Pattern's Piano Roll — both from DublerVox.exe (Standalone) and
 * directly from DublerVox.vst3!
 */
class DirectMidiSender : private juce::Thread {
public:
    DirectMidiSender() : juce::Thread("DublerVoxDirectMIDI") {
        queue_.fill({});
    }

    ~DirectMidiSender() override {
        closePort();
    }

    juce::StringArray getAvailablePortNames() const {
        juce::StringArray names;
        auto devices = juce::MidiOutput::getAvailableDevices();
        for (const auto& d : devices) names.add(d.name);
        return names;
    }

    bool openPortByName(const juce::String& targetName) {
        if (targetName.isEmpty()) {
            closePort();
            return false;
        }
        auto devices = juce::MidiOutput::getAvailableDevices();
        for (const auto& d : devices) {
            if (d.name.equalsIgnoreCase(targetName)) {
                return openDevice(d);
            }
        }
        // Substring fallback (e.g. "loopMIDI" matching "loopMIDI Port 1")
        for (const auto& d : devices) {
            if (d.name.containsIgnoreCase(targetName)) {
                return openDevice(d);
            }
        }
        return false;
    }

    bool openPortByIndex(int index) {
        if (index < 0) {
            closePort();
            return true;
        }
        auto devices = juce::MidiOutput::getAvailableDevices();
        if (!juce::isPositiveAndBelow(index, devices.size())) {
            closePort();
            return false;
        }
        return openDevice(devices[index]);
    }

    bool autoConnectPreferred() {
        auto devices = juce::MidiOutput::getAvailableDevices();
        const char* keywords[] = {"dubler", "loopmidi", "loopbe", "iac", "virtual"};
        for (const char* kw : keywords) {
            for (const auto& d : devices) {
                if (d.name.containsIgnoreCase(kw)) {
                    return openDevice(d);
                }
            }
        }
        return false;
    }

    void closePort() {
        stopThread(500);
        {
            const std::lock_guard<std::mutex> lock(portMutex_);
            if (midiOut_ != nullptr) {
                for (int ch = 1; ch <= 16; ++ch) {
                    midiOut_->sendMessageNow(juce::MidiMessage::pitchWheel(ch, 8192));
                    midiOut_->sendMessageNow(juce::MidiMessage::allNotesOff(ch));
                }
                midiOut_.reset();
            }
            activeName_.clear();
            activeId_.clear();
        }
        isOpen_.store(false, std::memory_order_relaxed);
    }

    bool isOpen() const { return isOpen_.load(std::memory_order_relaxed); }

    juce::String getActivePortName() const {
        const std::lock_guard<std::mutex> lock(portMutex_);
        return activeName_;
    }

    // Lock-free push safe to call directly from processBlock()!
    void push(const dubler::MidiEvent& ev) {
        if (!isOpen_.load(std::memory_order_relaxed)) return;
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo_.prepareToWrite(1, start1, size1, start2, size2);
        if (size1 > 0) {
            queue_[static_cast<size_t>(start1)] = ev;
            fifo_.finishedWrite(1);
            notify();
        }
    }

    void pushPanic() {
        if (!isOpen_.load(std::memory_order_relaxed)) return;
        for (int ch = 0; ch < 16; ++ch) {
            push({dubler::MidiEvent::Kind::PitchWheel, ch, 0, 0, 0, 0, 0});
            push({dubler::MidiEvent::Kind::CC, ch, 0, 0, 0, 123, 0});
        }
    }

private:
    bool openDevice(const juce::MidiDeviceInfo& info) {
        closePort();
        auto out = juce::MidiOutput::openDevice(info.identifier);
        if (out == nullptr) return false;
        {
            const std::lock_guard<std::mutex> lock(portMutex_);
            midiOut_ = std::move(out);
            activeName_ = info.name;
            activeId_ = info.identifier;
        }
        fifo_.reset();
        isOpen_.store(true, std::memory_order_relaxed);
        startThread(juce::Thread::Priority::high);
        return true;
    }

    void run() override {
        while (!threadShouldExit()) {
            int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
            fifo_.prepareToRead(32, start1, size1, start2, size2);
            if (size1 + size2 == 0) {
                wait(4);
                continue;
            }
            auto sendRange = [this](int start, int count) {
                for (int i = 0; i < count; ++i) {
                    const auto& ev = queue_[static_cast<size_t>(start + i)];
                    sendNow(ev);
                }
            };
            if (size1 > 0) sendRange(start1, size1);
            if (size2 > 0) sendRange(start2, size2);
            fifo_.finishedRead(size1 + size2);
        }
    }

    void sendNow(const dubler::MidiEvent& ev) {
        const std::lock_guard<std::mutex> lock(portMutex_);
        if (midiOut_ == nullptr) return;
        int ch = std::clamp(ev.channel + 1, 1, 16);
        switch (ev.kind) {
            case dubler::MidiEvent::Kind::NoteOn:
                midiOut_->sendMessageNow(juce::MidiMessage::noteOn(
                    ch, std::clamp(ev.note, 0, 127),
                    static_cast<juce::uint8>(std::clamp(ev.velocity, 0, 127))));
                break;
            case dubler::MidiEvent::Kind::NoteOff:
                midiOut_->sendMessageNow(juce::MidiMessage::noteOff(ch, std::clamp(ev.note, 0, 127)));
                break;
            case dubler::MidiEvent::Kind::PitchWheel:
                midiOut_->sendMessageNow(juce::MidiMessage::pitchWheel(
                    ch, std::clamp(ev.pitch + 8192, 0, 16383)));
                break;
            case dubler::MidiEvent::Kind::CC:
                midiOut_->sendMessageNow(juce::MidiMessage::controllerEvent(
                    ch, std::clamp(ev.control, 0, 127), std::clamp(ev.value, 0, 127)));
                break;
        }
    }

    static constexpr int kQueueCap = 512;
    juce::AbstractFifo fifo_{kQueueCap};
    std::array<dubler::MidiEvent, kQueueCap> queue_{};
    mutable std::mutex portMutex_;
    std::unique_ptr<juce::MidiOutput> midiOut_;
    juce::String activeName_;
    juce::String activeId_;
    std::atomic<bool> isOpen_{false};
};
