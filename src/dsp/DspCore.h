#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace dubler {

constexpr double kPi = 3.14159265358979323846;

inline const std::array<const char*, 12> kNoteNames = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

struct ScaleDef {
    const char* name;
    std::vector<int> intervals;
};

inline const std::vector<ScaleDef>& getScales() {
    static const std::vector<ScaleDef> scales = {
        {"Chromatic",        {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
        {"Major",            {0, 2, 4, 5, 7, 9, 11}},
        {"Natural Minor",    {0, 2, 3, 5, 7, 8, 10}},
        {"Harmonic Minor",   {0, 2, 3, 5, 7, 8, 11}},
        {"Melodic Minor",    {0, 2, 3, 5, 7, 9, 11}},
        {"Pentatonic Major", {0, 2, 4, 7, 9}},
        {"Pentatonic Minor", {0, 3, 5, 7, 10}},
        {"Dorian",           {0, 2, 3, 5, 7, 9, 10}},
        {"Phrygian",         {0, 1, 3, 5, 7, 8, 10}},
        {"Lydian",           {0, 2, 4, 6, 7, 9, 11}},
        {"Mixolydian",       {0, 2, 4, 5, 7, 9, 10}},
        {"Blues",            {0, 3, 5, 6, 7, 10}},
    };
    return scales;
}

inline double freqToMidiFloat(double freqHz, double a4Freq = 440.0) {
    return 69.0 + 12.0 * std::log2(freqHz / a4Freq);
}

inline double midiToFreq(double midiNote, double a4Freq = 440.0) {
    return a4Freq * std::pow(2.0, (midiNote - 69.0) / 12.0);
}

inline std::string midiToName(int midiNote) {
    if (midiNote < 0 || midiNote > 127) return "--";
    int pc = midiNote % 12;
    int octave = (midiNote / 12) - 1;
    return std::string(kNoteNames[pc]) + std::to_string(octave);
}

inline float rmsDbfs(const float* samples, int count, float floorDb = -96.0f) {
    if (count <= 0) return floorDb;
    double sumSq = 0.0;
    for (int i = 0; i < count; ++i) {
        double v = samples[i];
        sumSq += v * v;
    }
    double rms = std::sqrt(sumSq / static_cast<double>(count));
    if (rms <= 1e-12) return floorDb;
    return static_cast<float>(std::max(static_cast<double>(floorDb), 20.0 * std::log10(rms)));
}

inline std::array<bool, 12> allowedPitchClasses(int keyRoot, int scaleIndex) {
    std::array<bool, 12> allowed{};
    const auto& scales = getScales();
    int sIdx = std::clamp(scaleIndex, 0, static_cast<int>(scales.size()) - 1);
    int root = ((keyRoot % 12) + 12) % 12;
    for (int iv : scales[sIdx].intervals) {
        allowed[(root + iv) % 12] = true;
    }
    return allowed;
}

inline std::vector<int> buildScaleNotes(int keyRoot, int scaleIndex, int low = 0, int high = 127) {
    auto allowed = allowedPitchClasses(keyRoot, scaleIndex);
    std::vector<int> notes;
    notes.reserve(80);
    for (int n = std::max(0, low); n <= std::min(127, high); ++n) {
        if (allowed[n % 12]) notes.push_back(n);
    }
    return notes;
}

inline int quantizeToScale(double midiFloat, int keyRoot, int scaleIndex,
                           int currentNote = -1, double hysteresisCents = 0.0) {
    auto notes = buildScaleNotes(keyRoot, scaleIndex);
    if (notes.empty()) return std::clamp(static_cast<int>(std::llround(midiFloat)), 0, 127);

    int nearest = notes[0];
    double bestDist = std::abs(midiFloat - nearest);
    bool currentInScale = false;
    for (int n : notes) {
        if (n == currentNote) currentInScale = true;
        double d = std::abs(midiFloat - n);
        if (d < bestDist) {
            bestDist = d;
            nearest = n;
        }
    }

    if (currentNote >= 0 && currentInScale && hysteresisCents > 0.0 && nearest != currentNote) {
        double distCurrent = std::abs(midiFloat - currentNote);
        if ((distCurrent - bestDist) < (hysteresisCents / 100.0)) {
            return currentNote;
        }
    }
    return nearest;
}

// chordMode: 0=Off, 1=Power(5th), 2=Triad, 3=Seventh
inline std::vector<int> buildChord(int rootMidi, int keyRoot, int scaleIndex, int chordMode) {
    if (chordMode <= 0 || rootMidi < 0 || rootMidi > 127) return {rootMidi};
    if (chordMode == 1) {
        std::vector<int> out{rootMidi};
        if (rootMidi + 7 <= 127) out.push_back(rootMidi + 7);
        return out;
    }

    int effectiveScale = (scaleIndex == 0) ? 1 : scaleIndex; // Major fallback for Chromatic
    auto scaleNotes = buildScaleNotes(keyRoot, effectiveScale);
    auto it = std::find(scaleNotes.begin(), scaleNotes.end(), rootMidi);
    if (it == scaleNotes.end()) {
        std::vector<int> fallback{rootMidi};
        if (rootMidi + 4 <= 127) fallback.push_back(rootMidi + 4);
        if (rootMidi + 7 <= 127) fallback.push_back(rootMidi + 7);
        if (chordMode == 3 && rootMidi + 11 <= 127) fallback.push_back(rootMidi + 11);
        return fallback;
    }

    int idx = static_cast<int>(std::distance(scaleNotes.begin(), it));
    int numVoices = (chordMode == 2) ? 3 : 4;
    std::vector<int> chord;
    for (int i = 0; i < numVoices; ++i) {
        int ti = idx + i * 2;
        if (ti >= 0 && ti < static_cast<int>(scaleNotes.size())) {
            chord.push_back(scaleNotes[ti]);
        }
    }
    if (chord.empty()) chord.push_back(rootMidi);
    return chord;
}

// ── Streaming 2nd-order Butterworth High-Pass Filter ─────────────────────────
class BiquadHighPass {
public:
    BiquadHighPass() = default;
    BiquadHighPass(double cutoffHz, double sampleRate) { configure(cutoffHz, sampleRate); }

    void configure(double cutoffHz, double sampleRate) {
        cutoffHz_ = cutoffHz;
        if (cutoffHz <= 0.0 || cutoffHz >= sampleRate * 0.49) {
            b0_ = 1.0; b1_ = 0.0; b2_ = 0.0; a1_ = 0.0; a2_ = 0.0;
            reset();
            return;
        }
        double w0 = 2.0 * kPi * cutoffHz / sampleRate;
        double cosW0 = std::cos(w0);
        double sinW0 = std::sin(w0);
        double alpha = sinW0 / std::sqrt(2.0); // Q = 1/sqrt(2)

        double b0 = (1.0 + cosW0) * 0.5;
        double b1 = -(1.0 + cosW0);
        double b2 = (1.0 + cosW0) * 0.5;
        double a0 = 1.0 + alpha;
        double a1 = -2.0 * cosW0;
        double a2 = 1.0 - alpha;

        b0_ = b0 / a0; b1_ = b1 / a0; b2_ = b2 / a0;
        a1_ = a1 / a0; a2_ = a2 / a0;
        reset();
    }

    void reset() { z1_ = 0.0; z2_ = 0.0; }

    float processSample(float sample) {
        if (cutoffHz_ <= 0.0) return sample;
        double x = sample;
        double y = b0_ * x + z1_;
        z1_ = b1_ * x - a1_ * y + z2_;
        z2_ = b2_ * x - a2_ * y;
        return static_cast<float>(y);
    }

private:
    double cutoffHz_ = 75.0;
    double b0_ = 1.0, b1_ = 0.0, b2_ = 0.0, a1_ = 0.0, a2_ = 0.0;
    double z1_ = 0.0, z2_ = 0.0;
};

struct PitchFrame {
    double freqHz = 0.0; // 0.0 means unvoiced
    double confidence = 0.0;
    float rmsDb = -96.0f;
    float brightness = 0.0f; // 0..1 proxy for vowel CC74
};

// ── Real-Time YIN Pitch Detector (Vocal-tuned) ───────────────────────────────
class YinPitchDetector {
public:
    YinPitchDetector(double sampleRate = 44100.0, int frameSize = 2048,
                     double minFreq = 65.0, double maxFreq = 1100.0, double threshold = 0.15)
        : sampleRate_(sampleRate),
          frameSize_(frameSize),
          minFreq_(minFreq),
          maxFreq_(maxFreq),
          threshold_(threshold) {
        updateBounds();
    }

    void configure(double sampleRate, int frameSize = 2048) {
        sampleRate_ = sampleRate;
        frameSize_ = frameSize;
        updateBounds();
    }

    void setFreqRange(double minFreqHz, double maxFreqHz) {
        minFreq_ = std::max(40.0, minFreqHz);
        maxFreq_ = std::max(minFreq_ + 50.0, maxFreqHz);
        updateBounds();
    }

    PitchFrame detect(const float* frame, int count) const {
        PitchFrame out;
        int n = std::min(count, frameSize_);
        if (n < 128) return out;

        out.rmsDb = rmsDbfs(frame, n);
        if (out.rmsDb <= -78.0f) return out;

        int w = n / 2;
        int tauLimit = std::min(tauMax_ + 2, w);
        if (tauLimit <= tauMin_ + 2) return out;

        // Compute mean to remove DC offset
        double mean = 0.0;
        for (int i = 0; i < n; ++i) mean += frame[i];
        mean /= static_cast<double>(n);

        // Compute ZCR as lightweight real-time brightness proxy for CC74
        int crossings = 0;
        double prev = frame[0] - mean;
        for (int i = 1; i < n; ++i) {
            double cur = frame[i] - mean;
            if ((cur >= 0.0 && prev < 0.0) || (cur < 0.0 && prev >= 0.0)) ++crossings;
            prev = cur;
        }
        double zcr = static_cast<double>(crossings) / static_cast<double>(n - 1);
        out.brightness = static_cast<float>(std::clamp((zcr - 0.01) / 0.18, 0.0, 1.0));

        // YIN difference function (stride 2 inner loop for ultra-low CPU on real-time audio threads)
        diff_.assign(tauLimit, 0.0);
        cmndf_.assign(tauLimit, 1.0);
        double running = 0.0;

        for (int tau = 1; tau < tauLimit; ++tau) {
            double sum = 0.0;
            for (int j = 0; j < w; j += 2) {
                double d = (frame[j] - mean) - (frame[j + tau] - mean);
                sum += d * d;
            }
            diff_[tau] = sum;
            running += sum;
            cmndf_[tau] = (running > 1e-12) ? (sum * static_cast<double>(tau) / running) : 1.0;
        }

        // Absolute threshold search for first dip below threshold
        int searchEnd = std::min(tauMax_, tauLimit - 1);
        int tau = -1;
        for (int t = tauMin_; t < searchEnd; ++t) {
            if (cmndf_[t] < threshold_) {
                while (t + 1 < searchEnd && cmndf_[t + 1] < cmndf_[t]) ++t;
                tau = t;
                break;
            }
        }
        if (tau == -1) {
            double best = 10.0;
            for (int t = tauMin_; t < searchEnd; ++t) {
                if (cmndf_[t] < best) {
                    best = cmndf_[t];
                    tau = t;
                }
            }
        }
        if (tau < 1 || tau >= tauLimit - 1) return out;

        out.confidence = std::clamp(1.0 - cmndf_[tau], 0.0, 1.0);

        // Parabolic interpolation
        double s0 = cmndf_[tau - 1];
        double s1 = cmndf_[tau];
        double s2 = cmndf_[tau + 1];
        double denom = 2.0 * (s0 - 2.0 * s1 + s2);
        double shift = (std::abs(denom) > 1e-12) ? std::clamp((s0 - s2) / denom, -0.5, 0.5) : 0.0;
        double tauInterp = static_cast<double>(tau) + shift;
        if (tauInterp <= 0.0) return out;

        double freq = sampleRate_ / tauInterp;
        if (freq >= minFreq_ * 0.95 && freq <= maxFreq_ * 1.05) {
            out.freqHz = freq;
        }
        return out;
    }

private:
    void updateBounds() {
        tauMin_ = std::max(2, static_cast<int>(sampleRate_ / maxFreq_));
        tauMax_ = std::min(frameSize_ / 2, static_cast<int>(sampleRate_ / minFreq_));
    }

    double sampleRate_;
    int frameSize_;
    double minFreq_;
    double maxFreq_;
    double threshold_;
    int tauMin_ = 40;
    int tauMax_ = 680;
    mutable std::vector<double> diff_;
    mutable std::vector<double> cmndf_;
};

// ── Unified MIDI Event & Runtime Config ──────────────────────────────────────
struct MidiEvent {
    enum class Kind { NoteOn, NoteOff, PitchWheel, CC };
    Kind kind = Kind::NoteOn;
    int channel = 0;   // 0..15
    int note = 0;      // 0..127
    int velocity = 0;  // 0..127
    int pitch = 0;     // -8192..8191
    int control = 0;   // 0..127
    int value = 0;     // 0..127
};

struct EngineParams {
    double sampleRate = 44100.0;
    int engineMode = 0;       // 0=Melody, 1=Beatbox, 2=Both
    int keyRoot = 0;          // 0=C .. 11=B
    int scaleIndex = 0;       // index into getScales()
    int chordMode = 0;        // 0=Off, 1=Power, 2=Triad, 3=Seventh
    int midiChannel = 0;      // 0..15
    int drumChannel = 9;      // 0..15 (Ch 10 default)
    int octaveShift = 0;      // -3..+3
    float gateDb = -42.0f;
    float gateHystDb = 4.0f;
    float minConfidence = 0.72f;
    float debounceMs = 28.0f;
    float releaseMs = 45.0f;
    float pitchHystCents = 35.0f;
    int bendMode = 1;         // 0=Off, 1=Vibrato, 2=Free
    int bendRange = 2;        // 2, 12, 24
    float bendDeadzone = 8.0f;
    int velocityMode = 0;     // 0=Dynamic, 1=Soft, 2=Hard, 3=Fixed
    int fixedVelocity = 100;
    int ccMode = 0;           // 0=Off, 1=Vol->CC11, 2=Vol->CC1, 3=Vowel->CC74
    bool legatoOverlap = false;
    float drumSens = 0.65f;
    float drumCooldownMs = 85.0f;
    float drumLengthMs = 45.0f;
    int kickNote = 36;
    int snareNote = 38;
    int hihatNote = 42;
};

struct TelemetrySnapshot {
    double rawFreqHz = 0.0;
    double rawMidiFloat = -1.0;
    int activeNote = -1;
    std::vector<int> activeChord;
    float centsOffset = 0.0f;
    float confidence = 0.0f;
    float rmsDb = -96.0f;
    int pitchBend = 0;
    int ccValue = 0;
    bool gateOpen = false;
    int lastDrumKind = 0; // 0=none, 1=KICK, 2=SNARE, 3=HIHAT
    uint32_t drumSeq = 0;
};

// ── Monophonic NoteTracker State Machine ─────────────────────────────────────
class NoteTracker {
public:
    void reset(std::vector<MidiEvent>& outEvents) {
        int ch = activeChannel_;
        releaseActiveChord(outEvents);
        if (lastBend_ != 0) {
            outEvents.push_back({MidiEvent::Kind::PitchWheel, ch, 0, 0, 0, 0, 0});
            lastBend_ = 0;
        }
        gateOpen_ = false;
        pitchHist_.clear();
        pendingNote_ = -1;
        pendingMs_ = 0.0f;
        releaseMs_ = 0.0f;
        lastCc_ = -1;
    }

    void process(const PitchFrame& frame, float hopMs, const EngineParams& p,
                 std::vector<MidiEvent>& outEvents, TelemetrySnapshot& snap) {
        smoothedBright_ = 0.7f * smoothedBright_ + 0.3f * frame.brightness;

        float openThresh = p.gateDb;
        float closeThresh = p.gateDb - std::max(0.0f, p.gateHystDb);
        gateOpen_ = gateOpen_ ? (frame.rmsDb >= closeThresh) : (frame.rmsDb >= openThresh);

        bool voiced = gateOpen_ && frame.freqHz > 0.0 && frame.confidence >= p.minConfidence;
        if (!voiced) {
            pendingNote_ = -1;
            pendingMs_ = 0.0f;
            releaseMs_ += hopMs;

            if (activeNote_ >= 0 && releaseMs_ >= p.releaseMs) {
                int ch = activeChannel_;
                releaseActiveChord(outEvents);
                if (lastBend_ != 0) {
                    outEvents.push_back({MidiEvent::Kind::PitchWheel, ch, 0, 0, 0, 0, 0});
                    lastBend_ = 0;
                }
                pitchHist_.clear();
            }

            updateCc(frame.rmsDb, smoothedBright_, !gateOpen_, p, outEvents);
            snap.rawFreqHz = gateOpen_ ? frame.freqHz : 0.0;
            snap.rawMidiFloat = -1.0;
            snap.activeNote = activeNote_;
            snap.activeChord = activeChord_;
            snap.centsOffset = 0.0f;
            snap.confidence = static_cast<float>(frame.confidence);
            snap.rmsDb = frame.rmsDb;
            snap.pitchBend = lastBend_;
            snap.ccValue = std::max(0, lastCc_);
            snap.gateOpen = gateOpen_;
            return;
        }

        releaseMs_ = 0.0f;
        double rawMidi = freqToMidiFloat(frame.freqHz) + (p.octaveShift * 12.0);
        pitchHist_.push_back(rawMidi);
        while (pitchHist_.size() > 3) pitchHist_.pop_front();
        double smoothMidi = medianOf(pitchHist_);

        int quantized = quantizeToScale(
            smoothMidi, p.keyRoot, p.scaleIndex, activeNote_,
            (activeNote_ >= 0) ? p.pitchHystCents : 0.0
        );
        quantized = std::clamp(quantized, 0, 127);

        if (p.bendMode == 2 && activeNote_ >= 0) {
            int br = std::max(1, p.bendRange);
            if (std::abs(smoothMidi - activeNote_) <= br) {
                quantized = activeNote_;
            }
        }

        float centsOffset = static_cast<float>((smoothMidi - quantized) * 100.0);

        if (activeNote_ < 0 || quantized != activeNote_) {
            if (pendingNote_ == quantized) pendingMs_ += hopMs;
            else { pendingNote_ = quantized; pendingMs_ = hopMs; }

            if (pendingMs_ >= p.debounceMs) {
                int vel = computeVelocity(frame.rmsDb, p);
                if (activeNote_ < 0) {
                    triggerChord(quantized, vel, p, outEvents, true);
                } else if (p.legatoOverlap) {
                    auto oldChord = activeChord_;
                    int oldCh = activeChannel_;
                    triggerChord(quantized, vel, p, outEvents, false);
                    for (int oldN : oldChord) {
                        bool stillOn = (oldCh == activeChannel_) &&
                            (std::find(activeChord_.begin(), activeChord_.end(), oldN) != activeChord_.end());
                        if (!stillOn) {
                            outEvents.push_back({MidiEvent::Kind::NoteOff, oldCh, oldN, 0, 0, 0, 0});
                        }
                    }
                } else {
                    releaseActiveChord(outEvents);
                    triggerChord(quantized, vel, p, outEvents, true);
                }
                pendingNote_ = -1;
                pendingMs_ = 0.0f;
            }
        } else {
            pendingNote_ = -1;
            pendingMs_ = 0.0f;
        }

        int targetBend = computePitchBend(centsOffset, p);
        if (activeNote_ >= 0 && targetBend != lastBend_) {
            if (targetBend == 0 || std::abs(targetBend - lastBend_) >= 24) {
                outEvents.push_back({MidiEvent::Kind::PitchWheel, activeChannel_, 0, 0, targetBend, 0, 0});
                lastBend_ = targetBend;
            }
        }

        updateCc(frame.rmsDb, smoothedBright_, false, p, outEvents);

        snap.rawFreqHz = frame.freqHz;
        snap.rawMidiFloat = smoothMidi;
        snap.activeNote = activeNote_;
        snap.activeChord = activeChord_;
        snap.centsOffset = centsOffset;
        snap.confidence = static_cast<float>(frame.confidence);
        snap.rmsDb = frame.rmsDb;
        snap.pitchBend = lastBend_;
        snap.ccValue = std::max(0, lastCc_);
        snap.gateOpen = gateOpen_;
    }

private:
    static double medianOf(const std::deque<double>& d) {
        std::vector<double> tmp(d.begin(), d.end());
        std::sort(tmp.begin(), tmp.end());
        return tmp[tmp.size() / 2];
    }

    static int computeVelocity(float rmsDb, const EngineParams& p) {
        if (p.velocityMode == 3) {
            return std::clamp(p.fixedVelocity, 1, 127);
        }
        float span = std::max(1.0f, -8.0f - p.gateDb);
        float norm = std::clamp((rmsDb - p.gateDb) / span, 0.0f, 1.0f);
        if (p.velocityMode == 1) norm = std::pow(norm, 1.4f);      // Soft
        else if (p.velocityMode == 2) norm = std::pow(norm, 0.65f); // Hard
        return std::clamp(static_cast<int>(std::lround(34.0f + norm * 93.0f)), 24, 127);
    }

    int computePitchBend(float centsOffset, const EngineParams& p) const {
        if (p.bendMode == 0 || activeNote_ < 0) return 0;
        if (std::abs(centsOffset) <= p.bendDeadzone) return 0;
        float eff = centsOffset - (centsOffset > 0 ? p.bendDeadzone : -p.bendDeadzone);
        float rangeCents = std::max(100.0f, static_cast<float>(p.bendRange) * 100.0f);
        float ratio = std::clamp(eff / rangeCents, -1.0f, 1.0f);
        return std::clamp(static_cast<int>(std::lround(ratio * 8191.0f)), -8192, 8191);
    }

    void updateCc(float rmsDb, float bright, bool forceZero, const EngineParams& p,
                  std::vector<MidiEvent>& outEvents) {
        if (p.ccMode == 0) return;
        int control = (p.ccMode == 1) ? 11 : ((p.ccMode == 2) ? 1 : 74);
        float raw = 0.0f;
        if (control == 74) {
            raw = std::clamp(bright * 127.0f, 0.0f, 127.0f);
        } else {
            raw = forceZero ? 0.0f : std::clamp(((rmsDb - p.gateDb) / std::max(1.0f, -8.0f - p.gateDb)) * 127.0f, 0.0f, 127.0f);
        }
        smoothedCc_ = 0.65f * smoothedCc_ + 0.35f * raw;
        int val = std::clamp(static_cast<int>(std::lround(smoothedCc_)), 0, 127);
        if (lastCc_ < 0 || std::abs(val - lastCc_) >= 2 || (val == 0 && lastCc_ != 0)) {
            lastCc_ = val;
            outEvents.push_back({MidiEvent::Kind::CC, p.midiChannel, 0, 0, 0, control, val});
        }
    }

    void triggerChord(int root, int vel, const EngineParams& p,
                      std::vector<MidiEvent>& outEvents, bool clearOld) {
        if (clearOld) activeChord_.clear();
        activeChord_ = buildChord(root, p.keyRoot, p.scaleIndex, p.chordMode);
        activeNote_ = root;
        activeChannel_ = p.midiChannel;
        for (int n : activeChord_) {
            outEvents.push_back({MidiEvent::Kind::NoteOn, activeChannel_, n, vel, 0, 0, 0});
        }
    }

    void releaseActiveChord(std::vector<MidiEvent>& outEvents) {
        for (int n : activeChord_) {
            outEvents.push_back({MidiEvent::Kind::NoteOff, activeChannel_, n, 0, 0, 0, 0});
        }
        activeChord_.clear();
        activeNote_ = -1;
    }

    bool gateOpen_ = false;
    std::deque<double> pitchHist_;
    int activeNote_ = -1;
    std::vector<int> activeChord_;
    int activeChannel_ = 0;
    int pendingNote_ = -1;
    float pendingMs_ = 0.0f;
    float releaseMs_ = 0.0f;
    int lastBend_ = 0;
    int lastCc_ = -1;
    float smoothedBright_ = 0.0f;
    float smoothedCc_ = 0.0f;
};

// ── Real-Time Beatbox Drum Trigger (Zero-FFT Fast 3-Band Filterbank) ─────────
// Uses 2 lightweight 1-pole filters (low <210 Hz, high >2600 Hz) + ZCR for
// zero-allocation, ultra-fast real-time execution inside VST3 processBlock().
class BeatboxDetector {
public:
    void configure(double sampleRate) {
        sampleRate_ = sampleRate;
        lowAlpha_ = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 210.0 / sampleRate));
        highAlpha_ = static_cast<float>(1.0 - std::exp(-2.0 * kPi * 3600.0 / sampleRate));
        resetStateOnly();
    }

    void reset(std::vector<MidiEvent>& outEvents) {
        for (auto& d : activeDrums_) {
            outEvents.push_back({MidiEvent::Kind::NoteOff, d.channel, d.note, 0, 0, 0, 0});
        }
        activeDrums_.clear();
        resetStateOnly();
    }

    // Returns 0=no hit, 1=KICK, 2=SNARE, 3=HIHAT
    int process(const float* block, int count, float hopMs, const EngineParams& p,
                std::vector<MidiEvent>& outEvents) {
        // Tick & release expired drum pulses
        for (auto it = activeDrums_.begin(); it != activeDrums_.end();) {
            it->remainingMs -= hopMs;
            if (it->remainingMs <= 0.0f) {
                outEvents.push_back({MidiEvent::Kind::NoteOff, it->channel, it->note, 0, 0, 0, 0});
                it = activeDrums_.erase(it);
            } else {
                ++it;
            }
        }
        if (cooldownMs_ > 0.0f) cooldownMs_ = std::max(0.0f, cooldownMs_ - hopMs);
        if (count < 16) return 0;

        float db = rmsDbfs(block, count);
        double sumSq = 0.0, lowE = 0.0, midE = 0.0, highE = 0.0;
        int crossings = 0;
        float prevX = block[0];

        for (int i = 0; i < count; ++i) {
            float x = block[i];
            sumSq += x * x;

            // Low-pass ~210 Hz
            lpState_ += lowAlpha_ * (x - lpState_);
            float low = lpState_;

            // High-pass ~2400 Hz
            hpLpState_ += highAlpha_ * (x - hpLpState_);
            float high = x - hpLpState_;

            // Mid band residual
            float mid = x - low - high;

            lowE += low * low;
            midE += mid * mid;
            highE += high * high;

            if ((x >= 0.0f && prevX < 0.0f) || (x < 0.0f && prevX >= 0.0f)) ++crossings;
            prevX = x;
        }

        float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(count)));
        float sens = std::clamp(p.drumSens, 0.05f, 1.0f);
        float jumpThresh = 2.6f - sens * 1.45f;
        float prevRms = std::max(prevRms_, 1e-4f);
        float jump = rms / prevRms;
        prevRms_ = 0.55f * prevRms_ + 0.45f * rms;

        if (cooldownMs_ > 0.0f || db < (p.gateDb - 4.0f) || jump < jumpThresh) {
            return 0;
        }

        double totalE = lowE + midE + highE + 1e-12;
        double lowR = lowE / totalE;
        double highR = highE / totalE;
        double zcr = static_cast<double>(crossings) / static_cast<double>(count - 1);

        int kind = 2; // SNARE default
        int note = p.snareNote;
        if (highR >= 0.52 || zcr >= 0.36) {
            kind = 3; // HIHAT
            note = p.hihatNote;
        } else if (lowR >= 0.45 && zcr < 0.14) {
            kind = 1; // KICK
            note = p.kickNote;
        }

        float norm = std::clamp((db - (p.gateDb - 4.0f)) / std::max(1.0f, -6.0f - (p.gateDb - 4.0f)), 0.0f, 1.0f);
        int vel = std::clamp(static_cast<int>(std::lround(54.0f + std::pow(norm, 0.75f) * 73.0f)), 48, 127);

        int ch = std::clamp(p.drumChannel, 0, 15);
        for (auto it = activeDrums_.begin(); it != activeDrums_.end(); ++it) {
            if (it->channel == ch && it->note == note) {
                outEvents.push_back({MidiEvent::Kind::NoteOff, ch, note, 0, 0, 0, 0});
                activeDrums_.erase(it);
                break;
            }
        }

        outEvents.push_back({MidiEvent::Kind::NoteOn, ch, note, vel, 0, 0, 0});
        activeDrums_.push_back({ch, note, std::max(20.0f, p.drumLengthMs)});
        cooldownMs_ = std::max(25.0f, p.drumCooldownMs);
        return kind;
    }

private:
    void resetStateOnly() {
        lpState_ = 0.0f;
        hpLpState_ = 0.0f;
        prevRms_ = 0.0f;
        cooldownMs_ = 0.0f;
    }

    struct ActiveDrum {
        int channel;
        int note;
        float remainingMs;
    };

    double sampleRate_ = 44100.0;
    float lowAlpha_ = 0.03f;
    float highAlpha_ = 0.30f;
    float lpState_ = 0.0f;
    float hpLpState_ = 0.0f;
    float prevRms_ = 0.0f;
    float cooldownMs_ = 0.0f;
    std::vector<ActiveDrum> activeDrums_;
};

} // namespace dubler
