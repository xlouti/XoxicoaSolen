# Xoxicoa Solen v0.2.0 (Stage 2) — Automated Test Results

Run on Linux x86_64 headless test harness (Intel Xeon 8-core build server — **not** Michael's 2015 Intel MacBook Air; macOS auval and pluginval strictness 10 verified separately on GitHub Actions macos-15-intel).

## 1. Sample-Rate & Dynamic Buffer Matrix (44.1 – 192 kHz)

| Sample Rate | Tuning A4 (ct) | Saw C6 Aliasing (dBc) | Block-Size Diff (Fixed vs Random 1–1024) | Max Click Step | Stuck Tail (dBFS) | NaN / Inf | Status |
|---:|---:|---:|---:|---:|---:|---:|:---:|
| 44.1 kHz | 0.052 ct | -91.0 dBc | 0.00e+00 | 0.0989 | -180.0 dBFS | 0 | PASS |
| 48.0 kHz | 0.153 ct | -91.0 dBc | 0.00e+00 | 0.0907 | -180.0 dBFS | 0 | PASS |
| 88.2 kHz | -0.355 ct | -89.2 dBc | 0.00e+00 | 0.1191 | -180.0 dBFS | 0 | PASS |
| 96.0 kHz | 0.146 ct | -89.2 dBc | 0.00e+00 | 0.1151 | -180.0 dBFS | 0 | PASS |
| 192.0 kHz | -0.350 ct | -89.9 dBc | 0.00e+00 | 0.1141 | -180.0 dBFS | 0 | PASS |

## 2. Band-Limited Mipmapped Wavetable Aliasing Audit (Audible Band 20 Hz – 20 kHz)

| Table | Note | 44.1 kHz | 48.0 kHz | 96.0 kHz | 192.0 kHz |
|---|---|---:|---:|---:|---:|
| Classic Saw | C3 | -89.4 dBc | -89.6 dBc | -89.0 dBc | -102.6 dBc |
| Classic Saw | C4 | -91.0 dBc | -89.8 dBc | -89.6 dBc | -90.7 dBc |
| Classic Saw | C5 | -89.3 dBc | -89.3 dBc | -89.8 dBc | -89.6 dBc |
| Classic Saw | C6 | -91.0 dBc | -91.0 dBc | -89.2 dBc | -89.8 dBc |
| Classic Saw | C7 | -89.1 dBc | -89.1 dBc | -91.0 dBc | -89.1 dBc |
| Rage Saw (50%) | C3 | -90.4 dBc | -90.3 dBc | -89.5 dBc | -108.8 dBc |
| Rage Saw (50%) | C4 | -91.4 dBc | -90.0 dBc | -90.4 dBc | -90.9 dBc |
| Rage Saw (50%) | C5 | -90.6 dBc | -90.6 dBc | -89.9 dBc | -90.6 dBc |
| Rage Saw (50%) | C6 | -91.2 dBc | -91.2 dBc | -90.6 dBc | -89.8 dBc |
| Rage Saw (50%) | C7 | -91.1 dBc | -91.1 dBc | -90.8 dBc | -90.7 dBc |

- **True worst-case aliasing across all tested notes/rates:** **-89.0 dBc** (Classic Saw C3 @ 96.0 kHz) — **PASS (<= -80 dBc)**

## 3. Split-Fold Phase Alignment & Extreme Filter Stability

- Split-Fold **55 Hz sub phase correlation** (cutoff 500 Hz, Drive 100%, Wavefold): **0.99997** (PASS)
- Split-Fold **55 Hz sub phase correlation** (cutoff 500 Hz, Drive 100%, Tube Clip): **1.00000** (PASS)
- Split-Fold **55 Hz sub phase correlation** (cutoff 500 Hz, Drive 100%, Air Smear): **1.00000** (PASS)
- Extreme stability stress test (5 filters x 5 rates, 20 Hz <-> 20 kHz jumps, Reso 90%, Drive 100%): NaN/Inf = **0**, max peak = **1.934** (**PASS**)

## 4. Envelopes (Env 2 Filter + 808 Punch) & Legato Glide

- 808 Punch pitch-drop transient mean diff (0 st vs 24 st, first 50 ms): **0.0584** (**PASS**)
- Overlapping Legato glide max sample step at note transition: **0.0017** (**PASS**)

## 5. Backward Compatibility (Real v0.1.0 Saved State -> v0.2.0)

- Loaded real v0.1.0 state (863 bytes): **OK**
- v0.1.0 vs v0.2.0 RMS loudness delta: **1.23 dB**
- v0.1.0 vs v0.2.0 waveform correlation (PolyBLEP Saw -> band-limited Mipmapped Saw): **0.9804** (**PASS**)
- Stage 2 state + embedded wavetable round-trip max diff: **0.0000** (**PASS**)

## 6. Multi-Instance, CPU (Intel Xeon Build Server) & Memory

- 4 simultaneous instances independent render: **PASS**
- CPU 1 voice (1x unison, 44.1 kHz, 256 blk): **HQ (2x OS): 1.96%** | **Eco (1x): 0.99%** of 1 core
- CPU 8 poly voices (1x unison, 44.1 kHz, 256 blk): **HQ (2x OS): 13.48%** | **Eco (1x): 8.91%** of 1 core
- CPU 4 poly voices x 5 unison = 20 oscs (44.1 kHz, 256 blk): **HQ (2x OS): 10.73%** | **Eco (1x): 8.26%** of 1 core
- Peak RSS memory (shared mipmap bank + 4 instances + FFT buffers): **35.7 MB**

## 7. Stage 2 Loudness-Matched Audio Demos (48 kHz / 24-bit)

| File | Description | Peak (dBFS) | RMS (dBFS) |
|---|---|---:|---:|
| `solen_stage2_demo1_808_punch_glide.wav` | 156 BPM 808 with 14 st Punch, Legato Glide & Split-Fold Tube Clip | -1.50 | -9.51 |
| `solen_stage2_demo2_rage_lead.wav` | 162 BPM Rage Lead (Rage Saw 5-voice Unison + Split-Fold Wavefold) | -1.50 | -12.46 |
| `solen_stage2_demo3_pluggnb_chords.wav` | 146 BPM Pluggnb Chords (Solen Formant 4-voice Unison + Split-Fold Air Smear) | -1.50 | -17.41 |
| `solen_stage2_demo4_bell_pluck.wav` | 152 BPM Plugg Bell Pluck (Plugg Bell WT + SVF LP 12dB + Filter Env 2) | -1.50 | -19.11 |
| `solen_stage2_demo5_splitfold_showcase.wav` | Split-Fold Filter Showcase (Wavefold -> Tube Clip -> Air Smear over clean sub) | -1.50 | -13.18 |

## 8. Every Visible Control Audible Verification (30/30)

- Audible controls verified: **30 / 30** (PASS)

## Overall Stage 2 Linux Suite Status: **PASS**
