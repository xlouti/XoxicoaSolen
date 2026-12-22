# Changelog

## v0.1.0 (Stage 1 — 2026-12-22)
- Initial Stage 1 build of Xoxicoa Solen (VST3 + AU + Standalone, macOS 10.15+ universal).
- Six-stage architecture foundation: permanent parameter IDs, versioned state with embedded wavetable serialization, deterministic PRNG seed, variable-buffer-safe sample-accurate engine.
- Playable PolyBLEP oscillator + sub, 24 dB/oct ZDF low-pass filter, smooth ADSR, Poly/Mono/Legato overlapping-note glide, pitch bend, velocity, All Notes Off.
- Solen bone-cream/charcoal/terracotta resizable vector UI (880 x 540) with live waveform scope.
- Mac CI with Catalina weak `os_workgroup` check, `auval`, and `pluginval v1.0.4` strictness level 10.
