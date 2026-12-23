# Xoxicoa Solen v1.0.0 — Complete Feature List

## Core Sound Engine (16-Voice Poly / Mono / Legato)
- **3 Independent Oscillator Slots (`OSC 1–3`) x 5 Synthesis Modes:**
  - Band-limited mipmapped **Wavetable** (8 built-in tables + custom generated & hand-drawn tables, worst-case saw aliasing **-92.4 dBc**)
  - 2-operator harmonic **FM** with Nyquist anti-aliasing taper
  - Real-time **Granular** cloud engine with Hann windowing, scatter, pitch jitter & stereo spread
  - **Sample** playback with built-in multi-timbral bank + **Load WAV** user sample import (embedded in project state)
  - **Physical Modeling** Karplus-Strong waveguide resonator
- **Hand Wave Editor (`WAVE` tab):** Draw and edit individual 8-frame wavetables (Smooth, Normalize, Invert, Sine/Saw/Square, Seed from Bank) with automatic mipmap rebuild and full DAW state recall.
- **Phase-Locked Sub & Noise:** `-1 octave` sine sub, **Punch** pitch-transient envelope for 808 knock, 4 noise types (`White`, `Pink`, `Air`, `Vinyl`) with tone shaping, and mono-low side HPF below 130 Hz.
- **5 Filter Modes with Live Response Display:**
  - **Split-Fold** (Solen original phase-locked LR2 crossover: clean sub below cutoff, Wavefold / Tube Clip / Air Smear above cutoff)
  - **Ladder 24dB**, **SVF LP 12dB**, **SVF BP 12dB**, **SVF HP 12dB**
  - Switchable **HQ (2x OS)** halfband oversampling and **Eco (1x)** low-CPU mode.
- **Playability & Microtuning:** 16-voice polyphony with smooth voice stealing, Mono, Legato with overlapping-note 808 glide, pitch bend range, velocity sensitivity, and **Microtuning** (`12-TET`, `Just Intonation`, `24-TET`, custom `.scl` Scala import).

## Signature GENERATE Engine
- **Musical Rule-Based Patch & Wavetable Generation** across 9 types (`808`, `Bass`, `Lead`, `Pad`, `Pluck`, `Keys`, `Bell`, `Texture`, `FX`) and 6 moods (`Rage`, `Pluggnb`, `Dark`, `Bright`, `Dreamy`, `Gritty`) with **Bright**, **Move**, **Cmplx**, and **Weird** controls.
- **Silent Offline Audio Scoring:** Every candidate is rendered and audited for loudness, tuning, clipping, harshness, silence, mud, keyboard playability, and near-duplicate rejection against both recent history and the 162-preset factory bank.
- **Creative Workflow Tools:** **Mutate**, **Breed** (Set B + two-parent hybrid), **More Like This**, **Section Locks**, **Undo / Redo**, **History**, **Favorites**, **4 Named Macros**, and **Drag WAV** one-shot export directly into FL Studio.

## Modulation & Reorderable Effects
- **Drag-and-Drop Modulation Matrix (`MOD` tab):** 11 sources (`ENV 1–3`, `LFO 1–2` with tempo sync, `M1–M4`, `VEL`, `RAND`) routable to synth and FX targets, plus **Random Lock** for bit-identical offline exports.
- **Reorderable 7-Effect Stereo Rack (`FX` tab):** Distortion, Chorus, Phaser, Tempo-Synced Delay, Reverb, 3-Band EQ, and Compressor with live `<` / `>` signal-chain reordering.

## Preset Browser & Quality-of-Life
- **162 Original Audio-Audited Factory Presets** (18 per category), searchable by text, category, mood, tags, and favorites.
- **Persistent Favorites:** Saved atomically to `favorites.json` in the user's application data directory and restored automatically across DAW restarts.
- **`.solen` User Presets:** Save/load full patches including embedded wavetables, samples, mod routes, FX order, and `.scl` tuning.
- **Compact High-Contrast Studio UI:** **1060 x 740** default size (fits MacBook Air ~800 px usable height), live oscilloscope, filter curve display, and modulation rings.
- **macOS Universal Binary:** Native `arm64` + `x86_64` VST3 & AU with `x86_64` deployment target **10.15 Catalina** and weak `_os_workgroup` imports.
