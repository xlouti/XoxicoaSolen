# Xoxicoa Solen v0.3.0 (Stage 3) — Automated Test Results

Run on Linux x86_64 headless test harness (**Intel Xeon 8-core build server — NOT Michael's 2015 Intel MacBook Air**; macOS Universal build, Catalina 10.15 min-OS check, weak `_os_workgroup`, Apple `auval`, and `pluginval` strictness 10 verified separately on GitHub Actions `macos-15-intel`).
**FL Studio note:** Solen v0.3.0 has **NOT** been tested inside FL Studio; run `FL_CHECKLIST.txt` on your Mac.

## 1. Deliberately Bad Sound Scorer Verification (7 / 7 Caught)
- **Silent buffer** -> Rejected as `Silent` (**PASS**)
- **Clipping buffer** -> Rejected as `Clipping` (**PASS**)
- **Detuned buffer (+160 ct sharp)** -> Measured `159.99 ct`, Rejected as `Detuned` (**PASS**)
- **Harsh buffer (7.5 kHz screech)** -> Measured `harshRatio = 0.988`, Rejected as `Harsh` (**PASS**)
- **Muddy 808 buffer (in-tune F2 bloated at 3x/4x mud band)** -> Measured `mudRatio = 0.855`, Rejected as `Muddy` (**PASS**)
- **Clicking buffer (mid-note polarity pop)** -> Measured `clickMetric = 2.00`, Rejected as `Clicks` (**PASS**)
- **NaN buffer** -> Rejected as `NaNOrInf` (**PASS**)

## 2. Batch Generation: 50 Sounds per Type (450 Sounds Total Across 9 Types)
Each Generate evaluates 10 candidates offline at 24 kHz (Eco 1x) across Low / Mid / High probe notes.

| Type | Succeeded | Candidate Pass Rate | Near-Dup Rejected | Mean Tuning Err | Mean RMS | Mean Peak | Mean Score | Mean Time (Server) | Max Time (Server) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **808** | 50 / 50 | 7.0% (35/500) | 93.0% | 1.2 ct | -15.6 dBFS | -6.6 dBFS | 100.0 | 273.5 ms | 875.6 ms |
| **Bass** | 50 / 50 | 70.6% (353/500) | 29.4% | 1.1 ct | -16.2 dBFS | -8.0 dBFS | 95.8 | 245.0 ms | 290.4 ms |
| **Lead** | 50 / 50 | 88.4% (442/500) | 2.4% | 0.6 ct | -18.4 dBFS | -9.2 dBFS | 83.1 | 287.9 ms | 390.6 ms |
| **Pad** | 50 / 50 | 94.6% (473/500) | 0.4% | 1.0 ct | -20.7 dBFS | -9.8 dBFS | 84.6 | 440.4 ms | 543.9 ms |
| **Pluck** | 50 / 50 | 91.2% (456/500) | 3.6% | 0.5 ct | -27.5 dBFS | -10.6 dBFS | 73.9 | 237.5 ms | 317.8 ms |
| **Keys** | 50 / 50 | 78.4% (392/500) | 7.4% | 0.5 ct | -20.0 dBFS | -10.9 dBFS | 81.6 | 262.7 ms | 363.6 ms |
| **Bell** | 50 / 50 | 81.0% (405/500) | 9.2% | 0.4 ct | -20.8 dBFS | -10.6 dBFS | 80.5 | 220.0 ms | 295.2 ms |
| **Texture** | 50 / 50 | 86.0% (430/500) | 1.0% | 2.5 ct | -18.2 dBFS | -7.9 dBFS | 79.6 | 403.1 ms | 537.0 ms |
| **FX** | 50 / 50 | 85.6% (428/500) | 0.2% | 0.0 ct | -18.7 dBFS | -8.4 dBFS | 74.7 | 283.0 ms | 351.6 ms |

*Timing note: 220–440 ms average on this Linux Intel Xeon server (not Michael's 2015 dual-core Intel MacBook Air; expect ~1–3 seconds per Generate on the 2015 MacBook Air). Note on 808 near-dup rate: sub-heavy 808s share dominant fundamental energy, so the strict 0.992 cosine threshold filters most similar candidates while still delivering 50/50 passing results.*

## 3. State Recall, WAV Export, Workflow, Macros & Compatibility
- **Exact State Recall (including embedded custom wavetable)**: correlation = **1.000000**, RMS diff = **0.000000 dB** (**PASS**)
- **WAV Export (48 kHz / 24-bit) vs Live Playback**: correlation = **1.000000**, RMS diff = **0.000012 dB** (**PASS**)
- **Undo / Redo**: restores exact patch A and patch B (**PASS**)
- **Section Locks (OSC + FILTER locked across Generate)**: locked params and custom wavetable preserved 100% (**PASS**)
- **Mutate, Breed Two Sounds, More Like This, Favorites & History**: all **PASS**
- **4 Named Macros Audibility**: **4 / 4** clearly audible (**PASS**)
- **Prior-Version Recall**:
  - Real **v0.1.0** saved state (`v0_1_0_state.bin`): correlation = **0.9804** (**PASS**)
  - **v0.2.0** saved state (`schemaVersion = 2`): Stage 3 mod/macros stay neutral, Bank WT active (**PASS**)
- **Stage 2 Full Regression Suite**: **PASS** (worst-case saw aliasing **-89.0 dBc**, C6 saw **-91.0 dBc**, Split-Fold 55 Hz sub phase **0.99997**, **30/30** Stage 2 controls audible).

## 4. Stability, Real-Time Safety, CPU & Memory (Linux Build Server)
- **Buffer sizes 1, 7, 16, 64, 128, 256, 512, 1024**: **0 NaN/Inf**, **0 stuck notes** (**PASS**)
- **Sample rates 44.1, 48, 88.2, 96, 192 kHz**: **0 NaN/Inf** (**PASS**)
- **Mid-generation close safety (3 simultaneous instances destroyed mid-Generate)**: exited cleanly in **80.4 ms** with zero hang or crash (**PASS**)
- **8-voice Poly CPU (Linux build server, NOT MacBook Air)**: **HQ (2x OS) = 16.27%** | **Eco (1x) = 9.67%** of 1 core (**PASS**)
- **Peak RSS Memory (4 instances + shared mipmap bank)**: **35.5 MB**

## 5. Unedited Generate WAV Demos (48 kHz / 24-bit, Matched Loudness, < 25 MB)
All 9 demos in `/workspace/plugin/solen-delivery/stage3/demos/` are **unedited** Generate outputs:
- `Solen_v030_808_Rage_seed_FE94F82A.wav` (787 KB, score 100)
- `Solen_v030_Bass_Rage_seed_FE967ECA.wav` (646 KB, score 97)
- `Solen_v030_Lead_Rage_seed_7F4D8955.wav` (675 KB, score 82)
- `Solen_v030_Pad_Pluggnb_seed_7F4F36EA.wav` (1237 KB, score 83)
- `Solen_v030_Pluck_Pluggnb_seed_7B0FA608.wav` (450 KB, score 79)
- `Solen_v030_Keys_Pluggnb_seed_FD31B869.wav` (731 KB, score 83)
- `Solen_v030_Bell_Pluggnb_seed_79A7AB72.wav` (675 KB, score 78)
- `Solen_v030_Texture_Pluggnb_seed_79A93212.wav` (1237 KB, score 81)
- `Solen_v030_FX_Rage_seed_FD362554.wav` (843 KB, score 78)
