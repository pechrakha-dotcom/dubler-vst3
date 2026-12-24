# DublerPy VST3 — Direct Live Pitch-to-MIDI & Beatbox Plugin (FL Studio)

**DublerPy VST3** គឺជា **VST3 Plugin (Audio FX → MIDI Out)** បង្កើតដោយ **C++20 + JUCE 8** ដែលអាចដាក់ **ផ្ទាល់នៅក្នុង FL Studio Mixer** — **មិនបាច់ប្រើ `loopMIDI` ទៀតទេ!**

---

## ✨ មុខងារសំខាន់ៗ

- **Direct MIDI Output** (`NEEDS_MIDI_OUTPUT TRUE`): បញ្ជូន MIDI ពី Mic Mixer Track ទៅ Synth / Piano / **FPC** ក្នុង FL Studio ដោយផ្ទាល់។
- **Low-Latency YIN Pitch Detector** (Vocal-tuned `65–1100 Hz / C2–C#6`) + High-Pass Filter (`75 Hz`)។
- **Key Lock & Scale Quantization** (`12 scales`: Chromatic, Major, Minor, Pentatonic, Blues, Dorian, ...) + hysteresis ការពារណោតញ័រ។
- **Chord Trigger** (`Off`, `Power (5th)`, `Triad`, `Seventh`)។
- **Live Pitch Bend** (`Off`, `Vibrato`, `Free` ±2 / ±12 / ±24) & **Expression CC** (`CC11`, `CC1`, `CC74 Vowel`)។
- **Zero-FFT Fast Beatbox Drum Trigger** (`KICK #36`, `SNARE #38`, `HI-HAT #42` លើ **Channel 10 / FPC**) — អាចចុច Pad ផ្ទាល់ដោយ Mouse ផងដែរ!
- **Dry Monitor Toggle**: Default = **បិទ Dry Mic** ដើម្បីឱ្យឮតែសំឡេង Synth/FPC មិនបែក echo ពីសំឡេងផ្ទាល់។
- **FL Studio Automation & `.flp` Preset Save/Restore** (APVTS)។
- **C++20 Headless Unit Tests** ([tests/dsp_tests.cpp](tests/dsp_tests.cpp))។

---

## 🎹 របៀបដំឡើង និងប្រើក្នុង FL Studio (មិនបាច់ប្រើ loopMIDI!)

1. Copy ថត **`DublerPy.vst3`** ទៅ៖
   - **Windows**: `C:\Program Files\Common Files\VST3\`
   - **macOS**: `~/Library/Audio/Plug-Ins/VST3/`
   - **Linux**: `~/.vst3/`
2. បើក **FL Studio** → `Options → Manage plugins` → ចុច **`Find installed plugins`** → ធីកផ្កាយ `DublerPy`។
3. ដាក់ **`DublerPy`** នៅលើ **Mixer Track របស់ Microphone** (ជ្រើស Mic Input នៅខាងលើស្ដាំ Mixer)។
4. ចុច **Gear Icon (VST Wrapper Settings)** លើផ្ទាំង DublerPy → ផ្ទាំង **Settings** → កំណត់ **`MIDI Output Port = 1`**។
5. លើ **Synth / Piano / FPC** ដែលចង់លេង → ចុច Gear Icon → **Settings** → កំណត់ **`MIDI Input Port = 1`**។
6. *(សូមពាក់កាស!)* ច្រៀង/Hum ឬ Beatbox ហើយចុច **`Test C4`** ឬ **`PANIC`** ដើម្បីសាកល្បង!

---

## 🛠️ របៀប Build `.vst3` សម្រាប់ Windows

### ជម្រើសទី 1 — នៅលើ Windows (Visual Studio + CMake)
1. ដំឡើង **CMake** និង **Visual Studio 2022 Build Tools** (`Desktop development with C++`)។
2. ចុចពីរដងលើ [`build_windows.bat`](build_windows.bat)។
3. File **`DublerPy.vst3`** នឹងចេញនៅ៖
   ```text
   build\DublerPy_artefacts\Release\VST3\DublerPy.vst3
   ```

### ជម្រើសទី 2 — Auto Build លើ GitHub Actions (មិនបាច់ដំឡើង Visual Studio!)
1. Push ថត `dubler_vst3` ទៅ GitHub Repository របស់អ្នក។
2. Workflow [`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml) នឹង compile ស្វ័យប្រវត្តិទាំង **Windows**, **macOS**, និង **Linux**!
3. ចូលផ្ទាំង **Actions** → ទាញយក **`DublerPy-VST3-Windows`** artifact រួច Copy `DublerPy.vst3` ចូល `C:\Program Files\Common Files\VST3\`។

### Build & Test លើ Linux
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target DublerPy_VST3 dubler_dsp_tests --parallel
./build/dubler_dsp_tests
```

---

## 📂 រចនាសម្ព័ន្ធគម្រោង

```text
dubler_vst3/
├── CMakeLists.txt                   # JUCE 8.0.4 FetchContent + VST3/Standalone + Tests
├── build_windows.bat                # Windows 1-click MSVC build script
├── .github/workflows/build-vst3.yml # Cloud auto-build (Win/macOS/Linux .vst3)
├── src/
│   ├── dsp/DspCore.h                # Pure C++20 HPF, YIN, Theory, Tracker & Beatbox
│   ├── PluginProcessor.h / .cpp     # JUCE Audio FX -> MIDI Out processor & APVTS
│   └── PluginEditor.h / .cpp        # Dark studio UI, scope, piano & drum pads
└── tests/
    └── dsp_tests.cpp                # Zero-dependency C++20 DSP unit tests
```
