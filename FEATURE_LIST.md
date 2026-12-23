# Xoxicoa Solen v0.5.0 (Stage 5) — Feature List

**Stage 5 adds 162 original audio-audited factory presets, a built-in Preset Browser, user preset (.solen) save/load, Generate near-duplicate checking against the factory bank, and final interface polish across all 5 tabs.**

## New in v0.5.0 (Stage 5)
- **162 Original Factory Presets (Embedded in Binary):** 18 original presets per sound type across all 9 categories (**808, Bass, Lead, Pad, Pluck, Keys, Bell, Texture, FX**), tilted toward **Hard Mosh / Rage (150–170 BPM)** and **Laid-Back Pluggnb (140–160 BPM)** plus studio staples. Zero external folders required — installs automatically with the plugin.
- **Audio-Audited Preset Quality:** Every single factory preset is verified offline through Solen's AudioScorer (162/162 passed: 0 NaN, 0 silent, 0 clipping, 0 detuned, 0 near-duplicates across all same-category pairs) and uses the full Stage 4 engine (Wavetable, FM, Granular, Sample, Physical Modeling, Split-Fold, Mod Matrix, 7-FX rack, and 4 named macros).
- **Preset Browser Tab (PRESETS):** Category sidebar with counts, Mood filter chips (All, Rage, Pluggnb, Dark, Bright, Dreamy, Gritty), live text search across name/tags/description, Favorites Only filter + per-row favorite toggle, and live active engine summary.
- **Header Preset Switcher & User Presets:** Quick `<` `[Preset Name]` `>` arrows right in the top bar (clicking the name jumps straight to the Preset Browser), plus **Save .solen** and **Load .solen** user preset files (full state including custom wavetables, mod routes, FX order, macros, Scala tuning, and custom WAV samples).
- **Generate vs. Factory Library Anti-Duplicate Check:** Generate, Mutate, Breed, and More Like This now compare candidates against the factory preset library (same sound type) in addition to your recent session history.
- **Final Interface Polish (1060x740 default, resizable):**
  - Live **Filter / Split-Fold Frequency Response Display** inside the Filter card showing Ladder 24dB, SVF LP/BP/HP, and Split-Fold (Wavefold / Tube Clip / Air Smear) in real time.
  - Real **modulation ring arcs** around modulated knobs (plus sage indicator dot).
  - Live **active FX count badge** on the FX tab (e.g. `FX (2)`).
  - Cleaned-up status bar (fixed duplicate patch name) and widened OSC 1 source selector (fixed `Gen...` truncation).

## Full Engine (Stages 1–4 Included)
- **3 Oscillator Slots** — each switchable between **Wavetable** (8 built-in mipmapped tables + procedural/hand-drawn custom tables), **FM**, **Granular**, **Sample** (6 built-in procedural instruments + custom WAV import), and **Physical Modeling** (Karplus-Strong), plus clean **Sub** and **Noise** (White, Pink, Air, Vinyl).
- **Hand Wave Editor** (WAVE tab) — draw 8 morphable frames by hand with Smooth, Normalize, Invert, Sine/Saw/Square, and Seed from Bank.
- **Solen Original Split-Fold Filter** (phase-locked clean sub below cutoff + Wavefold / Tube Clip / Air Smear above cutoff) + Ladder 24dB and SVF LP/BP/HP.
- **Drag-and-Drop Modulation Matrix** (MOD tab) — 11 sources (Env 1–3, LFO 1–2 with tempo sync, Macros 1–4, Velocity, Controlled Randomness with Random Lock) to 23 destinations.
- **Reorderable 7-Effect Rack** (FX tab) — Distortion, Chorus, Phaser, Delay (tempo sync), Reverb, 3-Band EQ, Compressor.
- **GENERATE Engine** — 9 sound types x 6 moods, offline audio scoring, Mutate, Breed, More Like This, Section Locks, 4 named macros, Undo/Redo, Favorites, and Drag-out WAV (48 kHz / 24-bit).
- **Microtuning** — 12-TET, Just Intonation, Werckmeister III, 24-TET, and custom Scala (`.scl`) import.
- **Mac Universal (Apple Silicon + Intel), Catalina 10.15+ compatible, VST3 + AU.**
