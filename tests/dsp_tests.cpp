#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include <set>
#include <vector>

#include "dsp/DspCore.h"

namespace {

std::vector<float> genVocal(double freqHz, int n, double sr, double& phase, float amp = 0.45f) {
    std::vector<float> out(n);
    double omega = 2.0 * dubler::kPi * freqHz;
    for (int i = 0; i < n; ++i) {
        double p = phase + omega * (static_cast<double>(i) / sr);
        out[i] = amp * static_cast<float>(
            0.55 * std::sin(p) + 0.28 * std::sin(2.0 * p) + 0.12 * std::sin(3.0 * p) + 0.05 * std::sin(4.0 * p));
    }
    phase = std::fmod(phase + omega * (static_cast<double>(n) / sr), 2.0 * dubler::kPi);
    return out;
}

std::vector<float> genDrum(int kind, double sr = 44100.0, int n = 4800) {
    std::vector<float> out(n, 0.0f);
    std::mt19937 rng(42);
    std::normal_distribution<float> dist(0.0f, 1.0f);
    double phase = 0.0;
    float prev = 0.0f;
    for (int i = 0; i < n; ++i) {
        double t = static_cast<double>(i) / sr;
        if (kind == 1) { // KICK
            double f = 52.0 + 93.0 * std::exp(-t * 28.0);
            phase += 2.0 * dubler::kPi * f / sr;
            out[i] = static_cast<float>(0.85 * std::sin(phase) * std::exp(-t * 18.0));
        } else if (kind == 2) { // SNARE
            float body = static_cast<float>(0.65 * std::sin(2.0 * dubler::kPi * 220.0 * t) * std::exp(-t * 22.0));
            float raw = dist(rng);
            float mid = 0.28f * raw + 0.44f * prev;
            prev = raw;
            out[i] = (body + 0.7f * mid * static_cast<float>(std::exp(-t * 20.0))) * 0.75f;
        } else { // HIHAT
            float raw = dist(rng);
            float hp = raw - prev;
            prev = raw;
            out[i] = static_cast<float>(0.75 * hp * std::exp(-t * 42.0));
        }
    }
    return out;
}

// Helper mirroring PluginProcessor's full Mic -> HPF -> YIN -> Tracker -> MIDI path
std::vector<int> runMelodyPipeline(const std::vector<int>& expectedNotes,
                                   double sr, int blockSize, float inputAmp,
                                   float gainLinear, dubler::EngineParams p) {
    dubler::BiquadHighPass hpf(75.0, sr);
    dubler::YinPitchDetector yin(sr, 2048);
    dubler::NoteTracker tracker;
    std::vector<float> ring(2048, 0.0f);
    std::vector<dubler::MidiEvent> evs;
    std::vector<int> noteOns;
    dubler::TelemetrySnapshot snap;

    double phase = 0.0;
    const float hopMs = static_cast<float>(blockSize / sr * 1000.0);

    for (int note : expectedNotes) {
        double freq = dubler::midiToFreq(note);
        // 220 ms voiced
        int voicedBlocks = static_cast<int>(0.22 * sr / blockSize);
        for (int b = 0; b < voicedBlocks; ++b) {
            auto w = genVocal(freq, blockSize, sr, phase, inputAmp);
            std::move(ring.begin() + blockSize, ring.end(), ring.begin());
            for (int i = 0; i < blockSize; ++i) {
                float s = std::clamp(w[i] * gainLinear, -1.0f, 1.0f);
                ring[2048 - blockSize + i] = hpf.processSample(s);
            }
            evs.clear();
            auto f = yin.detect(ring.data(), 2048);
            tracker.process(f, hopMs, p, evs, snap);
            for (const auto& e : evs) {
                if (e.kind == dubler::MidiEvent::Kind::NoteOn) noteOns.push_back(e.note);
            }
        }
        // 80 ms silence gap
        int gapBlocks = static_cast<int>(0.08 * sr / blockSize);
        for (int b = 0; b < gapBlocks; ++b) {
            std::move(ring.begin() + blockSize, ring.end(), ring.begin());
            for (int i = 0; i < blockSize; ++i) ring[2048 - blockSize + i] = hpf.processSample(0.0f);
            evs.clear();
            auto f = yin.detect(ring.data(), 2048);
            tracker.process(f, hopMs, p, evs, snap);
        }
    }
    evs.clear();
    tracker.reset(evs);
    return noteOns;
}

} // namespace

int main() {
    constexpr double sr = 44100.0;
    constexpr int win = 2048;

    // 1. Scale quantization & chord voicings (Power, Triad, Seventh)
    assert(dubler::midiToName(60) == "C4");
    assert(dubler::quantizeToScale(61.05, 0, 1, 60, 35.0) == 60);
    assert(dubler::quantizeToScale(61.60, 0, 1, 60, 35.0) == 62);
    auto p5 = dubler::buildChord(60, 0, 1, 1);
    assert((p5 == std::vector<int>{60, 67}));
    auto triad = dubler::buildChord(60, 0, 1, 2);
    assert((triad == std::vector<int>{60, 64, 67}));
    auto sev = dubler::buildChord(60, 0, 1, 3);
    assert((sev == std::vector<int>{60, 64, 67, 71}));
    std::cout << "[PASS] 1. Music theory, hysteresis & chord voicings\n";

    // 2. High-pass filter attenuates 20 Hz rumble while preserving 220 Hz voice
    dubler::BiquadHighPass hpf(75.0, sr);
    std::vector<float> rumble(44100), voice(44100);
    for (int i = 0; i < 44100; ++i) {
        rumble[i] = hpf.processSample(static_cast<float>(std::sin(2.0 * dubler::kPi * 20.0 * i / sr)));
    }
    hpf.reset();
    for (int i = 0; i < 44100; ++i) {
        voice[i] = hpf.processSample(static_cast<float>(std::sin(2.0 * dubler::kPi * 220.0 * i / sr)));
    }
    assert(dubler::rmsDbfs(rumble.data() + 22050, 22050) < -20.0f);
    assert(dubler::rmsDbfs(voice.data() + 22050, 22050) > -4.0f);
    std::cout << "[PASS] 2. Biquad high-pass filter\n";

    // 3. YIN pitch accuracy across vocal range E2..C6
    dubler::YinPitchDetector yin(sr, win);
    for (int midi : {40, 48, 55, 60, 64, 69, 76, 84}) {
        double phase = 0.0;
        double target = dubler::midiToFreq(midi);
        auto w = genVocal(target, win, sr, phase);
        auto frame = yin.detect(w.data(), win);
        assert(frame.freqHz > 0.0);
        double errCents = std::abs(1200.0 * std::log2(frame.freqHz / target));
        assert(errCents < 15.0);
        assert(frame.confidence > 0.80);
    }
    std::cout << "[PASS] 3. YIN vocal pitch accuracy (E2..C6)\n";

    // 4. End-to-end quiet dynamic mic (+12 dB gain) -> exact FL Studio MIDI melody
    dubler::EngineParams p;
    p.keyRoot = 0;
    p.scaleIndex = 1; // C Major
    p.gateDb = -42.0f;
    p.debounceMs = 25.0f;
    p.releaseMs = 35.0f;
    std::vector<int> melody{60, 62, 64, 67, 69};
    float quietAmp = 0.015f; // ~-40 dBFS raw vocal mic!
    float boost12Db = std::pow(10.0f, 12.0f / 20.0f);
    auto outMelody = runMelodyPipeline(melody, sr, 512, quietAmp, boost12Db, p);
    if (outMelody != melody) {
        std::cerr << "Quiet mic melody mismatch! Got: ";
        for (int n : outMelody) std::cerr << n << " ";
        std::cerr << "\n";
        return 1;
    }
    std::cout << "[PASS] 4. End-to-end quiet mic (+12 dB gain) -> exact MIDI melody\n";

    // 5. Chord Trigger Mode end-to-end (sing C4 -> emits C4, E4, G4)
    p.chordMode = 2; // Triad
    auto chordOut = runMelodyPipeline({60}, sr, 512, 0.4f, 1.0f, p);
    std::set<int> chordSet(chordOut.begin(), chordOut.end());
    assert((chordSet == std::set<int>{60, 64, 67}));
    p.chordMode = 0;
    std::cout << "[PASS] 5. End-to-end Chord Trigger (Triad)\n";

    // 6. Velocity modes (Fixed 100 vs Dynamic) + CC11 + Pitch Bend + Channel safety
    dubler::NoteTracker tracker;
    std::vector<dubler::MidiEvent> evs;
    dubler::TelemetrySnapshot snap;
    p.velocityMode = 3; // Fixed
    p.fixedVelocity = 104;
    p.ccMode = 1;       // Vol -> CC11
    p.bendMode = 1;     // Vibrato
    p.bendRange = 2;
    p.bendDeadzone = 5.0f;
    p.debounceMs = 20.0f;
    p.midiChannel = 0;

    dubler::PitchFrame fC4{dubler::midiToFreq(60), 0.95, -20.0f, 0.3f};
    tracker.process(fC4, 10.0f, p, evs, snap);
    for (const auto& e : evs) assert(e.kind != dubler::MidiEvent::Kind::NoteOn); // NoteOn debounced
    evs.clear();
    tracker.process(fC4, 10.0f, p, evs, snap);
    bool gotFixed104 = false;
    for (const auto& e : evs) {
        if (e.kind == dubler::MidiEvent::Kind::NoteOn && e.note == 60 && e.velocity == 104) gotFixed104 = true;
    }
    assert(gotFixed104);
    assert(snap.ccValue > 0);

    // Sharp vibrato (2 consecutive frames pass 3-frame median filter -> positive pitch bend)
    evs.clear();
    dubler::PitchFrame fSharp{dubler::midiToFreq(60.4), 0.95, -20.0f, 0.3f};
    tracker.process(fSharp, 10.0f, p, evs, snap);
    tracker.process(fSharp, 10.0f, p, evs, snap);
    bool gotPosBend = false;
    for (const auto& e : evs) {
        if (e.kind == dubler::MidiEvent::Kind::PitchWheel && e.pitch > 0) gotPosBend = true;
    }
    assert(gotPosBend);

    // Mid-note channel switch still releases note on original channel 0
    evs.clear();
    p.midiChannel = 5;
    tracker.reset(evs);
    bool releasedCh0 = false;
    for (const auto& e : evs) {
        if (e.kind == dubler::MidiEvent::Kind::NoteOff && e.channel == 0 && e.note == 60) releasedCh0 = true;
    }
    assert(releasedCh0);
    std::cout << "[PASS] 6. Velocity curves, CC11, pitch bend & channel safety\n";

    // 7. Beatbox Kick / Hi-Hat / Snare classification & NoteOff cleanup
    dubler::BeatboxDetector bb;
    bb.configure(sr);
    std::vector<int> hits;
    int drumOn = 0, drumOff = 0;
    for (int kind : {1, 3, 2, 3}) {
        auto d = genDrum(kind, sr, 4800);
        d.resize(9600, 0.0f);
        for (int pos = 0; pos + 512 <= static_cast<int>(d.size()); pos += 512) {
            evs.clear();
            int h = bb.process(d.data() + pos, 512, static_cast<float>(512.0 / sr * 1000.0), p, evs);
            if (h > 0) hits.push_back(h);
            for (const auto& e : evs) {
                if (e.kind == dubler::MidiEvent::Kind::NoteOn) ++drumOn;
                if (e.kind == dubler::MidiEvent::Kind::NoteOff) ++drumOff;
            }
        }
    }
    evs.clear();
    bb.reset(evs);
    for (const auto& e : evs) if (e.kind == dubler::MidiEvent::Kind::NoteOff) ++drumOff;
    assert((hits == std::vector<int>{1, 3, 2, 3}));
    assert(drumOn == 4 && drumOff == 4); // zero stuck drum notes!
    std::cout << "[PASS] 7. Beatbox Kick/HiHat/Snare classification & zero stuck notes\n";

    std::cout << "\nALL 7 END-TO-END C++ DSP TESTS PASSED!\n";
    return 0;
}
