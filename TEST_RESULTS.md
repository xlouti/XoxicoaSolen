# Xoxicoa Solen v0.4.0 (Stage 4) - Linux Verification Report

Date: 2026-12-22 (America/New_York)
Build: Release (C++17, JUCE 8.0.4, zero third-party DSP libraries)

## 1. Stage 4 Full Engine Suite (SolenStage4Tests) - 47/47 PASSED
- **3 Oscillator Slots x 5 Modes (15/15 PASS)**: Wavetable, FM, Granular, Sample, and Physical Modeling verified non-silent, finite, and musically distinct across Osc 1, Osc 2, and Osc 3.
- **Noise Generator (4/4 PASS)**: White, Pink, Air, and Vinyl verified audible and finite.
- **Hand Wave Editor Bit-Exact State Recall (PASS)**: Custom hand-drawn frame saved via getStateInformation, reloaded into fresh processor; sample-for-sample bit-exact recall (audioDiff = 0.000000).
- **Modulation Matrix & Random Lock (3/3 PASS)**:
  - Velocity -> FilterCutoff measurable brightness change (rmsDiff = 0.057247).
  - Random Lock = ON deterministic export parity (diff = 0.000000).
  - Random Lock = OFF free variation across triggers (diff = 0.101579).
- **Reorderable 7-Effect Rack (8/8 PASS)**:
  - All 7 effects (Distortion, Chorus, Phaser, Delay, Reverb, EQ, Compressor) verified audible with zero NaN/Inf.
  - Signal chain reordering (Distortion -> Reverb vs Reverb -> Distortion) measurably changes output (rmsDiff = 0.233343).
- **Microtuning Accuracy (3/3 PASS)**:
  - Just Intonation M3 (E4 / C4): 1.2513 (target 5/4 = 1.2500).
  - 24-TET Quarter-Tone (62 / 60): 1.0606 (target 2^(1/12) = 1.0595).
  - Custom .scl 5-note JI Pentatonic (3/2 fifth): 1.5010 (target 1.5000).
- **Generate Across All 9 Sound Types (9/9 PASS)**: 808, Bass, Lead, Pad, Pluck, Keys, Bell, Texture, FX all succeeded with finite, non-silent audio.
- **Variable Buffers (1..1024) & Sample Rates (44.1..192 kHz) (2/2 PASS)**: Zero NaN/Inf, zero stuck notes.
- **Legacy v0.1.0 Fixture Recall (PASS)**: Loads cleanly (RMS = 0.048897).
- **8-Voice CPU on Build Server (NOT MacBook Air)**:
  - Expanded patch (Osc1 4v unison + Osc2 FM + Chorus + Reverb): **HQ = 19.95%**, **Eco = 14.71%** of 1 Xeon core.

## 2. Stage 2 Regression Suite (SolenStage2Tests) - PASS
- Worst-case saw aliasing (Classic & Rage Saw, C3-C7, 44.1-192 kHz): **-89.0 dBc** (PASS, <= -80 dBc).
- Split-Fold 55 Hz sub phase correlation at 100% Drive: **0.99997** (Wavefold), **1.00000** (Tube Clip), **1.00000** (Air Smear).
- v0.1.0 saved state recall: **0.9802** waveform correlation, **1.22 dB** loudness delta (PASS).
- Visible control audibility: **30/30 PASS**.

## 3. Stage 3 Regression Suite (SolenStage3Tests) - ALL PASSED
- 450-sound Generate batch (50 x 9 types): **450/450 succeeded**.
- **808 near-duplicate improvement**: nearDup = **35.6%** (down from 93% in v0.3.0), candPass = 64.4%, meanScore = 100.0, meanMs = 276.8 ms.
- Baseline 8-voice CPU on build server: **HQ = 14.44%**, **Eco = 9.40%**.
- Exact state recall with embedded wavetable (corr = 1.000000), WAV export parity (corr = 1.000000), Undo/Redo, Section Locks, Mutate/Breed/More, 4/4 Macros, mid-generation close safety: **ALL PASSED**.

## 4. Stage 4 Loudness-Matched WAV Demos (48 kHz / 24-bit)
- 01_FM_Rage_Lead.wav
- 02_Granular_Dream_Pad.wav
- 03_Sample_Pluggnb_Keys.wav
- 04_PhysModel_Ceramic_Pluck.wav
- 05_Reorderable_FX_Chain.wav
- 06_ModMatrix_Evolving_Bass.wav
- 07_Generate_808_Unedited.wav
- 08_Generate_Bell_Unedited.wav

## 5. Honest Limits
- **Not tested in FL Studio** (Linux build server + GitHub Mac CI only; no FL Studio host available here).
- **CPU and Generate speed were not measured on an Early 2015 Intel MacBook Air** - numbers above are from the Linux build server; on an older dual-core i5 MacBook Air, heavy multi-osc + FX patches will use more CPU (switch top-bar quality to Eco (1x) if needed).
- Not yet blind-tested against Serum 2 (scheduled for Stage 6).
