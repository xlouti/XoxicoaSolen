## v1.0.1 — Hotfix (macOS Generate / Scoring Crash Fix) — 2026-12-22
- **Fixed crash during `GENERATE` / `SCORING...` on macOS:** With 16 voices in v1.0.0, `sizeof(SolenEngine)` reached 444,928 bytes (~434.5 KB). On macOS, secondary `std::thread` pthreads default to a 512 KB stack, so stack-allocating `SolenEngine` inside `PatchGenerator` and `FactoryPresetBank` (nested ~869 KB when `generateBest` called `getReferencePresetFingerprints`) overflowed the worker thread stack (`EAccessViolation` in `libsystem_pthread.dylib`).
- **Heap-allocated offline scoring engines:** Moved all 6 stack-allocated `SolenEngine` instances in `PatchGenerator.h` (`getReferencePresetFingerprints`, `generateBest`, `mutateBest`, `breedBest`, `WavExporter::exportPatchToWav`) and `FactoryPresets.h` (`getFingerprintsForType`) to `std::make_unique<SolenEngine>()`.
- **4 MB generator worker stack:** Replaced raw `std::thread workerThread_` with `juce::Thread` configured with an explicit 4 MB stack (`4 * 1024 * 1024` bytes).
- **Thread-safety hardening:** `FactoryPresetBank::getFingerprintsForType` now returns by value (no dangling reference after mutex release), and `activePatchData_` / `audioInBlock_` use `std::memory_order_seq_cst` for strict cross-thread retired-data reclamation ordering.
- **Regression tests (`SolenHotfixTests`):** Verified Generate, Mutate, Breed, More Like This, and WAV export across all 9 sound types inside an explicit 512 KB `pthread` stack (matching macOS Catalina), plus dual-instance Hand Wave Editor -> Generate with concurrent real-time `processBlock` under both Release and `-fsanitize=address,undefined`.

## v1.0.0 — Stage 6 (Final Release Candidate)
- **Persistent Preset Favorites:** Factory preset favorites now save atomically to `favorites.json` in the user's application data directory (`~/Library/Application Support/Xoxicoa/Solen/favorites.json` on macOS) and persist across DAW restarts.
- **CPU & Memory Optimizations:** Added L1-resident 4096-point `FastSinLUT`, minimax `fastExp2f`, `[7/6]` Pade `fastTanhf`, `fastTanPiF`, per-voice cached envelope/glide/unison/pitch/filter-`g` coefficients, and fast FX math — reducing 8-voice CPU usage by **~15–48%** across all Stage 2–5 workloads, all 5 oscillator modes, and the full 7-FX rack (with `1.000000` correlation vs. v0.5.0).
- **16-Voice Polyphony:** Expanded polyphony from 12 to 16 voices with smooth voice stealing.
- **Stage 6 Verification Suite (`17/17 PASS`):** Verified FL-style randomized variable buffer sizes (`0.00e+00` diff), multi sample rates (44.1/48/88.2/96 kHz, `0.000` cents tuning error, `-92.4 dBc` worst saw aliasing), v0.1.0–v0.5.0 state recall, Random Lock deterministic export (`0.00e+00` diff), 104-parameter automation torture, sustain/legato/All-Notes-Off stability, 4 parallel instances, and full 162-preset audit.
- **Blind Serum 2 Comparison Kit & Manual:** Delivered 20 unedited `-14.0 LUFS` Solen Generate WAVs, `build_blind_test.py`, `SOLEN_MANUAL.md`, `KNOWN_LIMITS.md`, and final `FL_CHECKLIST.txt`.

## v0.5.0 (Stage 5 — 162 Original Factory Presets & Final Interface Polish) — 2026-12-22
- Added 162 original, audio-audited factory presets embedded directly in the binary (18 per type across all 9 categories: 808, Bass, Lead, Pad, Pluck, Keys, Bell, Texture, FX), tailored for Hard Mosh / Rage (150–170 BPM) and Laid-Back Pluggnb (140–160 BPM).
- Added built-in Preset Browser tab (PRESETS) with category sidebar, mood filter chips, live text search, Favorites Only toggle, active engine summary, and `.solen` user preset Save/Load.
- Added `<` `[Preset Name]` `>` preset switcher arrows in the top bar.
- Integrated the factory preset library into Generate's offline near-duplicate check.
- Final interface polish: live Filter / Split-Fold frequency response curve display, modulation ring arcs on knobs, live active FX count badge on the FX tab, fixed duplicate patch name in status bar, and fixed `Gen...` combo truncation.
- Updated Mac CI release notes to accurately describe v0.5.0.

## v0.4.0 (2026-12-22) - Stage 4: Full Synth Engine
- 3 oscillator slots (Osc 1-3) with 5 modes each: Wavetable, FM, Granular, Sample (6 built-in original samples + optional WAV load), and Physical Modeling, plus phase-locked mono Sub and 4-type Noise generator.
- Interactive Hand Wave Editor (WAVE EDIT tab) with 8-frame freehand drawing, Smooth/Normalize/Invert/Seed tools, off-audio-thread mipmap rebuilds, and bit-exact DAW state recall.
- Full Drag-and-Drop Modulation Matrix (11 sources: Env 1-3, LFO 1-2 with tempo sync, 4 Macros, Velocity, Controlled Randomness with Random Lock deterministic export parity).
- Reorderable 7-effect stereo rack: Distortion, Chorus, Phaser, tempo-synced Delay, Reverb, 3-Band EQ, and Compressor.
- Microtuning (12-TET, Just Intonation, Werckmeister III, 24-TET, and custom .scl Scala files).
- Stage 4 Generate engine integration + tuned 808 near-duplicate diversity (35.6% near-dup, down from 93% in v0.3.0).
- Clean 4-tab ceramic UI (1040x730 default, resizable).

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
