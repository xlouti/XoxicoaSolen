# Xoxicoa Solen v0.2.0 (Stage 2) — Feature List

## Sound Engine (Stage 2)
- **Osc 1 — Band-Limited Mipmapped Wavetable Oscillator:**
  - 4096-sample per-cycle mipmapped tables (19 anti-aliased harmonic levels, 4-point Catmull-Rom cubic interpolation) — clean from sub to top octave (**-89.0 dBc** worst-case aliasing across C3–C7 and 44.1–192 kHz; **-91.0 dBc** on C6 Saw at 44.1 kHz, down from -38.1 dBc in v0.1.0).
  - **8 Original Wavetables:** Classic (pure Sine/Triangle/Saw/Square at 0% WT Pos, morphing across classic shapes + narrow pulse above 0%), Solen Formant, Rage Saw, Sub 808, Plugg Bell, Hollow Glass, Metallic Fold, Digital Grit.
  - **WT Pos (0–100%):** Smooth real-time frame morphing.
  - **Real Unison (1–7 voices):** Symmetric Detune (0–40 ct), Stereo Width (0–100%), and **Mono-Safe Lows** (120 Hz Side-channel HPF keeps sub-bass dead-center mono while highs stay wide).
  - **Sub:** Phase-locked mono pure sine oscillator one octave below Osc 1.
  - **Quality Mode:** **HQ (2x OS)** 19-tap linear-phase halfband oversampling on nonlinear filters, or **Eco (1x)** to save CPU on older Intel Macs.
- **Filter & Original Split-Fold Filter:**
  - **Split-Fold (Solen Signature):** Phase-locked 12 dB/oct Linkwitz-Riley crossover keeps the sub below cutoff completely clean and phase-aligned (>0.9999 sub correlation even at 100% Drive) while shaping frequencies above cutoff with **Wavefold**, **Tube Clip**, or **Air Smear** (with post-shaper sub-mud rejection).
  - **Character Filters:** **Ladder 24dB** (4-pole ZDF LP with resonance bass compensation), **SVF LP 12dB**, **SVF BP 12dB**, **SVF HP 12dB**, all with Drive character selection and stability-clamped ZDF integration.
- **Envelopes & 808 Punch:**
  - **Amp Envelope (Env 1):** Click-free exponential ADSR (Attack, Decay, Sustain, Release).
  - **Filter Envelope (Env 2):** Separate exponential ADSR dedicated to bipolar Filter Env Amt (±4 octaves).
  - **808 Punch:** Dedicated pitch-drop envelope (**Pitch Drop** 0–36 st, **Decay** 5–250 ms) that fires on fresh notes and skips legato slides so overlapping 808 glides stay smooth and click-free.
- **Play, MIDI & Compatibility:**
  - Poly (8 voices), Mono, and Legato with overlapping-note glide (0–500 ms), Pitch Bend (1–24 st), Velocity Sens, Master Gain with transparent soft-knee safety limiter, Sustain Pedal (CC 64), All Notes/Sound Off (CC 120/121/123).
  - **Full v0.1.0 Backward Compatibility:** All 16 Stage 1 parameter IDs and ranges are unchanged; saved v0.1.0 projects migrate automatically to Ladder 24dB + coupled filter envelope on load.
  - Variable-buffer-safe audio engine (bit-for-bit identical output across fixed and random 1–1024 block sizes).

## Interface
- Bone-cream ceramic faceplate, charcoal ink, terracotta accents (960 x 660 default — fits comfortably under 800 px usable height; resizable 780 x 540 to 1440 x 960, Retina vector).
- **3 Live Data Displays:** Real-time Output Oscilloscope, Live Wavetable Morph Display, and Live Filter / Split-Fold Response Display.
- Units on every readout (Hz/kHz, ms/s, %, ct, st, dB, voices). Every visible control (30/30) is live and audible.
