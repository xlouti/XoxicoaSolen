# Xoxicoa Solen v1.0.0 (Stage 6) — Automated Verification & Benchmark Report

Run on Linux x86_64 headless test harness (Intel Xeon 8-core build server — **not** Michael's Early 2015 Intel MacBook Air; macOS Universal `arm64 + x86_64`, `minos 10.15`, weak `_os_workgroup`, `auval`, and `pluginval` strictness 10 verified separately on GitHub Actions `macos-15-intel`). **Not tested in FL Studio.**

---

## 1. CPU & Memory Optimization (BEFORE v0.5.0 vs. AFTER v1.0.0)

**Optimizations applied (zero audio-thread heap allocations or locks):**
- 4096-point L1-resident linear-interpolated sine/cosine LUT (`FastSinLUT`, < 3e-7 / -130 dB error), IEEE-754 degree-4 minimax `fastExp2f`, `[7/6]` Pade `fastTanhf`, and `fastTanPiF`.
- Per-voice cached ADSR, PunchEnv, Pitch Glide, and mono-low Side-HPF exponential coefficients.
- Per-voice cached `baseFreq`, Osc 1–3 pitch ratios, unison detune ratios & pan gains, and sub-oscillator bypass when sub level is 0.
- Shared & cached filter `g = tan(pi * fc / sr)` across L/R channels and 2x oversampling sub-sample pairs.
- Cached per-grain stereo pan gains on spawn in Granular mode and fast math in Distortion, Chorus, Phaser, and Compressor.
- Polyphony expanded from 12 to **16 voices**.

**Measured on Linux Xeon build server (8 voices @ 44.1 kHz, 256-sample blocks; NOT measured on a 2015 MacBook Air):**

| Workload | BEFORE HQ | AFTER HQ | HQ Savings | BEFORE Eco | AFTER Eco | Eco Savings |
|---|---:|---:|---:|---:|---:|---:|
| Stage 2 (8v, 1x uni, Split-Fold) | 13.02% | **9.53%** | **-26.8%** | 8.91% | **6.02%** | **-32.4%** |
| Stage 3 (8v, 3x uni, CustomWT+LFO+Macros) | 16.78% | **14.30%** | **-14.8%** | 12.30% | **10.01%** | **-18.6%** |
| Stage 4 (8v, Osc1+Osc2+Chorus+Reverb) | 18.63% | **11.21%** | **-39.8%** | 14.63% | **7.89%** | **-46.1%** |
| Stage 5 (Preset #36 Glokk Fang Saw, Mono) | 4.24% | **2.95%** | **-30.4%** | 3.38% | **2.35%** | **-30.5%** |
| Osc Mode: Wavetable (8v, 3x uni) | 19.77% | **11.22%** | **-43.2%** | 12.57% | **8.13%** | **-35.3%** |
| Osc Mode: FM (8v, 3x uni) | 16.30% | **9.53%** | **-41.5%** | 11.97% | **6.27%** | **-47.6%** |
| Osc Mode: Granular (8v) | 13.46% | **9.26%** | **-31.2%** | 8.91% | **6.05%** | **-32.1%** |
| Osc Mode: Sample (8v, 3x uni) | 12.68% | **8.82%** | **-30.4%** | 8.20% | **5.51%** | **-32.8%** |
| Osc Mode: Physical Modeling (8v) | 12.21% | **8.27%** | **-32.3%** | 7.85% | **5.12%** | **-34.8%** |
| Full 7-FX Rack (8v, all 7 FX ON) | 17.83% | **12.03%** | **-32.5%** | 13.58% | **8.87%** | **-34.7%** |

- **Peak RSS Memory:** Standalone benchmark harness BEFORE **30.48 MB** -> AFTER **31.54 MB** (includes 16-voice pool & 16 KB LUT); Stage 2 multi-instance + FFT suite BEFORE **44.5 MB** -> AFTER **43.1 MB**.

---

## 2. Stage 6 Comprehensive Stress & Verification Suite (`SolenStage6Tests`: **17 / 17 PASS**)

1. **Persistent Factory Preset Favorites:** **PASS** — Atomic JSON save/load verified across separate plugin instances using a hermetic temp file override.
2. **Variable Buffer Sizes (1, 7, 13, 32, 64, 128, 256, 333, 512, 1024 + FL-Studio-style Random 1..512):** **PASS** — `maxDiff = 0.00e+00`, `randBlkDiff = 0.00e+00`, 0 NaN/Inf, 0 clicks, 0 tempo-sync LFO/Delay drift (works without "Use fixed size buffers").
3. **Multi Sample Rates (`44.1`, `48`, `88.2`, `96 kHz`):** **PASS**
   - Tuning accuracy across C2–C6: **0.000 cents** worst error
   - Worst-case saw aliasing (Classic Saw & Rage Saw, C3–C7): **-92.4 dBc** (PASS <= -80 dBc)
   - Click-free parameter smoothing (200 Hz <-> 14 kHz cutoff step): max sample jump **0.236**, 0 NaN/Inf
   - Preset recall across all 4 sample rates: **PASS**
4. **Multi-Version State Recall into `v1.0.0`:** **ALL PASS**
   - `v0.1.0` (`v0_1_0_state.bin`, schema 1): **corr = 0.9802**, **RMS delta = -1.22 dB** (expected Stage 1 PolyBLEP -> Stage 2 mipmapped saw upgrade)
   - `v0.2.0` (schema 2): **corr = 1.000000**, **delta = 0.000000 dB**
   - `v0.3.0` (schema 3 + generated WT): **corr = 1.000000**, **delta = 0.000000 dB**
   - `v0.4.0` (schema 4 + Hand Wave + Mod Matrix + FX order): **corr = 1.000000**, **delta = 0.000000 dB**
   - `v0.5.0` (`v0_5_0_state.bin`, captured pre-Stage 6 optimization + custom WT): **corr = 1.000000**, **delta = 0.0000 dB**
5. **Offline Export vs. Real-Time Determinism (Random Lock ON):** **PASS** — `repeatDiff = 0.00e+00`, `chunkDiff = 0.00e+00` across repeated renders and different block-size chunkings.
6. **Torture / Stability Tests:** **ALL PASS**
   - Rapid overlapping 808 legato/glide notes: **PASS** (0 clicks, 0 NaN)
   - Sustain pedal (CC64) + note-off edge case: **PASS** (`heldRms = 0.10905`, `postPedalRms = 0.00000`)
   - 16-voice polyphony stealing (24 overlapping notes) + All Notes Off (CC123): **PASS** (`postAllNotesOffRms = 0.00e+00`, 0 stuck notes)
   - Rapid parameter automation sweeps across all **104 APVTS parameters**: **PASS** (0 NaN/Inf, 0 crashes)
   - 4 simultaneous plugin instances running in parallel threads: **PASS** (0 crashes, 0 cross-talk)
7. **Full 162-Preset Audit & Generate Batch:** **PASS** — **162 / 162 presets** pass `AudioScorer` (avg score **75.9/100**, 0 NaN/silent/clipping/detuned/near-duplicate); **9 / 9** Generate sound types pass.

---

## 3. Legacy Regression Suites (Zero Regressions)
- `SolenStage2Tests`: **PASS** (HQ **9.49%**, Eco **5.84%**, 30/30 controls audible, Split-Fold sub phase >= 0.99997)
- `SolenStage3Tests`: **PASS** (HQ **9.96%**, Eco **6.62%**, 450/450 batch Generate, 7/7 defect traps)
- `SolenStage4Tests`: **47 / 47 PASS** (HQ **12.93%**, Eco **9.41%**)
- `SolenStage5Tests`: **PASS** (162/162 presets, 0 near-duplicates, 36/36 macros, `.solen` round-trip diff **0.000000**)

---

## 4. UI Visual Audit (`v1.0.0`, 1060 x 740)
All 5 tabs rendered and visually inspected (`Xoxicoa_Solen_v1.0.0_UI.png`, `Tab_WaveEdit`, `Tab_Mod`, `Tab_FX`, `Tab_Presets`):
- `v1.0 STUDIO` badge verified on all 5 tabs.
- Zero clipped labels, zero overlapping controls, fits MacBook Air ~800 px usable height.

---

## 5. Blind Serum 2 Comparison Kit
- 20 diverse unedited Solen Generate WAVs rendered and loudness-matched to **-14.0 LUFS integrated** (true peak **<= -1.00 dBTP**) in `/workspace/plugin/solen-delivery/stage6/blind-test/solen_20/`.
- `build_blind_test.py` self-tested on a 40-WAV dry run (verified 40 shuffled WAVs, `scorecard.csv`, `answer_key.json`) and temporary test files removed. Awaits Michael's 20 exported Serum 2 WAVs in `serum2_20/`.
