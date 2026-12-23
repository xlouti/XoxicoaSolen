# Xoxicoa Solen v0.5.0 (Stage 5) — Automated Test Results

Run on Linux x86_64 headless test harness (Intel Xeon 8-core build server — **not** Michael's Early 2015 Intel MacBook Air; macOS `auval` and `pluginval` strictness 10 verified separately on GitHub Actions `macos-15-intel`). **Not tested in FL Studio.**

## 1. Factory Preset Bank Audit (162 Original Presets)
- **Total original factory presets:** **162** (18 per category across all 9 categories: 808, Bass, Lead, Pad, Pluck, Keys, Bell, Texture, FX)
- **Mood distribution:** Rage=30, Pluggnb=35, Dark=32, Bright=23, Dreamy=21, Gritty=21
- **Oscillator mode usage across Osc 1–3:** Wavetable=146, FM=26, Granular=9, Sample=20, Physical Modeling=9
- **AudioScorer pass rate:** **162 / 162 (100%)** — avg score **75.7/100** (min 58.2, max 100.0)
- **Failure breakdown:** NaN=0, Silent=0, Clipping=0, Detuned=0, Harsh/Muddy/Clicks/Phase=0
- **Pairwise near-duplicate check (all same-category pairs):** **0 near-duplicate pairs** (worst cosine similarity = **0.99555**, below 0.9965 808 threshold)
- **Macro audibility check (9 categories x 4 macros):** **36 / 36 audible**
- **Generate vs. Factory Preset Library integration (Lead):** succeeded=YES, 18 factory fingerprints loaded & compared, 11/12 candidates passed, 919 ms (first-run cache warm)
- **User Preset (`.solen`) Save & Load round-trip:** saved=1, loaded=1, audio RMS diff = **0.000000** (bit-identical)

## 2. Regression Suites (Zero Regressions)
- **Stage 2 Regression (`SolenStage2Tests`):** **PASS**
  - Worst-case mipmapped saw aliasing (C3–C7, 44.1–192 kHz): **-89.0 dBc** (PASS <= -80 dBc)
  - Split-Fold 55 Hz sub phase correlation @ 100% Drive: Wavefold **0.99997**, Tube Clip **1.00000**, Air Smear **1.00000** (PASS)
  - Extreme filter stability (5 filters x 5 rates, 20 Hz <-> 20 kHz, 90% Reso, 100% Drive): **0 NaN/Inf**
  - Variable buffer sizes (1–1024) & sample rates (44.1–192 kHz): **0.00e+00** diff, **0 NaN/Inf**
  - 30/30 Stage 2 controls audible: **PASS**
  - CPU 8 poly voices (build server, 1x unison, 44.1 kHz): **HQ 13.37% | Eco 8.72%**; Peak RSS: **44.5 MB**
- **Stage 3 Regression (`SolenStage3Tests`):** **PASS**
  - Scorer synthetic defect traps (Silent, Clipping, Detuned, Harsh, Muddy, Clicks, NaN): **7/7 PASS**
  - Batch Generate (50 x 9 types = 450 sounds): **450/450 PASS**
  - Undo/Redo, Section Locks, Mutate/Breed/More Like This, 4/4 Macros, Drag WAV export parity (corr=1.000000), mid-gen cancel across 3 instances (35 ms): **ALL PASS**
  - 8-voice CPU (build server): **HQ 14.76% | Eco 9.99%**
- **Stage 4 Regression (`SolenStage4Tests`):** **47 / 47 PASS, 0 failed**
  - All 3 Osc slots x 5 modes (15/15), 4 Noise types (4/4), Hand Wave Editor bit-exact recall (diff=0.000000), Mod Matrix, Random Lock deterministic parity (0.000000), all 7 FX + reorderable FX chain delta, Microtuning (JI, 24-TET, Custom `.scl`), Generate across all 9 types, 8-voice Osc1+Osc2+Chorus+Reverb CPU (build server): **HQ 20.65% | Eco 15.16%**

## 3. Backward Compatibility (Saved Projects)
- **v0.1.0 fixture (`v0_1_0_state.bin`):** loads cleanly — waveform correlation **0.9802**, RMS delta **1.22 dB** (expected Stage 1 PolyBLEP -> Stage 2 band-limited mipmap upgrade, unchanged since v0.2.0).
- **v0.2.0 / v0.3.0 / v0.4.0 state & embedded wavetables:** **corr = 1.000000, diff = 0.000000 dB**.

## 4. UI Visual Audit (All 5 Tabs Inspected)
- Rendered at default **1060 x 740** (<= 760 px tall, fits MacBook Air ~800 px usable height):
  - `Xoxicoa_Solen_v0.5.0_UI.png` (Synth + live Filter/Split-Fold display + modulation rings)
  - `Xoxicoa_Solen_v0.5.0_Tab_WaveEdit.png` (Hand Wave Editor)
  - `Xoxicoa_Solen_v0.5.0_Tab_Mod.png` (Modulation Matrix & Sources)
  - `Xoxicoa_Solen_v0.5.0_Tab_FX.png` (Reorderable 7-FX Rack)
  - `Xoxicoa_Solen_v0.5.0_Tab_Presets.png` (162-Preset Browser)
- Zero clipped labels, zero overlapping controls, zero truncated combos.

## 5. Honest Known Limits
- **Not tested in FL Studio** (no FL Studio on this box or build Mac).
- **CPU and Generate speed were not measured on an Early 2015 Intel MacBook Air** (only on the Linux Xeon build server; switch Quality to `Eco (1x)` if CPU spikes on dense chords).
- **Not blind-tested against Serum 2 yet** (that is Stage 6).
- **Factory preset favorites** are currently held in-memory per session (not yet persisted to a shared disk file across DAW restarts).
