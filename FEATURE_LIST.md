# Xoxicoa Solen v0.4.0 (Stage 4 - Full Synth Engine)

## What's New in v0.4.0
1. **3 Oscillator Slots (5 Modes Each) + Sub + Noise**
   - **Osc 1, Osc 2, Osc 3**, each independently switchable across 5 original C++ synthesis modes:
     - **Wavetable**: Band-limited mipmapped wavetables (8 built-in tables + custom generated/hand-drawn wavetable on Osc 1, up to 7-voice unison on Osc 1 and 5-voice on Osc 2/3, <= -89.0 dBc worst-case aliasing).
     - **FM**: Anti-aliased 2-operator phase modulation with 8 musical harmonic ratios (0.5x to 7x), Nyquist-tapered FM index, and stereo unison.
     - **Granular**: Multi-grain overlapping Hann-windowed granulator reading from 6 original built-in procedural instrument samples (or user-loaded WAV) with scan position, grain scatter, and stereo width.
     - **Sample**: Cubic-interpolated pitch-tracked sampler with 6 copyright-free built-in synthetic instruments (Ceramic Tine, Glass Choir, Analog Brass, Bowed String, Mallet Kalimba, Airy Formant) plus optional custom WAV/AIFF loading saved inside project state.
     - **Physical Modeling**: Karplus-Strong waveguide resonator with fractional delay pitch tracking, material brightness damping, and stereo body resonance.
   - **Phase-Locked Mono Sub** (-1 octave sine, Split-Fold sub phase correlation >= 0.99997) + **Noise Generator** (White, Pink, Air, Vinyl with Level & Tone).

2. **Hand Wave Editor (WAVE EDIT Tab)**
   - Freehand mouse-draw single-cycle waveform editor for Osc 1's 8-frame wavetable (2048 samples/frame).
   - Tools: Frame 1-8 selector & live overview strip, Smooth, Normalize, Invert, Sine/Saw/Square, and Seed from Bank Table.
   - Rebuilds Osc 1's anti-aliased mipmap off the audio thread with a click-free 6 ms crossfade and persists bit-exact inside DAW project state.

3. **Full Drag-and-Drop Modulation Matrix (MOD Tab)**
   - **11 Sources**: Amp Env (Env 1), Filter Env (Env 2), Mod Env (Env 3), LFO 1, LFO 2 (both Hz + tempo-synced divisions 1/16 to 2/1), 4 Named Macros, Velocity, and Controlled Randomness.
   - **Random Lock**: Deterministic seed mode so offline DAW exports match live playback bit-for-bit (0.000000 RMS diff).
   - Drag source chips directly onto SYNTH/FX knobs (with visual terracotta modulation rings) or edit bipolar depth (-100%..+100%), enable/bypass, and remove routes in the Modulation Matrix list.

4. **Reorderable 7-Effect Stereo Rack (FX Tab)**
   - **Distortion** (Tube / Hard Clip / Fold), **Chorus**, **Phaser** (4-stage stereo allpass), **Delay** (free ms or tempo-synced ping-pong), **Reverb** (stereo tank with Size & Damp), **3-Band EQ** (Low Shelf, Mid Peak, High Shelf), and **Compressor** (Threshold, Ratio, Makeup, Mix).
   - Reorder signal flow live via < / > controls in the FX Chain bar.

5. **Microtuning**
   - Built-in scales: **12-TET**, **Just Intonation (5-limit)**, **Werckmeister III**, **24-TET (Quarter-Tone)**, plus **Custom .scl Scala file** loading persisted in project state.

6. **Generate Engine Integration (Stage 4)**
   - Generate now tastefully utilizes Osc 2 (FM/Granular/Sample/PhysModel layers), Noise, Mod Matrix routes, and FX per sound type while keeping 808 subs mono-safe and fast.
   - Tuned 808 near-duplicate diversity: near-dup rejection dropped from 93% (v0.3.0) to 35.6% (64.4% candidate pass, 50/50 batch success).

7. **Tabbed Ceramic UI (1040 x 730 default, resizable 920 x 650 to 1600 x 1100)**
   - Fits comfortably inside ~800 px MacBook Air usable height with persistent Top Bar, Generate/Macro strip, and 4 clean tabs (SYNTH, WAVE EDIT, MOD, FX).
