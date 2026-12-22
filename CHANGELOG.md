## v0.3.0 — Stage 3: GENERATE Engine (Dec 22, 2026)
- Added offline, rule-based GENERATE engine across 9 types (808, Bass, Lead, Pad, Pluck, Keys, Bell, Texture, FX) and 6 moods (Rage, Pluggnb, Dark, Bright, Dreamy, Gritty) with Brightness, Movement, Complexity, and Weirdness controls.
- Added procedural band-limited wavetable generator (5 synthesis families) embedded in DAW project state for bit-exact recall.
- Added silent off-audio-thread candidate renderer & audio scorer (loudness, tuning, clipping, harshness, silence, mud, clicks, low/mid/high playability, mono phase, and 24-dim near-duplicate rejection).
- Added Mutate, Breed Two Sounds (+ Set B), More Like This, Lockable Sections (OSC/FLT/ENV/MOD/PLAY), 50-step Undo/Redo, History, Favorites, 4 dynamic Named Macros per sound, LFO 1 + Env2->WT modulation, and Drag-Out / Save 48 kHz 24-bit WAV.
- Full backward compatibility with v0.1.0 and v0.2.0 saved states.

# Changelog

## v0.2.0 (Stage 2) — 2026-12-22
- **Osc 1:** Replaced PolyBLEP with a 4096-sample, 19-level band-limited mipmapped wavetable oscillator (8 original wavetables, WT Pos morphing, 1–7 voice unison with symmetric detune, stereo width, and 120 Hz mono-safe lows). Worst-case aliasing dropped from -38.1 dBc to -89.0 dBc (-91.0 dBc on C6 Saw @ 44.1 kHz).
- **Filter:** Added Solen's original **Split-Fold Filter** (phase-locked clean sub below cutoff; Wavefold, Tube Clip, or Air Smear above cutoff with post-shaper sub protection), plus Ladder 24dB (with resonance compensation) and SVF LP/BP/HP 12dB, with HQ (2x halfband OS) and Eco (1x) quality modes.
- **Envelopes:** Added dedicated Filter Envelope (Env 2) and 808 Punch pitch-drop envelope (0–36 st, 5–250 ms).
- **UI:** Redesigned 960 x 660 layout (fits under 800 px height) with live Wavetable, Filter/Split-Fold, and Output Scope displays plus units on all 30 readouts.
- **Compatibility:** Preserved all 16 Stage 1 parameter IDs/ranges with automatic v0.1.0 state migration on load.

## v0.1.0 (Stage 1 — 2026-12-22)
- Initial Stage 1 build of Xoxicoa Solen (VST3 + AU + Standalone, macOS 10.15+ universal).
- Six-stage architecture foundation: permanent parameter IDs, versioned state with embedded wavetable serialization, deterministic PRNG seed, variable-buffer-safe sample-accurate engine.
- Playable PolyBLEP oscillator + sub, 24 dB/oct ZDF low-pass filter, smooth ADSR, Poly/Mono/Legato overlapping-note glide, pitch bend, velocity, All Notes Off.
- Solen bone-cream/charcoal/terracotta resizable vector UI (880 x 540) with live waveform scope.
- Mac CI with Catalina weak `os_workgroup` check, `auval`, and `pluginval v1.0.4` strictness level 10.
