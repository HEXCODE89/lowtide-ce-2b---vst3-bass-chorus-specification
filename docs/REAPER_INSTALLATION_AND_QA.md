# LowTide CE-2B — REAPER 7.x Installation & QA Guide

## 1. Installing the VST3 Bundle

After building locally (or downloading the artifact from GitHub Actions):

| OS | Destination VST3 Folder |
| :--- | :--- |
| **Windows (x64)** | `C:\Program Files\Common Files\VST3\LowTide CE-2B.vst3` |
| **macOS (Universal)** | `~/Library/Audio/Plug-Ins/VST3/LowTide CE-2B.vst3` (or `/Library/Audio/Plug-Ins/VST3/`) |
| **Linux (x64)** | `~/.vst3/LowTide CE-2B.vst3` |

In **REAPER 7.x**:
1. Open **Options → Preferences → Plug-ins → VST**.
2. Click **Re-scan → Re-scan VST paths for new/modified plug-ins**.
3. Insert **VST3: LowTide CE-2B (HGTech Audio)** on a bass track (Mono or Stereo).

---

## 2. REAPER 7.x Host Integration Features

- **Native 64-Bit Double Precision (`kSample64`):** `LowTideCE2BProcessor` implements `processBlock(AudioBuffer<double>&)` natively, matching REAPER's 64-bit internal floating-point mix engine without 32-bit truncation.
- **Bidirectional Bypass (`kIsBypass`):** Clicking REAPER's FX window bypass checkbox or automating Track FX Bypass toggles the physical pedal footswitch and red `CHECK` LED with a clickless 10 ms crossfade.
- **Zero-Latency Tracking:** Reports `0` samples latency (`getLatencySamples() == 0`) for direct live bass monitoring.
- **TCP / MCP Embedded Controls:**
  1. Touch **E. Level**, **Rate**, **Depth**, or **Low Crossover** in the plugin UI.
  2. Click **Param → Show in track controls** in the REAPER FX window header to pin mini-knobs directly onto the Track Control Panel (TCP) and Mixer Control Panel (MCP).

---

## 3. Verification & QA Matrix

Run the automated C++20 DSP test suite via `ctest` (verifies `QA-01` through `QA-04`), and confirm `QA-05` inside REAPER:

| Test ID | Category | Verification Procedure | Target |
| :--- | :--- | :--- | :--- |
| `QA-01` | Low-End Phase Integrity | Mono-sum Output A + Output B on 41.2 Hz E1 / 30.9 Hz B0 test tone at 100% wet | `< 0.05 dB` cancellation, L/R correlation `> +0.985` |
| `QA-02` | Dry Calibration & Bypass Null | E. Level = `0%` (LR4 all-pass flat magnitude) & Bypassed null at 48 kHz / 96 kHz | Flat within `±0.01 dB`; bypass residual `< -120 dBFS` |
| `QA-03` | Automation & Smoothing | Square-wave automation across 32..2048 buffer sizes | Zero zipper noise, zero clicks, zero NaNs/Infs |
| `QA-04` | 64-Bit Parity & CPU | Double vs Float parity + 24 stereo instances in REAPER Performance Meter | `< 0.55%` single-core CPU, 0 heap allocs, 0 samples latency |
| `QA-05` | HiDPI & Window Scaling | Drag bottom-right resize corner (`440×760` to `880×1520`) at 100%/150%/200% DPI | Crisp vector rendering, locked aspect ratio, synced TCP/MCP |
