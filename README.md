# DublerVox VST3 — Live Pitch-to-MIDI & Note Wheel Pro (FL Studio)

**DublerVox** គឺជា **VST3 Plugin (Audio FX → MIDI Out)** បង្កើតដោយ **C++20 + JUCE 8** ដែលមាន UI **Note Wheel Pro** និងផ្ទាំង **Settings** បែប Obsidian + Amber Gold។

---

## ✨ មុខងារសំខាន់ៗ

- **Note Wheel Pro UI**: កង់ណោត 12-tone (chromatic) បង្ហាញណោតកំពុងច្រៀងពណ៌មាស Amber Gold (`#F0B35A`), ណោតក្នុង Scale ភ្លឺ, ណោតក្រៅ Scale ស្រអាប់ + ការបង្ហាញណោតធំៗ (`A3`), `Hz`, និង Cents tuning bar។
- **Top Studio Bar**: `Preset` switcher (`Default Melody`, `Lead Key Lock`, `Chord Triad`, `Beatbox FPC`, `Wide Vibrato`), `Undo`, `Bypass`, `Panic`, `Settings`, Latency readout (`ms`), និងប៊ូតុង **`● LIVE`**។
- **Left INPUT Panel**: Channel (`Auto`, `In 1 L`, `In 2 R`, `Sum L+R`), live `Level` dB meter, `Input Gain` (`-12..+24 dB`), `Noise Gate`, `Sensitivity`, `Smoothing`, និង Beatbox Mode + K/S/H pads។
- **Right MELODY / MIDI Panel**: `Key`, `Scale` (12 scales), `Octave`, `Pitch Bend`, `Velocity`, `Chords`, `MIDI Out (Port / Ch)`។
- **Bottom Piano-Roll Strip**: **`● REC MIDI`** ថត MIDI ផ្ទាល់ → Live scrolling amber MIDI bars → **`↓ Drag MIDI`** export `.mid` ទៅ **FL Studio Piano Roll**!
- **Settings View (`⚙ Settings`)**: 6 cards — `AUDIO INPUT` (មាន **Calibrate noise**!), `MIDI OUTPUT`, `NOTE DETECTION` (Vocal range!), `PRESETS` (`Save · Load · Reset`), `STATUS MESSAGES` (`No signal`, `Clipping`, `Ready`), `GENERAL` (`Theme`, `Setup guide →`)។

---

## 🎹 របៀបប្រើក្នុង FL Studio (មិនបាច់ប្រើ loopMIDI!)

1. Copy **`DublerVox.vst3`** ទៅ `C:\Program Files\Common Files\VST3\`
2. ក្នុង FL Studio → `Options → Manage plugins → Find installed plugins` → ធីកផ្កាយ **`DublerVox`**។
3. `Options → Audio settings → Device` = **`FL Studio ASIO`** (ឬ `ASIO4ALL`) → Input = Microphone របស់អ្នក។
4. ដាក់ **`DublerVox`** លើ **Microphone Mixer Track** (មិនមែន Channel Rack ទេ!) → ជ្រើស Input dropdown (`In 1` / Mic)។
5. `DublerVox` **Gear Icon → Settings → `MIDI Output Port = 1`**
6. Synth / Piano / FPC **Gear Icon → Settings → `MIDI Input Port = 1`** → ពាក់កាស ហើយច្រៀង/Beatbox!
7. បើ Windows បិទ Mic៖ `Windows Settings → Privacy & security → Microphone` → បើក **`Let desktop apps access your microphone`**។

---

## 🛠️ Build & Test

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target DublerVox_VST3 dubler_dsp_tests --parallel
./build/dubler_dsp_tests
```
Windows: ចុចពីរដងលើ [`build_windows.bat`](build_windows.bat) ឬទាញយក **`DublerVox-VST3-Windows`** ពីផ្ទាំង GitHub Actions!
