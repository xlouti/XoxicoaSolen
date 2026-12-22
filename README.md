# Xoxicoa Solen

Original flagship synthesizer plugin for FL Studio on macOS (Universal arm64 + x86_64, macOS 10.15 Catalina+).

## Stage 1 (v0.1.0)
- Playable voice engine: PolyBLEP anti-aliased oscillator (Sine, Triangle, Saw, Square) with stereo detune + phase-locked pure sine Sub.
- 24 dB/oct Zero-Delay Feedback low-pass filter with resonance and bipolar envelope modulation.
- Click-free ADSR amp envelope, Poly / Mono / Legato voice modes with overlapping-note pitch glide, pitch bend, velocity sensitivity, sustain pedal, and All Notes Off / All Sound Off handling.
- Variable-buffer-safe, zero-allocation audio engine (identical output at any block size from 1 sample up, no "Use fixed size buffers" needed in FL Studio).
- Versioned state schema with forward migration and embedded wavetable serialization ready for Stages 2–6.
- Warm bone-cream, charcoal, and terracotta Retina vector UI (880 x 540 default, resizable) with live oscilloscope.

See `FEATURE_LIST.md`, `CHANGELOG.md`, `LICENSES.md`, and `TEST_RESULTS.md`.
