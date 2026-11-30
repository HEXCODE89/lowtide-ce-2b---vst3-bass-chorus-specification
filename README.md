Import Reapack to Reaper:https://raw.githubusercontent.com/HEXCODE89/lowtide-ce-2b---vst3-bass-chorus-specification/main/index.xml

# LowTide CE-2B — VST3 Bass Chorus Plugin & Specification

**LowTide CE-2B** is a zero-latency, 64-bit (`kSample64`) C++20 / JUCE 8 **VST3 Bass Chorus** plugin engineered for **Cockos REAPER 7.x**, modeled after the vintage Boss Bass Chorus (`CE-2B` / `CEB-3` lineage, MN3007 1024-stage Analog BBD).

This repository contains **both**:
1. **The complete C++20 / JUCE 8 VST3 plugin source, CMake build system, C++ DSP QA test suite, REAPER presets, and cross-platform GitHub Actions CI.**
2. **The interactive Web Audio / React photorealistic stompbox prototype and engineering specification viewer** (`src/`).

---

## Core DSP & Plugin Architecture

- **Phase-Coherent 24 dB/oct Linkwitz-Riley (LR4) Crossover:** Two cascaded 2nd-order Butterworth TPT State-Variable Filters ($Q = 1/\sqrt{2}$) split the bass signal at `120 Hz` (adjustable `60–280 Hz`). Sub-bass fundamentals remain untouched, unmodulated, and 100% mono-coherent.
- **MN3007 1024-Stage Analog BBD Emulation:**
  - NE570 compander & JFET asymmetric harmonic warmth + 12 Hz DC blocker (high band only)
  - 4-point 3rd-order Hermite fractional delay line (`6.8 ms ± 0.35..4.80 ms`)
  - Boss capacitor-rounded triangle LFO (`0.15 Hz – 6.00 Hz`, 40:1 exponential taper)
  - Clock-coupled 4th-order Butterworth reconstruction LPF (`3.7 kHz – 5.1 kHz` dynamic tracking)
- **Hardware-Accurate Stereo Widening Matrix:** `Output A = LowMono + HighDry + (E.Level × +HighWet)`, `Output B = LowMono + HighDry + (E.Level × -HighWet)`, with mono-sum check toggle.
- **REAPER 7.x Native Integration:** 64-bit `double` (`kSample64`) & 32-bit `float` `processBlock`, `0` samples latency, bidirectional `kIsBypass` footswitch sync, versioned XML state persistence, and 6 factory presets.
- **Photorealistic Vector Stompbox GUI:** Scalable `440 × 760` (`100%–200%` HiDPI) anodized metallic bronze-brown enclosure, 24-flute ribbed obsidian knobs with brushed-aluminum caps, recessed optical-bloom red `CHECK` LED with LFO rail breathing, and spring-loaded hinged rubber foot treadle.

---

## Repository Structure

```text
├── CMakeLists.txt                       # Root CMake build (VST3, Standalone, AU, DSP QA Tests)
├── CMakePresets.json                    # Windows MSVC, macOS Universal, Linux Ninja presets
├── .github/workflows/build-vst3.yml     # Cross-platform CI building .vst3 artifacts + ctest
├── plugin/
│   ├── Source/
│   │   ├── PluginParameters.h           # VST3 parameter IDs, tapers, formatters, 6 factory presets
│   │   ├── PluginProcessor.h/.cpp       # 64-bit/32-bit AudioProcessor, kIsBypass, XML state
│   │   ├── PluginEditor.h/.cpp          # HiDPI vector stompbox editor (440x760 -> 880x1520)
│   │   ├── DSP/
│   │   │   ├── LinkwitzRiley4.h         # TPT Butterworth SVF, LR4 crossover, 4th-order LPF
│   │   │   ├── MN3007BBD.h              # Hermite BBD delay, rounded triangle LFO, NE570 warmth
│   │   │   └── LowTideChorusDSP.h       # Complete lock-free templated DSP engine
│   │   └── UI/
│   │       ├── StompboxLookAndFeel.h    # Custom Boss 24-flute knob vector renderer
│   │       └── StompboxComponents.h     # StompboxKnob, CheckLedComponent, FootswitchTreadle
│   └── Tests/
│       └── DSPTests.cpp                 # Automated C++20 QA suite (QA-01 through QA-04)
├── presets/
│   └── LowTide_CE-2B_Factory.RPL        # REAPER 7.x factory preset library reference
├── scripts/
│   ├── build-windows.ps1                # One-command Windows x64 MSVC build & VST3 installer
│   └── build-unix.sh                    # One-command macOS Universal / Linux x64 build & installer
├── docs/
│   └── REAPER_INSTALLATION_AND_QA.md    # REAPER 7.x setup, TCP/MCP controls, and QA guide
└── src/                                 # Interactive Web Audio / React prototype & spec viewer
```

---

## Installing via ReaPack (REAPER 7.x)

1. In REAPER, open **Extensions → ReaPack → Import repositories...**
2. Paste this repository's index URL and click **OK**:
   ```text
   https://raw.githubusercontent.com/HEXCODE89/lowtide-ce-2b---vst3-bass-chorus-specification/main/index.xml
   ```
3. Open **Extensions → ReaPack → Browse packages...**, search for **LowTide CE-2B**, right-click → **Install**, and click **Apply**.
4. Restart REAPER (or click **Re-scan** in **Preferences → Plug-ins → VST**) and insert **VST3: LowTide CE-2B (HGTech Audio)**.

> **Releasing a new version for ReaPack:** Tag and push `git tag v1.0.0 && git push origin v1.0.0`. The GitHub Actions workflow automatically builds Windows x64, macOS Universal, and Linux x64 binaries and publishes them to the matching GitHub Release referenced by [`Effects/LowTide CE-2B.ext`](Effects/LowTide%20CE-2B.ext) and [`index.xml`](index.xml).

---

## Building the VST3 Plugin

### Prerequisites
- **CMake 3.22+**
- **C++20 Compiler:** Visual Studio 2022 (Windows), Xcode 15+ (macOS), or GCC 12+ / Clang 15+ + Ninja (Linux)
- **JUCE 8:** Automatically fetched by CMake via `FetchContent` (or pass `-DJUCE_DIR=/path/to/JUCE` to use a local checkout).

### Windows (PowerShell)
```powershell
.\scripts\build-windows.ps1 -Install
```
Or manually via CMake Presets:
```powershell
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release --parallel
ctest --preset windows-msvc-release --output-on-failure
```

### macOS (Universal arm64 + x86_64) & Linux (x64)
```bash
chmod +x scripts/build-unix.sh
./scripts/build-unix.sh --install
```

### Automated Cloud Builds (GitHub Actions)
Push this repository to GitHub and the included [`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml) workflow automatically builds signed-ready `.vst3` bundles for **Windows x64**, **macOS Universal**, and **Linux x64**, runs `LowTideCE2B_Tests`, and publishes downloadable VST3 artifacts.

---

## Running the Interactive Web Prototype

```bash
npm install
npm run dev
```

---

## License

MIT License — see [LICENSE](LICENSE).
