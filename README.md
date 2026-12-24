# DublerVox VST3 — Live Pitch-to-MIDI & Note Wheel Pro (FL Studio)

**DublerVox** គឺជា **VST3 Plugin (Audio FX → MIDI Out)** បង្កើតដោយ **C++20 + JUCE 8** ដែលមាន UI **Note Wheel Pro** និងផ្ទាំង **Settings** បែប Obsidian + Amber Gold — បំប្លែងសំឡេងពី Microphone ទៅជា **MIDI លើ FL Studio Pattern / Piano Roll**!

---

## ✨ មុខងារទាំងអស់ (Verified 100%)

- **Note Wheel Pro UI**: កង់ណោត 12-tone (active amber gold `#F0B35A`, chord ring, scale dim/bright, ចុចលើណោតណាមួយដើម្បីកំណត់ Key Root!), ណោតធំ (`A3`), `Hz`, Cents tuning bar, និង **`Beatbox` center readout** (`KICK` / `SNARE` / `HI-HAT`)។
- **Top Studio Bar**: `Preset` switcher (5 presets), **`Undo`** (APVTS UndoManager + enable/disable state), **`Bypass`** (audio pass-through), **`Panic`** (All Notes Off + bend reset + clear telemetry), **`Settings`**, live latency readout (`ms`), **`● LIVE / PAUSED`**។
- **Left INPUT Panel**: Channel (`Auto L/R` មិនបាត់ `-6 dB`, `Mono 1 L`, `Mono 2 R`, `Sum L+R`), live `Level` meter, `Input Gain` (`-12..+24 dB`), `Noise Gate`, **`Sensitivity`** (drag ស្ដាំ = ចាប់ងាយជាងមុន!), `Smoothing` (`ms`), និង Beatbox `Mode` + clickable flashing `K #36` / `S #38` / `H #42` pads។
- **Right MELODY / MIDI Panel**: `Key`, `Scale` (12 scales), `Octave` (`-3..+3`), `Pitch Bend` (`Off`/`Vibrato`/`Free`), `Velocity` (`Dynamic`/`Soft`/`Hard`/`Fixed`), `Chords` (`Off`/`Power 5th`/`Triad`/`Seventh`), `MIDI Out` (`Port 1 · Ch 1..16`)។
- **Bottom Piano-Roll Strip**: **`● REC MIDI`** ថតទាំង Melody & Beatbox ផ្ទាល់ → Live scrolling colored bars → **`↓ Drag MIDI`** (អូសទម្លាក់ចូល **FL Studio Piano Roll** ផ្ទាល់ ឬចុច Save `.mid`!)។
- **Settings View (`⚙ Settings`)**: 6 cards — `AUDIO INPUT` (មាន **Calibrate noise**!), `MIDI OUTPUT` (`Drum Ch`, `Bend range`, `CC11/CC1/CC74`, `Legato`), `NOTE DETECTION` (`Vocal range`, `Min confidence`, `Min note length`, `Drum Sens`), `PRESETS` (`Save · Load · Reset`), `STATUS MESSAGES` (`No signal`, `Clipping`, `FL MIDI route`, `L/R dB`), `GENERAL` (`Mode`, `Theme Dark/Midnight`, **`Setup guide ->`**, **`Test C4`**)។

---

## 🎤→🎹 របៀបភ្ជាប់ពី Microphone ទៅ MIDI លើ FL Studio Pattern

### ជំហាន A — សំឡេងចូលតាម Microphone
1. Copy **`DublerVox.vst3`** ទៅ `C:\Program Files\Common Files\VST3\`
2. ក្នុង FL Studio → `Options → Manage plugins → Find installed plugins` → ធីកផ្កាយ **`DublerVox`**។
3. `Options → Audio settings → Device` = **`FL Studio ASIO`** (ឬ `ASIO4ALL`) → ចុច **`Show ASIO panel`** → `Input` = Microphone។
4. ពិនិត្យ **Windows Settings → Privacy & security → Microphone** → បើក **`Let desktop apps access your microphone`**។
5. ដាក់ **`DublerVox`** លើ **Mixer Track** (មិនមែន Channel Rack!) → ជ្រើស Input dropdown ខាងលើស្ដាំ (`In 1` / Mic)។
6. ពិនិត្យ `L / R dB` ក្នុង DublerVox — បើខ្សោយ សូមទាញ **`Input Gain`** ឡើង (`+6..+18 dB`) ឬចុច **`Settings → Calibrate noise`**។

### ជំហាន B — ចេញជា MIDI លើ FL Studio Pattern / Piano Roll (មាន 3 វិធី!)
1. **វិធីល្អបំផុត — ចុចប៊ូតុង Record ក្រហមរបស់ FL Studio ផ្ទាល់ (`DublerVox.exe` + `loopMIDI`)!**
   - បើក **loopMIDI** នៅលើ Windows → បង្កើត port ឈ្មោះ **`DublerMIDI`**។
   - បើក **`DublerVox.exe`** (Standalone ជាមួយ UI Note Wheel Pro!) → ចុច `Options → Audio/MIDI Settings` ខាងលើជ្រើស **Microphone** (`128/256 samples`) → ក្នុង **`Settings → MIDI OUTPUT → loopMIDI Port`** ជ្រើស **`DublerMIDI`** (វា Auto-connect ដោយស្វ័យប្រវត្តិ!)។
   - ក្នុង **FL Studio**: ចុច **`F10` (MIDI Settings)** → ផ្នែក **Input** → ជ្រើស **`DublerMIDI`** → ចុច **Enable**។
   - ជ្រើស Synth/Piano/FPC → ចុច **ប៊ូតុង Record ក្រហម** ក្នុង FL Studio → Play → ច្រៀង/Beatbox → **ណោតរត់គូរចូល Piano Roll លើ Pattern Real-Time ភ្លាមៗ!**
   - *(ចំណាំ៖ **`DublerVox.vst3`** ក៏មាន **`loopMIDI Port`** ដូចគ្នានេះដែរ!)*
2. **វិធី Drag & Drop — `REC MIDI` → `↓ Drag MIDI` (`DublerVox.vst3`)**
   - ចុច **`● REC MIDI`** → ច្រៀង/Beatbox → ចុច **`STOP REC`** → អូស **`↓ Drag MIDI`** (ឬចុច Save `.mid`) ទម្លាក់ផ្ទាល់ចូល **FL Studio Pattern / Piano Roll**!
3. **វិធី Live លើ VST3 — `Burn MIDI to`**
   - `DublerVox` **Gear Icon → Settings → `MIDI Output Port = 1`**
   - Synth / Piano / FPC **Gear Icon → Settings → `MIDI Input Port = 1`**
   - Right-click លើ Synth ក្នុង Channel Rack → **`Burn MIDI to → Current pattern`**!

---

## 🛠️ Build & Test

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target DublerVox_VST3 dubler_dsp_tests --parallel
./build/dubler_dsp_tests
```
Windows: ចុចពីរដងលើ [`build_windows.bat`](build_windows.bat) ឬទាញយក **`DublerVox-VST3-Windows`** ពី GitHub Actions!
