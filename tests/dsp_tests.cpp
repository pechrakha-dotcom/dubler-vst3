#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>

#include "dsp/DspCore.h"

namespace {

std::vector<float> genVocal(double freqHz, int n, double sr, double& phase, float amp = 0.45f) {
    std::vector<float> out(n);
    double omega = 2.0 * dubler::kPi * freqHz;
    for (int i = 0; i < n; ++i) {
        double p = phase + omega * (static_cast<double>(i) / sr);
        out[i] = amp * static_cast<float>(0.55 * std::sin(p) + 0.28 * std::sin(2.0 * p) + 0.12 * std::sin(3.0 * p) + 0.05 * std::sin(4.0 * p));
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
        } else if (kind == 2) { // SNARE (mid-body 220 Hz + band-limited 500-2200 Hz noise)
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

} // namespace

int main() {
    constexpr double sr = 44100.0;
    constexpr int win = 2048;

    // 1. Scale quantization & chord voicings
    assert(dubler::midiToName(60) == "C4");
    assert(dubler::quantizeToScale(61.05, 0, 1, 60, 35.0) == 60); // hysteresis holds C4
    assert(dubler::quantizeToScale(61.60, 0, 1, 60, 35.0) == 62); // clearly moves to D4
    auto triad = dubler::buildChord(60, 0, 1, 2);
    assert(triad.size() == 3 && triad[0] == 60 && triad[1] == 64 && triad[2] == 67);
    std::cout << "[PASS] Music theory & chord voicings\n";

    // 2. High-pass filter attenuates 20 Hz rumble while passing 220 Hz voice
    dubler::BiquadHighPass hpf(75.0, sr);
    std::vector<float> rumble(44100), voice(44100);
    for (int i = 0; i < 44100; ++i) {
        double t = i / sr;
        rumble[i] = hpf.processSample(static_cast<float>(std::sin(2.0 * dubler::kPi * 20.0 * t)));
    }
    hpf.reset();
    for (int i = 0; i < 44100; ++i) {
        double t = i / sr;
        voice[i] = hpf.processSample(static_cast<float>(std::sin(2.0 * dubler::kPi * 220.0 * t)));
    }
    assert(dubler::rmsDbfs(rumble.data() + 22050, 22050) < -20.0f);
    assert(dubler::rmsDbfs(voice.data() + 22050, 22050) > -4.0f);
    std::cout << "[PASS] Biquad high-pass filter\n";

    // 3. YIN pitch accuracy across vocal range E2..C6
    dubler::YinPitchDetector yin(sr, win);
    for (int midi : {40, 48, 55, 60, 64, 69, 76, 84}) {
        double phase = 0.0;
        double target = dubler::midiToFreq(midi);
        auto w = genVocal(target, win, sr, phase);
        auto frame = yin.detect(w.data(), win);
        assert(frame.freqHz > 0.0);
        double errCents = std::abs(1200.0 * std::log2(frame.freqHz / target));
        if (errCents >= 15.0) {
            std::cerr << "YIN err for MIDI " << midi << ": " << errCents << " cents\n";
            return 1;
        }
        assert(frame.confidence > 0.80);
    }
    std::cout << "[PASS] YIN vocal pitch accuracy (E2..C6)\n";

    // 4. NoteTracker debounce, pitch bend & channel-change safety
    dubler::NoteTracker tracker;
    dubler::EngineParams p;
    p.midiChannel = 0;
    p.debounceMs = 20.0f;
    p.bendMode = 1;
    p.bendRange = 2;
    p.bendDeadzone = 5.0f;
    std::vector<dubler::MidiEvent> evs;
    dubler::TelemetrySnapshot snap;

    dubler::PitchFrame fC4{dubler::midiToFreq(60), 0.95, -20.0f, 0.3f};
    tracker.process(fC4, 10.0f, p, evs, snap);
    assert(evs.empty()); // debounced
    tracker.process(fC4, 10.0f, p, evs, snap);
    assert(evs.size() == 1 && evs[0].kind == dubler::MidiEvent::Kind::NoteOn && evs[0].note == 60);

    evs.clear();
    p.midiChannel = 4; // switch channel mid-note
    tracker.reset(evs);
    bool foundOffOnCh0 = false;
    for (const auto& e : evs) {
        if (e.kind == dubler::MidiEvent::Kind::NoteOff && e.channel == 0 && e.note == 60) foundOffOnCh0 = true;
    }
    assert(foundOffOnCh0);
    std::cout << "[PASS] NoteTracker debounce & channel-change safety\n";

    // 5. Beatbox detector classification (Kick / Hi-Hat / Snare)
    dubler::BeatboxDetector bb;
    bb.configure(sr);
    std::vector<int> hits;
    for (int kind : {1, 3, 2, 3}) {
        auto d = genDrum(kind, sr, 4800);
        d.resize(9600, 0.0f);
        for (int pos = 0; pos + 512 <= static_cast<int>(d.size()); pos += 512) {
            evs.clear();
            int h = bb.process(d.data() + pos, 512, static_cast<float>(512.0 / sr * 1000.0), p, evs);
            if (h > 0) hits.push_back(h);
        }
    }
    if (hits.size() != 4 || hits[0] != 1 || hits[1] != 3 || hits[2] != 2 || hits[3] != 3) {
        std::cerr << "Beatbox hits mismatch: ";
        for (int h : hits) std::cerr << h << " ";
        std::cerr << "\n";
        return 1;
    }
    std::cout << "[PASS] Beatbox Kick/HiHat/Snare classification\n";

    std::cout << "\nALL C++ DSP TESTS PASSED!\n";
    return 0;
}
