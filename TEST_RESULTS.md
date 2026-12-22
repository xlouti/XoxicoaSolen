# Xoxicoa Solen v0.1.0 (Stage 1) — Automated Test Results

Run on Linux x86_64 headless test harness (macOS `auval` and `pluginval` strictness 10 are verified separately on GitHub Actions `macos-15-intel`).

## 1. Sample-Rate & Dynamic Buffer Matrix (44.1 – 192 kHz)

| Sample Rate | Tuning Error A4 (cents) | Saw C6 Aliasing (dBc) | Block-Size Diff (Fixed vs Random 1–1024) | Max Step Jump (Click) | Stuck Note Tail (dBFS) | NaN / Inf | Status |
|---:|---:|---:|---:|---:|---:|---:|:---:|
| 44.1 kHz | 0.052 ct | -38.1 dBc | 0.00e+00 | 0.1167 | -180.0 dBFS | 0 | PASS |
| 48.0 kHz | 0.153 ct | -46.0 dBc | 0.00e+00 | 0.1117 | -180.0 dBFS | 0 | PASS |
| 88.2 kHz | -0.335 ct | -48.7 dBc | 0.00e+00 | 0.0654 | -180.0 dBFS | 0 | PASS |
| 96.0 kHz | 0.171 ct | -48.8 dBc | 0.00e+00 | 0.0599 | -180.0 dBFS | 0 | PASS |
| 192.0 kHz | -0.316 ct | -49.8 dBc | 0.00e+00 | 0.0306 | -180.0 dBFS | 0 | PASS |

## 2. State Recall & Embedded Wavetable Persistence

- Serialized state size (with 16x256 embedded wavetable): **22813 bytes**
- Embedded wavetable float max diff: **0.0**
- Restored audio render max diff: **0.0** (PASS)

## 3. Multiple Instances, CPU & Memory

- 4 simultaneous instances independent render: **PASS**
- CPU (44.1 kHz, 256-sample blocks, 1 voice): **0.77%** of 1 core
- CPU (44.1 kHz, 256-sample blocks, 8 poly voices): **4.79%** of 1 core
- Peak RSS memory (test harness + 4 instances + FFT buffers): **14.9 MB**

## 4. Every Visible Control Audible Verification (16/16)

- Audible controls verified: **16 / 16** (PASS)

## Overall Stage 1 Linux Suite Status: **PASS**
