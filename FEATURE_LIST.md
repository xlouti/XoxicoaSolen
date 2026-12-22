# Xoxicoa Solen v0.3.0 (Stage 3 — GENERATE Engine) — Feature List

## 1. Musical GENERATE Engine (Offline, Rule-Based, Scored)
- **9 Sound Types** with dedicated musical rules (never blind knob randomization):
  - **808** (mono/legato, phase-locked sub, punchy pitch drop, Split-Fold Tube Clip / Wavefold, mono-safe lows)
  - **Bass** (sub + mid growl, snappy filter envelope, tight stereo)
  - **Lead** (rage/mosh supersaws & folded leads, or smooth pluggnb leads)
  - **Pad** (lush unison, slow attack/release, formant/harmonic drift)
  - **Pluck** (fast attack, snappy Env2-to-cutoff & Env2-to-WT bite)
  - **Keys** (warm harmonic/FM-glass keys, velocity sensitive)
  - **Bell** (crystalline FM bell harmonics, airy shimmer)
  - **Texture** (evolving ambient/formant beds with Drift LFO motion)
  - **FX** (risers, zaps, sweeps, resonant pitch-drop impacts)
- **6 Moods** tuned for rage/mosh (150–170 BPM) and pluggnb (140–160 BPM): **Rage, Pluggnb, Dark, Bright, Dreamy, Gritty**.
- **4 Shaping Controls**: **Brightness**, **Movement**, **Complexity**, **Weirdness**.
- **Original Procedural Wavetable Generator**: synthesizes brand-new 8-frame band-limited wavetables in code (Spectral Sculpt, Crystal FM, Wavefold Grit, Formant Sweep, Virtual Hard-Sync — zero third-party material) and embeds them in DAW project state for bit-exact recall.

## 2. Silent Offline Audio Scorer & Near-Duplicate Rejection
- Renders every candidate silently off the audio thread across **Low / Mid / High** probe notes before showing anything.
- Scores and rejects failures: **Silence, Clipping, NaN/Inf, Detuned pitch (autocorrelation/YIN cents error), Harshness (3.5–10.5 kHz), Mud (180–420 Hz), Clicks/Pops, Unbalanced keyboard range, and Mono phase issues on 808/Bass**.
- **Near-Duplicate Rejection**: computes a 24-dim spectral + temporal audio fingerprint and rejects near-clones against 18 built-in reference presets and recent generation history.

## 3. Sound Design Workflow & Exports
- **Mutate**: evolves unlocked parameters and morphs the custom wavetable, scoring multiple variants.
- **Breed Two Sounds** (+ **Set B**): crosses parameters and interpolates wavetable frames between two parents, scoring offspring.
- **More Like This**: generates close musical siblings around the current sound while rejecting exact clones.
- **Lockable Sections**: toggle **OSC, FLT, ENV, MOD, PLAY** locks to keep any section untouched across Generate / Mutate / Breed.
- **Undo / Redo** (50 steps), **History** (last 32 sounds), **Favorites** (star & recall).
- **4 Named Macros per Sound** (e.g. *Bite, Morph, Wide, Motion* or *Punch, Grit, Sub Body, Tail*): dynamically named per type, every macro audibly modulates real engine targets.
- **Internal Stage 3 Modulation** (visible & editable): **LFO 1** (*Sine, Triangle, Saw, Drift* + *Rate*, *LFO->WT*, *LFO->Cut*) and **Env2->WT**.
- **Drag-Out WAV & Save WAV**: drag the **DRAG WAV** pill straight into FL Studio Playlist/Channel Rack (48 kHz / 24-bit WAV), or use **SAVE WAV** as a file-dialog fallback.

## 4. Compatibility, Safety & UI
- **100% Backward Compatible**: all v0.1.0 and v0.2.0 parameter IDs/ranges preserved; saved sounds from v0.1.0 and v0.2.0 load cleanly.
- **Real-Time Safe**: zero allocation, locks, or rendering on the audio thread; click-free parameter & patch swaps; instant worker cancellation (< 85 ms) if closed mid-generation; independent multi-instance support.
- **UI**: Solen bone cream / charcoal / terracotta identity, big terracotta **GENERATE** button, **1040 × 720** default (resizable 880×620 to 1440×980) to fit MacBook Air screens without clipping.
