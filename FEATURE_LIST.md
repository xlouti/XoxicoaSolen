# Xoxicoa Solen v0.1.0 (Stage 1) — Feature List

## Sound Engine (Stage 1)
- **Osc 1:** PolyBLEP anti-aliased Sine, Triangle, Saw, and Square waves with **Detune** (0–40 ct, dead-center mono at 0 ct for 808s/subs, stereo pair above 0) and **Level**.
- **Sub:** Phase-locked pure sine oscillator one octave below Osc 1, follows glide and pitch bend cleanly.
- **Filter:** 24 dB/oct Zero-Delay Feedback low-pass filter (**Cutoff** 20 Hz–20 kHz, **Resonance** 0–0.90 with soft saturation, bipolar **Env Amt**).
- **Amp Envelope:** Click-free exponential ADSR (**Attack** 0.5–2000 ms, **Decay** 5–4000 ms, **Sustain** 0–100%, **Release** 5–4000 ms).
- **Play & Output:** **Voice Mode** (Poly 8 voices, Mono, Legato with overlapping-note glide and no retrigger), **Glide** (0–500 ms), **Bend Range** (1–24 st), **Velocity Sens** (0–100%), **Master Gain** (-24 to +6 dB).
- **MIDI Safety:** Sample-accurate MIDI events, Sustain Pedal (CC 64), All Notes Off (CC 123), All Sound Off (CC 120), Reset All Controllers (CC 121).

## Architecture Ready for Stages 2–6
- Permanent parameter IDs and versioned state schema (`schemaVersion = 1`) so saved FL projects open cleanly in future stages.
- Embedded wavetable storage already serialized in plugin state.
- Variable-buffer-safe audio thread (handles 1-sample blocks and blocks larger than `prepareToPlay` announced; bit-for-bit identical output regardless of buffer size).

## Interface
- Warm bone-cream ceramic faceplate, charcoal ink, terracotta accents (880 x 540 default, resizable 720 x 440 to 1440 x 900, Retina vector).
- Real-time oscilloscope display in the header.
