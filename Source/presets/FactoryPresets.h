#pragma once
#include "../Params.h"
#include "../State.h"
#include "../gen/PatchGenerator.h"
#include "../gen/WavetableGenerator.h"
#include "../gen/AudioScorer.h"
#include <array>
#include <memory>
#include <mutex>
#include <vector>

namespace solen {

struct FactoryPresetMeta {
    int index = 0;
    juce::String name;
    SoundType type = SoundType::S808;
    SoundMood mood = SoundMood::Rage;
    juce::String tags;
    juce::String description;
};

class FactoryPresetBank {
public:
    static constexpr int kPresetsPerType = 18;
    static constexpr int kNumPresets = kNumSoundTypes * kPresetsPerType; // 162

    static const FactoryPresetBank& instance()
    {
        static const FactoryPresetBank bank;
        return bank;
    }

    int size() const noexcept { return static_cast<int>(metas_.size()); }

    const FactoryPresetMeta& meta(int index) const noexcept
    {
        const int idx = std::clamp(index, 0, size() - 1);
        return metas_[static_cast<size_t>(idx)];
    }

    const std::vector<FactoryPresetMeta>& allMeta() const noexcept { return metas_; }

    PatchRecipe buildRecipe(int index) const
    {
        const int idx = std::clamp(index, 0, size() - 1);
        const auto& m = metas_[static_cast<size_t>(idx)];
        const int typeIdx = static_cast<int>(m.type);
        const int subIdx = idx % kPresetsPerType;

        PatchRecipe r;
        r.name = m.name;
        r.type = m.type;
        r.mood = m.mood;
        r.seed = 0x501E5F0000000000ULL + static_cast<uint64_t>(idx + 1) * 0x9E3779B97F4A7C15ULL;
        r.isGenerated = false;
        r.macros = PatchGenerator::buildTypeMacros(m.type);
        r.fxOrder = { 0, 1, 2, 3, 4, 5, 6 };

        // Neutral Stage 4 baseline
        EngineParams& p = r.params;
        p.qualityMode = 0;
        p.masterGainDb = -3.0f;
        p.velSens = 0.65f;
        p.pitchBendRange = 12;
        p.osc1Mode = 0;
        p.osc1Semi = 0;
        p.osc1WtSource = 0;
        p.osc2Level = 0.0f;
        p.osc3Level = 0.0f;
        p.noiseLevel = 0.0f;
        p.lfo1Sync = 0;
        p.lfo2Sync = 0;
        p.tuningMode = 0;

        switch (typeIdx) {
            case 0: build808(subIdx, r); break;
            case 1: buildBass(subIdx, r); break;
            case 2: buildLead(subIdx, r); break;
            case 3: buildPad(subIdx, r); break;
            case 4: buildPluck(subIdx, r); break;
            case 5: buildKeys(subIdx, r); break;
            case 6: buildBell(subIdx, r); break;
            case 7: buildTexture(subIdx, r); break;
            case 8: buildFX(subIdx, r); break;
            default: break;
        }

        // If preset uses a custom procedural wavetable, synthesize it deterministically
        if (p.osc1WtSource == 1) {
            const float bright = (m.mood == SoundMood::Bright || m.mood == SoundMood::Rage) ? 0.72f
                               : (m.mood == SoundMood::Dark) ? 0.35f : 0.55f;
            const float comp   = 0.45f + 0.03f * static_cast<float>(subIdx % 10);
            const float weird  = (m.mood == SoundMood::Gritty) ? 0.45f : 0.22f;
            r.customWt = WavetableGenerator::generate(m.type, m.mood, bright, comp, weird, r.seed);
        }

        return r;
    }

    // Lazily computes and caches fingerprints for all 18 presets of a given SoundType
    // so Generate can reject near-duplicates against the factory library with near-zero overhead.
    std::vector<AudioFingerprint> getFingerprintsForType(SoundType type) const
    {
        const int ti = std::clamp(static_cast<int>(type), 0, kNumSoundTypes - 1);
        std::lock_guard<std::mutex> lk(fpMutex_);
        auto& cache = typeFingerprints_[static_cast<size_t>(ti)];
        if (!cache.empty())
            return cache;

        auto eng = std::make_unique<SolenEngine>();
        const int start = ti * kPresetsPerType;
        cache.reserve(kPresetsPerType);
        for (int i = 0; i < kPresetsPerType; ++i) {
            auto rec = buildRecipe(start + i);
            RuntimePatchData rpd = buildRuntimeDataForRecipe(rec);
            auto rep = AudioScorer::evaluatePatch(*eng, rec.params, &rpd, rec.type);
            if (rep.fingerprint.valid)
                cache.push_back(rep.fingerprint);
        }
        return cache;
    }

    static RuntimePatchData buildRuntimeDataForRecipe(const PatchRecipe& rec)
    {
        RuntimePatchData rpd;
        if (rec.customWt.frameCount > 0 && !rec.customWt.samples.empty())
            rpd.customWt = CustomWavetable::buildFromEmbedded(rec.customWt);
        rpd.macros = rec.macros;
        rpd.hasMacroRoutes = true;
        rpd.fxOrder = rec.fxOrder;
        rpd.numModRoutes = std::min(static_cast<int>(rec.modRoutes.size()), kMaxModRoutes);
        for (int i = 0; i < rpd.numModRoutes; ++i)
            rpd.modRoutes[static_cast<size_t>(i)] = rec.modRoutes[static_cast<size_t>(i)];
        return rpd;
    }

private:
    FactoryPresetBank()
    {
        metas_.reserve(kNumPresets);
        auto add = [&](const char* name, SoundType type, SoundMood mood, const char* tags, const char* desc) {
            FactoryPresetMeta m;
            m.index = static_cast<int>(metas_.size());
            m.name = name;
            m.type = type;
            m.mood = mood;
            m.tags = tags;
            m.description = desc;
            metas_.push_back(std::move(m));
        };

        // ==================== 0. 808 (18) ====================
        add("Spinz Furnace",      SoundType::S808, SoundMood::Rage,    "Rage,Mosh,Punch,Split-Fold",   "Classic Atlanta Spinz-lane 808 with tube-clipped upper harmonics and locked sub");
        add("Mosh Pit Sub",       SoundType::S808, SoundMood::Rage,    "Rage,Mosh,Wavefold,Hard",      "Aggressive wavefolded mosh 808 built for 160 BPM rage hooks");
        add("Pluggnb Velvet 808", SoundType::S808, SoundMood::Pluggnb, "Pluggnb,Warm,Clean,Glide",     "Silky round pluggnb 808 with gentle glide and warm low-mid bloom");
        add("Zay Crunch 808",     SoundType::S808, SoundMood::Gritty,  "Rage,Gritty,Short,Punch",      "Tight short-decay crunch 808 that punches through dense supersaws");
        add("Anvil Drop 808",     SoundType::S808, SoundMood::Dark,    "Dark,Trap,FM,Hard",            "FM-edged sub drop with steep 18-st transient hammer");
        add("Silk Glide 808",     SoundType::S808, SoundMood::Pluggnb, "Pluggnb,Dreamy,Legato,Sub",    "Legato-gliding pure sub with airy top-end sheen");
        add("Tarmac Splitter",    SoundType::S808, SoundMood::Rage,    "Rage,Split-Fold,Dist,Mosh",    "Split-Fold wavefold 808 with post-filter tube saturation");
        add("Hollow Block 808",   SoundType::S808, SoundMood::Dark,    "Dark,Hollow,WT,Trap",          "Hollow odd-harmonic 808 with resonant low-pass growl");
        add("Chrome Thump",       SoundType::S808, SoundMood::Bright,  "Bright,FM,Punch,Modern",       "Metallic FM attack click over a clean mono sub core");
        add("Cloud Nine 808",     SoundType::S808, SoundMood::Dreamy,  "Pluggnb,Dreamy,Warm,Long",     "Long-tail dreamy 808 for laid-back 145 BPM melodies");
        add("Riot Clip 808",      SoundType::S808, SoundMood::Gritty,  "Rage,Gritty,Clip,Mosh",        "Hard-clipped upper band over phase-locked 45 Hz chest weight");
        add("Viper Slide 808",    SoundType::S808, SoundMood::Rage,    "Rage,Glide,Legato,Bite",       "Fast legato slide 808 with mid-range harmonic bite");
        add("Obsidian Low",       SoundType::S808, SoundMood::Dark,    "Dark,Sub,Clean,Trap",          "Deep dark sub 808 with Ladder 24dB warmth and zero mud");
        add("Soda Pop 808",       SoundType::S808, SoundMood::Pluggnb, "Pluggnb,Bright,Bouncy,Short",  "Bouncy short pluggnb 808 with crisp pitch-drop snap");
        add("Cinder Growl 808",   SoundType::S808, SoundMood::Gritty,  "Gritty,Rage,WT,Fold",          "Custom procedural wavetable 808 with gritty upper fold");
        add("Peach Coast 808",    SoundType::S808, SoundMood::Pluggnb, "Pluggnb,Warm,Tube,Smooth",     "Smooth tube-warmed 808 tailored for lush chords");
        add("Gargoyle Sub",       SoundType::S808, SoundMood::Dark,    "Dark,Rage,Sub,Heavy",          "Heavy dark sub with resonant 24dB filter contour");
        add("Static Hammer 808",  SoundType::S808, SoundMood::Rage,    "Rage,Noise,Punch,Mosh",        "Transient pink-noise slap layered onto a hard rage 808");

        // ==================== 1. BASS (18) ====================
        add("Rage Chainsaw",      SoundType::Bass, SoundMood::Rage,    "Rage,Mosh,Saw,Split-Fold",     "Unison rage bass with Split-Fold wavefold and locked mono sub");
        add("Reese Asphalt",      SoundType::Bass, SoundMood::Dark,    "Dark,Reese,Unison,Trap",       "Detuned dual-oscillator dark Reese bass with slow filter drift");
        add("Pluggnb Moog",       SoundType::Bass, SoundMood::Pluggnb, "Pluggnb,Warm,Ladder,Smooth",   "Round Ladder 24dB analog bass for bouncy pluggnb progressions");
        add("FM Gutter Bass",     SoundType::Bass, SoundMood::Gritty,  "Gritty,Rage,FM,Hard",          "Metallic FM bass with snappy Env2 bite and tube drive");
        add("Subzero Glide",      SoundType::Bass, SoundMood::Dark,    "Dark,Legato,Sub,Clean",        "Thick legato bass with subtle octave-up formant layer");
        add("Neon Acid Line",     SoundType::Bass, SoundMood::Bright,  "Bright,Acid,Reso,Rage",        "Resonant squelchy acid bass driven through Split-Fold Tube");
        add("Velvet Fretless",    SoundType::Bass, SoundMood::Pluggnb, "Pluggnb,Dreamy,Chorus,Warm",   "Warm chorused synth bass for smooth 148 BPM hooks");
        add("Sledgehammer Saw",   SoundType::Bass, SoundMood::Rage,    "Rage,Mosh,Hard,Dist",          "Triple-oscillator stacked saw bass with hard-clip distortion");
        add("Karplus Slap Bass",  SoundType::Bass, SoundMood::Bright,  "Bright,PhysMod,Pluck,Funk",    "Physical-modeled plucked bass reinforced with clean sine sub");
        add("Phantom Reese",      SoundType::Bass, SoundMood::Dreamy,  "Dreamy,Reese,Phaser,Wide",     "Wide phased Reese bass with slow LFO wavetable motion");
        add("Iron Crank",         SoundType::Bass, SoundMood::Gritty,  "Gritty,FM,Fold,Rage",          "Gritty folded FM bass with mid-range snarl");
        add("Brass Floor",        SoundType::Bass, SoundMood::Dark,    "Dark,Sample,Brass,Trap",       "Analog Brass sample layered with sub and Ladder filter");
        add("Glitch Sub Pulse",   SoundType::Bass, SoundMood::Gritty,  "Gritty,WT,Motion,Weird",       "Procedural wavetable bass with LFO2 cutoff pulse");
        add("Honey Low",          SoundType::Bass, SoundMood::Pluggnb, "Pluggnb,Warm,Clean,Sub",       "Clean honey-warm pluggnb bass that leaves room for bells");
        add("Mosh Reactor",       SoundType::Bass, SoundMood::Rage,    "Rage,Mosh,Unison,Comp",        "Compressed wall-of-sound rage bass with octave layer");
        add("Glass Sub Growl",    SoundType::Bass, SoundMood::Bright,  "Bright,WT,Split-Fold,Modern",  "Hollow Glass wavetable bass with bright Air Smear top");
        add("Nocturne Drone Bass",SoundType::Bass, SoundMood::Dark,    "Dark,Pad-Bass,Slow,Trap",      "Slow-blooming dark bass for moody intros and bridges");
        add("Cobra Snarl",        SoundType::Bass, SoundMood::Rage,    "Rage,Legato,FM,Dist",          "Fast-gliding FM rage bass with aggressive upper mid bite");

        // ==================== 2. LEAD (18) ====================
        add("Glokk Fang Saw",     SoundType::Lead, SoundMood::Rage,    "Rage,Mosh,Supersaw,Hard",      "Razor-sharp 5-voice rage supersaw with Split-Fold edge");
        add("Pluggnb Whistle",    SoundType::Lead, SoundMood::Pluggnb, "Pluggnb,Glide,Clean,Dreamy",   "Silky legato pluggnb whistle lead with lush delay and reverb");
        add("Plasma Scream",      SoundType::Lead, SoundMood::Rage,    "Rage,FM,Mosh,Dist",            "High-energy FM + Rage Saw hybrid lead for 165 BPM drops");
        add("Starlight Glide",    SoundType::Lead, SoundMood::Dreamy,  "Pluggnb,Dreamy,Bell,Glide",    "Dreamy bell-tinged glide lead with stereo chorus shimmer");
        add("Viper Square",       SoundType::Lead, SoundMood::Dark,    "Dark,Trap,Square,Legato",      "Hollow dark square lead with subtle vibrato and tape delay");
        add("Hyperion Stack",     SoundType::Lead, SoundMood::Bright,  "Bright,Rage,Unison,Wide",      "Wide 7-voice anthem lead with octave-up air layer");
        add("Tine Soloist",       SoundType::Lead, SoundMood::Pluggnb, "Pluggnb,Sample,Warm,Keys",     "Ceramic Tine sample + wavetable lead for soulful counter-melodies");
        add("Acid Razor",         SoundType::Lead, SoundMood::Gritty,  "Gritty,Rage,Reso,Fold",        "Resonant wavefolded acid lead with snappy pitch-envelope bite");
        add("Bowed Neon",         SoundType::Lead, SoundMood::Dark,    "Dark,Sample,String,Emotional", "Bowed String sample fused with detuned saw for dark trap leads");
        add("Crystal Arp Lead",   SoundType::Lead, SoundMood::Bright,  "Bright,Pluggnb,FM,Crisp",      "Crisp glassy FM lead that cuts cleanly through 808s");
        add("Mosh Siren",         SoundType::Lead, SoundMood::Rage,    "Rage,Mosh,Glide,Phaser",       "Phased gliding rage siren with aggressive tube distortion");
        add("Velvet Flute",       SoundType::Lead, SoundMood::Pluggnb, "Pluggnb,Dreamy,Air,Soft",      "Airy breath-noise flute lead for laid-back pluggnb melodies");
        add("Chrome Buzz",        SoundType::Lead, SoundMood::Gritty,  "Gritty,WT,Metallic,Rage",      "Metallic Fold wavetable lead with fast LFO grit");
        add("Solar Flare Lead",   SoundType::Lead, SoundMood::Bright,  "Bright,Split-Fold,Wide,Pop",   "Bright Air-Smear lead with lush hall tail");
        add("Shadow Koto Lead",   SoundType::Lead, SoundMood::Dark,    "Dark,PhysMod,Pluck-Lead,Trap", "Physical-modeled string lead with dark resonant filter");
        add("Peach Ribbon",       SoundType::Lead, SoundMood::Pluggnb, "Pluggnb,Warm,Chorus,Legato",   "Warm chorused ribbon lead with gentle velocity brightness");
        add("Cyber Fang",         SoundType::Lead, SoundMood::Rage,    "Rage,WT,Custom,Mosh",          "Custom procedural wavetable rage lead with dual-osc bite");
        add("Dream Choir Lead",   SoundType::Lead, SoundMood::Dreamy,  "Dreamy,Sample,Choir,Lush",     "Glass Choir sample lead floating over stereo delay");

        // ==================== 3. PAD (18) ====================
        add("Pluggnb Heaven",     SoundType::Pad,  SoundMood::Pluggnb, "Pluggnb,Dreamy,Lush,Chorus",   "Signature lush pluggnb chord pad with warm chorus and velvet air");
        add("Dark Cathedral",     SoundType::Pad,  SoundMood::Dark,    "Dark,Trap,Choir,Reverb",       "Haunting Glass Choir + formant pad for dark minor intros");
        add("Rage Storm Wall",    SoundType::Pad,  SoundMood::Rage,    "Rage,Mosh,Wide,Saw",           "Massive detuned rage pad with Split-Fold Air Smear energy");
        add("Granular Mist",      SoundType::Pad,  SoundMood::Dreamy,  "Dreamy,Granular,Ambient,Soft", "Evolving granular cloud pad with gentle stereo drift");
        add("Amber Tape Pad",     SoundType::Pad,  SoundMood::Pluggnb, "Pluggnb,Warm,Vinyl,LoFi",      "Warm vinyl-dusted analog pad for nostalgic 145 BPM beats");
        add("Ice Palace",         SoundType::Pad,  SoundMood::Bright,  "Bright,Bell,Shimmer,Wide",     "Crystalline high-register shimmer pad with octave bell layer");
        add("Midnight Brass Pad", SoundType::Pad,  SoundMood::Dark,    "Dark,Sample,Brass,Warm",       "Slow-swelling Analog Brass pad through Ladder 24dB");
        add("Phased Horizon",     SoundType::Pad,  SoundMood::Dreamy,  "Dreamy,Phaser,Motion,Pluggnb", "Lush stereo phaser pad with dual-LFO wavetable morph");
        add("Gritty Industrial",  SoundType::Pad,  SoundMood::Gritty,  "Gritty,Rage,Fold,Dark",        "Saturated metallic pad with controlled upper wavefold");
        add("Silk Strings",       SoundType::Pad,  SoundMood::Pluggnb, "Pluggnb,Sample,Strings,Warm",  "Silky Bowed String sample pad with spacious hall reverb");
        add("Aurora Bloom",       SoundType::Pad,  SoundMood::Bright,  "Bright,Granular,Dreamy,Air",   "Bright granular bloom pad that opens gracefully on sustain");
        add("Hollow Void",        SoundType::Pad,  SoundMood::Dark,    "Dark,WT,Hollow,Subtle",        "Hollow Glass wavetable pad with eerie bandpass movement");
        add("Neon Cloud 9",       SoundType::Pad,  SoundMood::Pluggnb, "Pluggnb,Bright,Chorus,Chords", "Bouncy bright pluggnb chord pad with crisp transient air");
        add("Solen Formant Choir",SoundType::Pad,  SoundMood::Dreamy,  "Dreamy,Formant,Sample,Vocal",  "Airy Formant sample + Solen Formant wavetable vocal pad");
        add("Cinder Haze",        SoundType::Pad,  SoundMood::Gritty,  "Gritty,WT,Custom,LoFi",        "Procedural wavetable haze pad with warm tube saturation");
        add("Velvet Nebula",      SoundType::Pad,  SoundMood::Dreamy,  "Dreamy,FM,Warm,Slow",          "Warm low-index FM pad with slow stereo pan modulation");
        add("Mosh Swell",         SoundType::Pad,  SoundMood::Rage,    "Rage,Bright,Unison,Swell",     "High-impact unison saw pad built for rage build-ups");
        add("Twilight Glass",     SoundType::Pad,  SoundMood::Dark,    "Dark,Pluggnb,Glass,Delay",     "Moody glass pad with rhythmic dotted-eighth delay");

        // ==================== 4. PLUCK (18) ====================
        add("Pluggnb Crystal",    SoundType::Pluck, SoundMood::Pluggnb,"Pluggnb,Bright,Bounce,Clean",   "Bouncy crystalline pluggnb pluck with sparkling delay tail");
        add("Rage Staccato",      SoundType::Pluck, SoundMood::Rage,   "Rage,Mosh,Saw,Hard",           "Punchy unison rage pluck that slices through heavy 808s");
        add("Karplus Harp",       SoundType::Pluck, SoundMood::Dreamy, "Pluggnb,PhysMod,Harp,Lush",    "Physical-modeled harp pluck with warm chorus and hall");
        add("Kalimba Dew",        SoundType::Pluck, SoundMood::Pluggnb,"Pluggnb,Sample,Mallet,Organic", "Mallet Kalimba sample + sine sub pluck for organic bounce");
        add("Dark Marimba",       SoundType::Pluck, SoundMood::Dark,   "Dark,Trap,FM,Woody",           "Woody dark FM pluck with tight Ladder 24dB snap");
        add("Neon Arp Pin",       SoundType::Pluck, SoundMood::Bright, "Bright,Arp,Crisp,Modern",      "Ultra-snappy arp pluck with crisp pitch-drop transient");
        add("Chrome Pick",        SoundType::Pluck, SoundMood::Gritty, "Gritty,Rage,Metallic,Fold",    "Metallic folded pluck with aggressive mid-range clank");
        add("Velvet Guitar",      SoundType::Pluck, SoundMood::Pluggnb,"Pluggnb,PhysMod,Warm,Guitar",  "Warm physical-modeled nylon pluck for chill 150 BPM loops");
        add("Acid Bleep Pluck",   SoundType::Pluck, SoundMood::Rage,   "Rage,Reso,Acid,Short",         "Resonant short acid pluck with Split-Fold tube grit");
        add("Starlight Pizz",     SoundType::Pluck, SoundMood::Dreamy, "Dreamy,Bright,Bell,Delay",     "Sparkling bell-pizzicato pluck with wide stereo ping-pong");
        add("Shadow Koto",        SoundType::Pluck, SoundMood::Dark,   "Dark,PhysMod,Trap,Sharp",      "Dark East-meets-Atlanta plucked string with tense overtones");
        add("Bubblegum Pluck",    SoundType::Pluck, SoundMood::Pluggnb,"Pluggnb,Bright,Cute,Bouncy",    "Playful rounded FM pluck for upbeat pluggnb melodies");
        add("Iron Mandolin",      SoundType::Pluck, SoundMood::Gritty, "Gritty,PhysMod,Dist,Rage",     "Distorted physical-modeled string pluck for mosh riffs");
        add("Glass Droplet",      SoundType::Pluck, SoundMood::Bright, "Bright,WT,Glass,Clean",        "Pure Hollow Glass wavetable pluck with silky reverb");
        add("Midnight Clav",      SoundType::Pluck, SoundMood::Dark,   "Dark,FM,Funk,Tight",           "Tight dark FM clavinet pluck with velocity filter snap");
        add("Peach Sitar",        SoundType::Pluck, SoundMood::Pluggnb,"Pluggnb,WT,Phaser,Exotic",      "Phased resonant wavetable pluck with dreamy tail");
        add("Cyber Snap",         SoundType::Pluck, SoundMood::Rage,   "Rage,WT,Custom,Punch",         "Custom procedural wavetable pluck with hard transient punch");
        add("Cloud Harp",         SoundType::Pluck, SoundMood::Dreamy, "Dreamy,Granular,Soft,Ambient", "Soft granular-backed harp pluck floating in reverb");

        // ==================== 5. KEYS (18) ====================
        add("Pluggnb Rhodes",     SoundType::Keys, SoundMood::Pluggnb, "Pluggnb,Warm,EP,Chorus",       "Warm vintage pluggnb electric piano with glassy tine attack");
        add("Ceramic Tine EP",    SoundType::Keys, SoundMood::Pluggnb, "Pluggnb,Sample,Tine,Clean",    "Built-in Ceramic Tine sample layered with FM bell warmth");
        add("Dreamy DX Tines",    SoundType::Keys, SoundMood::Dreamy,  "Pluggnb,Dreamy,FM,Shimmer",    "Classic lush FM tine keys with stereo chorus and shimmer");
        add("Dark Piano Noir",    SoundType::Keys, SoundMood::Dark,    "Dark,Trap,Moody,LoFi",         "Moody dark trap keys with vinyl dust and warm Ladder cut");
        add("Rage Synth Brass",   SoundType::Keys, SoundMood::Rage,    "Rage,Mosh,Brass,Stabs",        "Punchy rage chord-stab keys with Split-Fold Tube saturation");
        add("Amber Wurlie",       SoundType::Keys, SoundMood::Pluggnb, "Pluggnb,Warm,Drive,Soul",      "Soulful barky electric keys with gentle tube overdrive");
        add("Crystal Celesta",    SoundType::Keys, SoundMood::Bright,  "Bright,Pluggnb,Bell,Keys",     "Sparkling celesta keys with airy top octave");
        add("LoFi Tape Keys",     SoundType::Keys, SoundMood::Dreamy,  "Dreamy,Vinyl,LoFi,Chorus",     "Wobbly tape-drifted keys with cozy low-pass warmth");
        add("Gothic Organ",       SoundType::Keys, SoundMood::Dark,    "Dark,Trap,Organ,Hollow",       "Hollow dark organ keys for menacing minor chord progressions");
        add("Neon Polysynth",     SoundType::Keys, SoundMood::Bright,  "Bright,80s,Unison,Wide",       "Wide glossy polysynth keys with crisp filter envelope");
        add("Gritty Clav Keys",   SoundType::Keys, SoundMood::Gritty,  "Gritty,FM,Dist,Funk",          "Gritty overdriven clav keys with snappy decay");
        add("Velvet Chord Pad",   SoundType::Keys, SoundMood::Pluggnb, "Pluggnb,Lush,Soft,Chords",     "Soft attack chord keys designed for stacked 9th voicings");
        add("Glass Marimba Keys", SoundType::Keys, SoundMood::Bright,  "Bright,Sample,Mallet,Clean",   "Mallet Kalimba + Glass Choir hybrid keys");
        add("Mosh Stabs",         SoundType::Keys, SoundMood::Rage,    "Rage,Mosh,Unison,Hard",        "Aggressive detuned chord stabs for high-BPM rage hooks");
        add("Midnight Bowed Keys",SoundType::Keys, SoundMood::Dark,    "Dark,Sample,String,Emotional", "Bowed String + warm sine keys for emotional trap hooks");
        add("Sunset FM Keys",     SoundType::Keys, SoundMood::Pluggnb, "Pluggnb,FM,Warm,Phaser",       "Phased warm FM keys with gentle stereo movement");
        add("Chrome Harpsichord", SoundType::Keys, SoundMood::Gritty,  "Gritty,PhysMod,Bright,Sharp",  "Physical-modeled bright metallic harpsichord keys");
        add("Cloud Nine Piano",   SoundType::Keys, SoundMood::Dreamy,  "Dreamy,Pluggnb,Reverb,Lush",   "Spacious cloud-soaked keys with delicate harmonic bloom");

        // ==================== 6. BELL (18) ====================
        add("Pluggnb Fairy Bell", SoundType::Bell, SoundMood::Pluggnb, "Pluggnb,Bright,Signature,Lush", "Signature twinkling pluggnb bell with silky delay and air");
        add("Glass Chime",        SoundType::Bell, SoundMood::Bright,  "Bright,Glass,Clean,Crystal",   "Pure crystal glass chime with sparkling FM overtones");
        add("Dark Trap Bell",     SoundType::Bell, SoundMood::Dark,    "Dark,Trap,Haunting,FM",        "Haunting minor-key Atlanta trap bell with eerie decay");
        add("Rage Cyber Bell",    SoundType::Bell, SoundMood::Rage,    "Rage,Mosh,Metallic,Fold",      "Aggressive wavefolded metallic bell for rage counter-melodies");
        add("Celestial Musicbox", SoundType::Bell, SoundMood::Dreamy,  "Pluggnb,Dreamy,Cute,Delicate", "Delicate musicbox bell with warm chorus halo");
        add("Ceramic Glock",      SoundType::Bell, SoundMood::Bright,  "Bright,Sample,Tine,Crisp",     "Ceramic Tine + Plugg Bell hybrid glockenspiel");
        add("Cursed Tubular",     SoundType::Bell, SoundMood::Dark,    "Dark,Deep,Reverb,Trap",        "Deep ominous tubular bell with cavernous hall reverb");
        add("Starlight Chime",    SoundType::Bell, SoundMood::Pluggnb, "Pluggnb,Dreamy,Wide,Shimmer",  "Wide stereo starlight bell with octave shimmer");
        add("Rusty Anvil Bell",   SoundType::Bell, SoundMood::Gritty,  "Gritty,Rage,Dist,Metallic",    "Gritty distorted industrial bell with sharp attack");
        add("Kalimba Bell",       SoundType::Bell, SoundMood::Pluggnb, "Pluggnb,Sample,Warm,Organic",  "Warm Kalimba sample fused with glassy FM chime");
        add("Frost Crystal",      SoundType::Bell, SoundMood::Bright,  "Bright,FM,Icy,Delay",          "Icy high-harmonic FM bell with rhythmic delay echoes");
        add("Velvet Vibraphone",  SoundType::Bell, SoundMood::Pluggnb, "Pluggnb,Warm,Vibrato,Lush",    "Smooth vibraphone bell with gentle LFO tremolo");
        add("Neon Laser Bell",    SoundType::Bell, SoundMood::Rage,    "Rage,Bright,Punch,Sharp",      "Punchy pitch-drop laser bell for futuristic rage beats");
        add("Hollow Temple Bell", SoundType::Bell, SoundMood::Dark,    "Dark,WT,Hollow,Ambient",       "Hollow resonant temple bell with slow wavetable decay");
        add("Sugar Plugg Bell",   SoundType::Bell, SoundMood::Pluggnb, "Pluggnb,Bright,Bouncy,Sweet",  "Sweet bouncy pluggnb bell that sits effortlessly in a mix");
        add("Chrome Gonglet",     SoundType::Bell, SoundMood::Gritty,  "Gritty,WT,Custom,Metallic",    "Custom procedural wavetable metallic bell with fold grit");
        add("Aurora Windchime",   SoundType::Bell, SoundMood::Dreamy,  "Dreamy,Granular,Air,Soft",     "Soft granular-backed windchime bell with airy tail");
        add("Karplus Bell",       SoundType::Bell, SoundMood::Bright,  "Bright,PhysMod,Resonant,Pure", "Physical-modeled resonant struck bell");

        // ==================== 7. TEXTURE (18) ====================
        add("Granular Rain",      SoundType::Texture, SoundMood::Dreamy, "Dreamy,Granular,Ambient,Soft", "Shimmering granular rain bed for atmospheric intros");
        add("Vinyl Attic Haze",   SoundType::Texture, SoundMood::Pluggnb,"Pluggnb,Vinyl,LoFi,Warm",     "Cozy vinyl-textured chord bed with subtle tape drift");
        add("Dark Alley Drone",   SoundType::Texture, SoundMood::Dark,   "Dark,Trap,Drone,Eerie",        "Brooding dark trap drone with slow bandpass sweep");
        add("Rage Static Bed",    SoundType::Texture, SoundMood::Rage,   "Rage,Gritty,Noise,Wide",       "High-energy filtered noise and folded saw tension bed");
        add("Glass Choir Mist",   SoundType::Texture, SoundMood::Dreamy, "Dreamy,Sample,Choir,Lush",     "Ethereal Glass Choir sample washed in deep reverb");
        add("Cyber Swarm",        SoundType::Texture, SoundMood::Gritty, "Gritty,Granular,Motion,Weird", "Animated granular swarm with dual-LFO stereo motion");
        add("Pluggnb Air Bed",    SoundType::Texture, SoundMood::Pluggnb,"Pluggnb,Bright,Air,Soft",     "Weightless airy pluggnb background layer for fullness");
        add("Submerged Formant",  SoundType::Texture, SoundMood::Dark,   "Dark,Sample,Formant,Phaser",   "Underwater phased formant texture with haunting movement");
        add("Solar Wind",         SoundType::Texture, SoundMood::Bright, "Bright,Air,Wide,Shimmer",      "Bright sweeping solar wind texture with stereo delay");
        add("Bowed Ghost",        SoundType::Texture, SoundMood::Dark,   "Dark,Sample,String,Haunting",  "Eerie bowed string texture for dark drill/trap transitions");
        add("Neon Pulse Weave",   SoundType::Texture, SoundMood::Rage,   "Rage,Motion,LFO,Rhythmic",     "Rhythmic LFO-pulsed synth texture for 160 BPM bridges");
        add("Peach Tape Clouds",  SoundType::Texture, SoundMood::Pluggnb,"Pluggnb,Dreamy,Chorus,Warm",  "Lush chorused tape clouds that glue melodies together");
        add("Metallic Shimmer",   SoundType::Texture, SoundMood::Bright, "Bright,FM,Glass,Ambient",      "Delicate high-register FM shimmer bed");
        add("Cinder Crackle Bed", SoundType::Texture, SoundMood::Gritty, "Gritty,WT,Custom,LoFi",        "Custom procedural wavetable texture with gritty tube warmth");
        add("Karplus Wind Harp",  SoundType::Texture, SoundMood::Dreamy, "Dreamy,PhysMod,Harp,Reverb",   "Resonant physical-modeled wind harp atmosphere");
        add("Midnight Radio",     SoundType::Texture, SoundMood::Dark,   "Dark,Bandpass,Vinyl,Moody",    "Bandpass-filtered lo-fi radio chord texture");
        add("Crystal Cave",       SoundType::Texture, SoundMood::Bright, "Bright,Granular,Delay,Wide",   "Sparkling granular cave reflections with stereo echoes");
        add("Mosh Tension Bed",   SoundType::Texture, SoundMood::Rage,   "Rage,Mosh,Dark,Swell",         "Rising dark rage tension bed with Split-Fold grit");

        // ==================== 8. FX (18) ====================
        add("Rage Laser Zap",     SoundType::FX, SoundMood::Rage,    "Rage,Zap,Punch,Fast",          "High-voltage pitch-drop laser zap for rage beat transitions");
        add("Pluggnb Sparkle",    SoundType::FX, SoundMood::Pluggnb, "Pluggnb,Bright,Shimmer,Chime", "Dreamy sparkling chime sweep for pluggnb tag intros");
        add("Sub Impact Boom",    SoundType::FX, SoundMood::Dark,    "Dark,Impact,Sub,Trap",         "Cinematic sub impact boom with clean low-end punch");
        add("Phaser Riser",       SoundType::FX, SoundMood::Rage,    "Rage,Riser,Phaser,Swell",      "Accelerating phased tension riser for hook drops");
        add("Cyber Glitch Burst", SoundType::FX, SoundMood::Gritty,  "Gritty,FM,Glitch,Weird",       "Metallic FM glitch burst with chaotic LFO rate");
        add("Velvet Reverse Air", SoundType::FX, SoundMood::Dreamy,  "Pluggnb,Dreamy,Air,Swell",     "Smooth breathy reverse-style air swell into the drop");
        add("Acid Siren Drop",    SoundType::FX, SoundMood::Rage,    "Rage,Acid,Reso,Drop",          "Resonant acid dive-bomb with Split-Fold wavefold");
        add("Glass Shatter FX",   SoundType::FX, SoundMood::Bright,  "Bright,FM,Glass,Delay",        "High-harmonic glassy burst cascading into stereo delay");
        add("Dark Portal Sweep",  SoundType::FX, SoundMood::Dark,    "Dark,Granular,Sweep,Trap",     "Eerie granular portal sweep for dark beat intros");
        add("Arcade Coin Blip",   SoundType::FX, SoundMood::Pluggnb, "Pluggnb,Bright,Retro,Short",   "Crisp playful retro blip accent for pluggnb bounce");
        add("Industrial Clang",   SoundType::FX, SoundMood::Gritty,  "Gritty,Rage,Metallic,Hit",     "Heavy distorted metallic clang hit with reverb tail");
        add("Starlight Downlifter",SoundType::FX,SoundMood::Dreamy,  "Dreamy,Pluggnb,Down,Lush",     "Gentle sparkling downlifter for smooth verse entries");
        add("Mosh Horn Blast",    SoundType::FX, SoundMood::Rage,    "Rage,Mosh,Brass,Impact",       "Massive distorted rage horn blast for beat drops");
        add("Vinyl Stop Plunge",  SoundType::FX, SoundMood::Dark,    "Dark,LoFi,Pitch,Drop",         "Dramatic pitch-plunging tape-stop synth hit");
        add("Plasma Telemetry",   SoundType::FX, SoundMood::Bright,  "Bright,WT,LFO,SciFi",          "Rapid LFO-modulated sci-fi telemetry sweep");
        add("Hollow Echo Ping",   SoundType::FX, SoundMood::Dark,    "Dark,Delay,Ping,Trap",         "Spooky resonant sonar ping echoing across stereo delay");
        add("Granular Warp",      SoundType::FX, SoundMood::Gritty,  "Gritty,Granular,Weird,Motion", "Warping granular texture burst with phaser swirl");
        add("Neon Whoosh Hit",    SoundType::FX, SoundMood::Rage,    "Rage,Noise,Air,Transition",    "Crisp filtered noise + tonal whoosh transition");
    }

    // ==================== Category Builders (18 distinct archetypes each) ====================

    static void build808(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 2; // Legato
        p.glideMs = 28.0f;
        p.osc1Mode = 0;
        p.osc1Table = 3; // Sub 808
        p.osc1Unison = 1;
        p.osc1Width = 0.25f;
        p.osc1Level = 0.85f;
        p.subLevel = 0.55f;
        p.fltType = 4; // Split-Fold
        p.fltSplitMode = 1; // Tube Clip
        p.fltCutoffHz = 280.0f;
        p.fltReso = 0.14f;
        p.fltEnvAmt = 0.22f;
        p.fltDrive = 0.42f;
        p.env1AttackMs = 1.5f;
        p.env1DecayMs = 780.0f;
        p.env1Sustain = 0.35f;
        p.env1ReleaseMs = 160.0f;
        p.env2AttackMs = 1.5f;
        p.env2DecayMs = 180.0f;
        p.env2Sustain = 0.10f;
        p.env2ReleaseMs = 120.0f;
        p.punchAmtSt = 14.0f;
        p.punchDecayMs = 30.0f;
        p.masterGainDb = -3.5f;
        r.fxOrder = { 0, 5, 6, 1, 2, 3, 4 }; // Dist -> EQ -> Comp

        switch (i) {
            case 0: // Spinz Furnace
                p.osc1WtPos = 0.28f; p.fltCutoffHz = 260.0f; p.fltDrive = 0.55f;
                p.punchAmtSt = 15.0f; p.punchDecayMs = 28.0f; p.env1DecayMs = 820.0f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.35f; p.fx.distTone = 0.55f; p.fx.distMix = 0.32f;
                p.fx.compOn = true; p.fx.compThreshDb = -14.0f; p.fx.compRatio = 3.5f; p.fx.compMakeupDb = 1.5f;
                break;
            case 1: // Mosh Pit Sub
                p.osc1Table = 2; p.osc1WtPos = 0.32f; p.fltSplitMode = 0; p.fltCutoffHz = 340.0f; p.fltDrive = 0.68f;
                p.subLevel = 0.72f; p.punchAmtSt = 18.0f; p.punchDecayMs = 24.0f; p.env1DecayMs = 680.0f;
                p.fx.distOn = true; p.fx.distType = 2; p.fx.distDrive = 0.42f; p.fx.distTone = 0.62f; p.fx.distMix = 0.35f;
                p.fx.eqOn = true; p.fx.eqLowDb = 2.5f; p.fx.eqMidDb = 1.5f; p.fx.eqHighDb = -2.0f;
                r.modRoutes = { { ModSource::Env2, ModDest::FilterDrive, 0.35f, true } };
                break;
            case 2: // Pluggnb Velvet 808
                p.osc1Table = 3; p.osc1WtPos = 0.08f; p.fltType = 0; p.fltCutoffHz = 210.0f; p.fltDrive = 0.18f;
                p.subLevel = 0.75f; p.glideMs = 65.0f; p.punchAmtSt = 8.0f; p.punchDecayMs = 36.0f; p.env1DecayMs = 1100.0f; p.env1Sustain = 0.45f;
                p.fx.eqOn = true; p.fx.eqLowDb = 2.0f; p.fx.eqMidDb = -1.5f; p.fx.eqHighDb = -3.0f;
                break;
            case 3: // Zay Crunch 808
                p.osc1Table = 7; p.osc1WtPos = 0.22f; p.fltSplitMode = 1; p.fltCutoffHz = 420.0f; p.fltDrive = 0.62f;
                p.subLevel = 0.65f; p.punchAmtSt = 16.0f; p.punchDecayMs = 20.0f; p.env1DecayMs = 460.0f; p.env1Sustain = 0.12f;
                p.fx.distOn = true; p.fx.distType = 1; p.fx.distDrive = 0.38f; p.fx.distTone = 0.48f; p.fx.distMix = 0.30f;
                break;
            case 4: // Anvil Drop 808 (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.26f; p.subLevel = 0.78f; p.osc1Level = 0.62f;
                p.fltType = 4; p.fltSplitMode = 1; p.fltCutoffHz = 300.0f; p.fltDrive = 0.45f;
                p.punchAmtSt = 20.0f; p.punchDecayMs = 26.0f; p.env1DecayMs = 900.0f;
                r.modRoutes = { { ModSource::Env3, ModDest::Osc1WtPos, 0.40f, true } };
                p.env3AttackMs = 1.0f; p.env3DecayMs = 95.0f; p.env3Sustain = 0.0f;
                break;
            case 5: // Silk Glide 808
                p.osc1Table = 0; p.osc1WtPos = 0.04f; p.fltType = 4; p.fltSplitMode = 2; p.fltCutoffHz = 240.0f; p.fltDrive = 0.22f;
                p.subLevel = 0.80f; p.glideMs = 85.0f; p.punchAmtSt = 6.0f; p.punchDecayMs = 40.0f; p.env1DecayMs = 1200.0f; p.env1Sustain = 0.55f;
                break;
            case 6: // Tarmac Splitter
                p.osc1Table = 6; p.osc1WtPos = 0.18f; p.fltSplitMode = 0; p.fltCutoffHz = 380.0f; p.fltReso = 0.22f; p.fltDrive = 0.72f;
                p.subLevel = 0.72f; p.punchAmtSt = 14.0f; p.punchDecayMs = 28.0f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.48f; p.fx.distTone = 0.52f; p.fx.distMix = 0.38f;
                break;
            case 7: // Hollow Block 808
                p.osc1Table = 5; p.osc1WtPos = 0.25f; p.fltType = 0; p.fltCutoffHz = 320.0f; p.fltReso = 0.28f; p.fltDrive = 0.40f;
                p.subLevel = 0.68f; p.punchAmtSt = 12.0f; p.env1DecayMs = 700.0f;
                break;
            case 8: // Chrome Thump
                p.osc1Table = 3; p.osc1WtPos = 0.15f; p.osc2Mode = 1; p.osc2Level = 0.28f; p.osc2Semi = 12; p.osc2WtPos = 0.42f;
                p.fltCutoffHz = 450.0f; p.fltDrive = 0.32f; p.subLevel = 0.70f; p.punchAmtSt = 15.0f; p.punchDecayMs = 22.0f;
                p.env3AttackMs = 1.0f; p.env3DecayMs = 65.0f;
                r.modRoutes = { { ModSource::Env3, ModDest::Osc2Level, 0.45f, true } };
                break;
            case 9: // Cloud Nine 808
                p.osc1Table = 1; p.osc1WtPos = 0.22f; p.fltType = 4; p.fltSplitMode = 2; p.fltCutoffHz = 360.0f; p.fltDrive = 0.30f;
                p.subLevel = 0.72f; p.glideMs = 55.0f; p.punchAmtSt = 7.0f; p.env1DecayMs = 1400.0f; p.env1Sustain = 0.52f; p.env1ReleaseMs = 260.0f;
                p.fx.compOn = true; p.fx.compThreshDb = -16.0f; p.fx.compRatio = 3.0f; p.fx.compMakeupDb = 1.5f;
                break;
            case 10: // Riot Clip 808
                p.osc1Table = 2; p.osc1WtPos = 0.48f; p.fltSplitMode = 1; p.fltCutoffHz = 500.0f; p.fltDrive = 0.78f;
                p.subLevel = 0.74f; p.osc1Level = 0.72f; p.punchAmtSt = 17.0f; p.punchDecayMs = 22.0f;
                p.fx.distOn = true; p.fx.distType = 1; p.fx.distDrive = 0.50f; p.fx.distTone = 0.58f; p.fx.distMix = 0.40f;
                p.masterGainDb = -4.5f;
                break;
            case 11: // Viper Slide 808
                p.osc1Table = 1; p.osc1WtPos = 0.24f; p.fltSplitMode = 0; p.fltCutoffHz = 360.0f; p.fltDrive = 0.52f;
                p.glideMs = 95.0f; p.subLevel = 0.65f; p.punchAmtSt = 12.0f; p.env1DecayMs = 880.0f; p.env1Sustain = 0.42f;
                break;
            case 12: // Obsidian Low
                p.osc1Table = 3; p.osc1WtPos = 0.05f; p.fltType = 0; p.fltCutoffHz = 185.0f; p.fltReso = 0.16f; p.fltDrive = 0.28f;
                p.subLevel = 0.85f; p.osc1Level = 0.68f; p.punchAmtSt = 11.0f; p.env1DecayMs = 960.0f;
                break;
            case 13: // Soda Pop 808
                p.osc1Table = 4; p.osc1WtPos = 0.14f; p.fltSplitMode = 1; p.fltCutoffHz = 380.0f; p.fltDrive = 0.30f;
                p.subLevel = 0.74f; p.punchAmtSt = 16.0f; p.punchDecayMs = 19.0f; p.env1DecayMs = 420.0f; p.env1Sustain = 0.15f;
                break;
            case 14: // Cinder Growl 808 (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.35f; p.fltSplitMode = 0; p.fltCutoffHz = 410.0f; p.fltDrive = 0.60f;
                p.subLevel = 0.72f; p.punchAmtSt = 14.0f; p.env1DecayMs = 740.0f;
                p.fx.eqOn = true; p.fx.eqLowDb = 2.0f; p.fx.eqMidDb = 2.0f; p.fx.eqHighDb = -2.5f;
                break;
            case 15: // Peach Coast 808
                p.osc1Table = 0; p.osc1WtPos = 0.46f; p.fltSplitMode = 1; p.fltCutoffHz = 440.0f; p.fltDrive = 0.48f;
                p.subLevel = 0.68f; p.glideMs = 50.0f; p.punchAmtSt = 9.0f; p.env1DecayMs = 920.0f; p.env1Sustain = 0.40f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.36f; p.fx.distTone = 0.54f; p.fx.distMix = 0.34f;
                break;
            case 16: // Gargoyle Sub
                p.osc1Table = 0; p.osc1WtPos = 0.65f; p.fltType = 0; p.fltCutoffHz = 230.0f; p.fltReso = 0.30f; p.fltEnvAmt = 0.35f; p.fltDrive = 0.48f;
                p.subLevel = 0.80f; p.punchAmtSt = 13.0f; p.env1DecayMs = 860.0f;
                break;
            default: // 17: Static Hammer 808
                p.osc1Table = 3; p.osc1WtPos = 0.30f; p.noiseType = 1; p.noiseLevel = 0.12f; p.noiseTone = 0.42f;
                p.fltCutoffHz = 360.0f; p.fltDrive = 0.54f; p.subLevel = 0.74f; p.punchAmtSt = 17.0f; p.punchDecayMs = 24.0f;
                p.env3AttackMs = 1.0f; p.env3DecayMs = 45.0f;
                r.modRoutes = { { ModSource::Env3, ModDest::NoiseLevel, 0.30f, true } };
                break;
        }
    }

    static void buildBass(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 2; // Legato
        p.glideMs = 35.0f;
        p.osc1Level = 0.82f;
        p.subLevel = 0.48f;
        p.fltType = 4;
        p.fltSplitMode = 0;
        p.fltCutoffHz = 720.0f;
        p.fltReso = 0.22f;
        p.fltEnvAmt = 0.36f;
        p.fltDrive = 0.45f;
        p.env1AttackMs = 3.0f;
        p.env1DecayMs = 420.0f;
        p.env1Sustain = 0.68f;
        p.env1ReleaseMs = 130.0f;
        p.env2AttackMs = 2.0f;
        p.env2DecayMs = 240.0f;
        p.env2Sustain = 0.22f;
        p.env2ReleaseMs = 140.0f;
        p.masterGainDb = -3.8f;
        r.fxOrder = { 0, 1, 2, 5, 6, 3, 4 };

        switch (i) {
            case 0: // Rage Chainsaw
                p.osc1Table = 2; p.osc1WtPos = 0.45f; p.osc1Unison = 5; p.osc1DetuneCents = 18.0f; p.osc1Width = 0.70f;
                p.fltCutoffHz = 1150.0f; p.fltDrive = 0.68f; p.subLevel = 0.62f;
                p.fx.distOn = true; p.fx.distType = 2; p.fx.distDrive = 0.44f; p.fx.distTone = 0.68f; p.fx.distMix = 0.38f;
                break;
            case 1: // Reese Asphalt
                p.osc1Table = 2; p.osc1WtPos = 0.55f; p.osc1Unison = 5; p.osc1DetuneCents = 24.0f; p.osc1Width = 0.90f;
                p.osc2Level = 0.52f; p.osc2Table = 2; p.osc2DetuneCents = 18.0f; p.osc2Unison = 3;
                p.fltType = 0; p.fltCutoffHz = 920.0f; p.fltReso = 0.24f; p.fltDrive = 0.50f;
                p.lfo1RateHz = 0.45f; p.lfo1ToCut = 0.28f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 0.65f; p.fx.chorusMix = 0.30f;
                break;
            case 2: // Pluggnb Moog
                p.osc1Table = 0; p.osc1WtPos = 0.60f; p.osc1Unison = 2; p.osc1DetuneCents = 6.0f;
                p.osc2Level = 0.40f; p.osc2Table = 0; p.osc2WtPos = 0.90f; p.osc2Semi = -12;
                p.fltType = 0; p.fltCutoffHz = 460.0f; p.fltReso = 0.24f; p.fltEnvAmt = 0.42f; p.fltDrive = 0.22f;
                p.subLevel = 0.45f; p.glideMs = 45.0f;
                break;
            case 3: // FM Gutter Bass
                p.osc1Mode = 1; p.osc1WtPos = 0.52f; p.osc1Unison = 2; p.osc1DetuneCents = 8.0f;
                p.subLevel = 0.60f; p.fltSplitMode = 1; p.fltCutoffHz = 950.0f; p.fltDrive = 0.58f;
                p.env2ToWt = 0.38f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.40f; p.fx.distTone = 0.60f; p.fx.distMix = 0.36f;
                break;
            case 4: // Subzero Glide
                p.osc1Table = 3; p.osc1WtPos = 0.25f; p.osc2Level = 0.34f; p.osc2Table = 1; p.osc2Semi = 12; p.osc2WtPos = 0.40f;
                p.fltType = 0; p.fltCutoffHz = 480.0f; p.glideMs = 78.0f; p.subLevel = 0.68f;
                break;
            case 5: // Neon Acid Line
                p.osc1Table = 0; p.osc1WtPos = 0.72f; p.osc1Unison = 1;
                p.fltSplitMode = 1; p.fltCutoffHz = 540.0f; p.fltReso = 0.52f; p.fltEnvAmt = 0.65f; p.fltDrive = 0.56f;
                p.env2DecayMs = 165.0f; p.env2Sustain = 0.08f; p.subLevel = 0.38f;
                break;
            case 6: // Velvet Fretless
                p.osc1Table = 0; p.osc1WtPos = 0.32f; p.osc1Unison = 2; p.osc1DetuneCents = 7.0f;
                p.fltType = 1; p.fltCutoffHz = 620.0f; p.fltReso = 0.14f; p.fltDrive = 0.16f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 0.8f; p.fx.chorusDepth = 0.45f; p.fx.chorusMix = 0.32f;
                break;
            case 7: // Sledgehammer Saw
                p.osc1Table = 2; p.osc1Unison = 4; p.osc1DetuneCents = 14.0f;
                p.osc2Level = 0.55f; p.osc2Table = 2; p.osc2Semi = 0; p.osc2Unison = 3; p.osc2DetuneCents = 20.0f;
                p.osc3Level = 0.32f; p.osc3Table = 6; p.osc3Semi = 12;
                p.fltSplitMode = 1; p.fltCutoffHz = 1350.0f; p.fltDrive = 0.65f;
                p.fx.distOn = true; p.fx.distType = 1; p.fx.distDrive = 0.40f; p.fx.distTone = 0.64f; p.fx.distMix = 0.34f;
                p.masterGainDb = -5.0f;
                break;
            case 8: // Karplus Slap Bass (PhysMod)
                p.osc1Mode = 4; p.osc1WtPos = 0.62f; p.osc1Level = 0.78f; p.subLevel = 0.58f;
                p.fltType = 1; p.fltCutoffHz = 1400.0f; p.fltReso = 0.18f; p.env1DecayMs = 380.0f; p.env1Sustain = 0.25f;
                p.fx.compOn = true; p.fx.compThreshDb = -14.0f; p.fx.compRatio = 4.0f; p.fx.compMakeupDb = 2.0f;
                break;
            case 9: // Phantom Reese
                p.osc1Table = 1; p.osc1WtPos = 0.38f; p.osc1Unison = 5; p.osc1DetuneCents = 24.0f; p.osc1Width = 0.90f;
                p.fltType = 4; p.fltSplitMode = 2; p.fltCutoffHz = 780.0f; p.lfo1RateHz = 0.55f; p.lfo1ToWt = 0.38f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 0.35f; p.fx.phaserDepth = 0.55f; p.fx.phaserMix = 0.38f;
                break;
            case 10: // Iron Crank
                p.osc1Mode = 1; p.osc1WtPos = 0.68f; p.osc2Mode = 0; p.osc2Table = 6; p.osc2Level = 0.45f; p.osc2WtPos = 0.50f;
                p.fltSplitMode = 0; p.fltCutoffHz = 980.0f; p.fltReso = 0.26f; p.fltDrive = 0.62f; p.subLevel = 0.55f;
                break;
            case 11: // Brass Floor (Sample)
                p.osc1Mode = 3; p.osc1Table = 2; p.osc1Level = 0.80f; p.subLevel = 0.62f;
                p.fltType = 0; p.fltCutoffHz = 820.0f; p.fltReso = 0.18f; p.fltEnvAmt = 0.45f; p.fltDrive = 0.32f;
                break;
            case 12: // Glitch Sub Pulse (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.42f; p.osc1Unison = 3; p.osc1DetuneCents = 12.0f;
                p.fltSplitMode = 0; p.fltCutoffHz = 880.0f; p.fltDrive = 0.48f;
                p.lfo2Shape = 2; p.lfo2RateHz = 3.2f;
                r.modRoutes = { { ModSource::Lfo2, ModDest::FilterCutoff, 0.38f, true } };
                break;
            case 13: // Honey Low
                p.osc1Table = 3; p.osc1WtPos = 0.35f; p.osc1Unison = 2; p.osc1DetuneCents = 5.0f;
                p.fltType = 0; p.fltCutoffHz = 420.0f; p.fltReso = 0.12f; p.fltDrive = 0.18f; p.subLevel = 0.62f;
                break;
            case 14: // Mosh Reactor
                p.osc1Table = 7; p.osc1WtPos = 0.55f; p.osc1Unison = 5; p.osc1DetuneCents = 20.0f;
                p.osc2Level = 0.42f; p.osc2Table = 2; p.osc2Semi = 12;
                p.fltSplitMode = 0; p.fltCutoffHz = 1250.0f; p.fltDrive = 0.62f; p.subLevel = 0.66f;
                p.fx.compOn = true; p.fx.compThreshDb = -16.0f; p.fx.compRatio = 5.0f; p.fx.compMakeupDb = 2.5f;
                break;
            case 15: // Glass Sub Growl
                p.osc1Table = 5; p.osc1WtPos = 0.48f; p.osc1Unison = 3; p.osc1DetuneCents = 11.0f;
                p.fltSplitMode = 2; p.fltCutoffHz = 1050.0f; p.fltReso = 0.28f; p.fltDrive = 0.42f; p.subLevel = 0.58f;
                break;
            case 16: // Nocturne Drone Bass
                p.osc1Table = 1; p.osc1WtPos = 0.22f; p.osc1Unison = 4; p.osc1DetuneCents = 16.0f;
                p.fltType = 0; p.fltCutoffHz = 390.0f; p.env1AttackMs = 55.0f; p.env1ReleaseMs = 340.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.48f; p.fx.reverbDamp = 0.65f; p.fx.reverbMix = 0.16f;
                break;
            default: // 17: Cobra Snarl
                p.osc1Mode = 1; p.osc1WtPos = 0.58f; p.glideMs = 68.0f;
                p.fltSplitMode = 1; p.fltCutoffHz = 1100.0f; p.fltReso = 0.30f; p.fltDrive = 0.60f; p.subLevel = 0.56f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.42f; p.fx.distTone = 0.66f; p.fx.distMix = 0.36f;
                break;
        }
    }

    static void buildLead(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 2;
        p.glideMs = 32.0f;
        p.osc1Level = 0.80f;
        p.subLevel = 0.08f;
        p.fltType = 4;
        p.fltSplitMode = 0;
        p.fltCutoffHz = 3600.0f;
        p.fltReso = 0.18f;
        p.fltEnvAmt = 0.32f;
        p.fltDrive = 0.32f;
        p.env1AttackMs = 3.0f;
        p.env1DecayMs = 340.0f;
        p.env1Sustain = 0.72f;
        p.env1ReleaseMs = 190.0f;
        p.masterGainDb = -4.2f;
        r.fxOrder = { 0, 1, 2, 3, 4, 5, 6 };

        switch (i) {
            case 0: // Glokk Fang Saw
                p.osc1Table = 2; p.osc1WtPos = 0.52f; p.osc1Unison = 5; p.osc1DetuneCents = 19.0f; p.osc1Width = 0.90f;
                p.osc2Level = 0.38f; p.osc2Table = 2; p.osc2Semi = 12; p.osc2Unison = 3; p.osc2DetuneCents = 14.0f;
                p.fltSplitMode = 0; p.fltCutoffHz = 4400.0f; p.fltDrive = 0.52f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.30f; p.fx.distTone = 0.74f; p.fx.distMix = 0.28f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.45f; p.fx.reverbMix = 0.18f;
                break;
            case 1: // Pluggnb Whistle
                p.osc1Table = 0; p.osc1WtPos = 0.16f; p.osc1Unison = 2; p.osc1DetuneCents = 7.0f;
                p.glideMs = 68.0f; p.fltType = 1; p.fltCutoffHz = 2800.0f; p.fltDrive = 0.12f;
                p.lfo1RateHz = 4.8f; p.lfo1ToCut = 0.08f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 280.0f; p.fx.delayFeedback = 0.36f; p.fx.delayMix = 0.24f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.62f; p.fx.reverbMix = 0.28f;
                r.modRoutes = { { ModSource::Lfo1, ModDest::Osc1Pitch, 0.04f, true } };
                break;
            case 2: // Plasma Scream
                p.osc1Mode = 1; p.osc1WtPos = 0.58f; p.osc1Unison = 3; p.osc1DetuneCents = 15.0f;
                p.osc2Mode = 0; p.osc2Table = 2; p.osc2Level = 0.52f; p.osc2Unison = 3; p.osc2DetuneCents = 18.0f;
                p.fltSplitMode = 1; p.fltCutoffHz = 5200.0f; p.fltDrive = 0.55f;
                p.fx.distOn = true; p.fx.distType = 1; p.fx.distDrive = 0.32f; p.fx.distTone = 0.72f; p.fx.distMix = 0.26f;
                break;
            case 3: // Starlight Glide
                p.osc1Table = 4; p.osc1WtPos = 0.36f; p.osc1Unison = 3; p.osc1DetuneCents = 10.0f;
                p.glideMs = 55.0f; p.fltType = 4; p.fltSplitMode = 2; p.fltCutoffHz = 3900.0f; p.fltDrive = 0.20f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 1.1f; p.fx.chorusDepth = 0.50f; p.fx.chorusMix = 0.38f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.65f; p.fx.reverbMix = 0.26f;
                break;
            case 4: // Viper Square
                p.osc1Table = 0; p.osc1WtPos = 0.96f; p.osc1Unison = 2; p.osc1DetuneCents = 9.0f;
                p.osc2Table = 0; p.osc2WtPos = 0.92f; p.osc2Semi = 12; p.osc2Level = 0.28f;
                p.fltType = 1; p.fltCutoffHz = 3800.0f; p.fltReso = 0.24f; p.fltEnvAmt = 0.42f; p.fltDrive = 0.30f; p.glideMs = 45.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 310.0f; p.fx.delayFeedback = 0.34f; p.fx.delayMix = 0.22f;
                break;
            case 5: // Hyperion Stack
                p.voiceMode = 0; p.osc1Table = 2; p.osc1Unison = 7; p.osc1DetuneCents = 22.0f; p.osc1Width = 1.0f;
                p.osc3Level = 0.30f; p.osc3Table = 4; p.osc3Semi = 12;
                p.fltSplitMode = 2; p.fltCutoffHz = 5600.0f; p.fltDrive = 0.35f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.58f; p.fx.reverbMix = 0.22f;
                p.masterGainDb = -5.0f;
                break;
            case 6: // Tine Soloist (Sample)
                p.osc1Mode = 3; p.osc1Table = 0; p.osc1Level = 0.78f;
                p.osc2Mode = 0; p.osc2Table = 0; p.osc2WtPos = 0.25f; p.osc2Level = 0.32f;
                p.fltType = 1; p.fltCutoffHz = 3400.0f; p.glideMs = 42.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.28f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.24f;
                break;
            case 7: // Acid Razor
                p.osc1Table = 6; p.osc1WtPos = 0.44f; p.osc1Unison = 2; p.osc1DetuneCents = 11.0f;
                p.fltSplitMode = 0; p.fltCutoffHz = 1800.0f; p.fltReso = 0.48f; p.fltEnvAmt = 0.62f; p.fltDrive = 0.58f;
                p.punchAmtSt = 5.0f; p.punchDecayMs = 22.0f;
                break;
            case 8: // Bowed Neon (Sample)
                p.osc1Mode = 3; p.osc1Table = 3; p.osc1Level = 0.72f;
                p.osc2Mode = 0; p.osc2Table = 0; p.osc2WtPos = 0.66f; p.osc2Level = 0.36f; p.osc2Unison = 3; p.osc2DetuneCents = 14.0f;
                p.fltType = 0; p.fltCutoffHz = 2600.0f; p.env1AttackMs = 22.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.66f; p.fx.reverbMix = 0.28f;
                break;
            case 9: // Crystal Arp Lead (FM)
                p.voiceMode = 0; p.osc1Mode = 1; p.osc1WtPos = 0.40f; p.osc1Unison = 2; p.osc1DetuneCents = 8.0f;
                p.fltType = 1; p.fltCutoffHz = 4800.0f; p.env1DecayMs = 240.0f; p.env1Sustain = 0.45f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 210.0f; p.fx.delayMix = 0.25f;
                break;
            case 10: // Mosh Siren
                p.osc1Table = 2; p.osc1WtPos = 0.75f; p.osc1Unison = 4; p.osc1DetuneCents = 18.0f; p.glideMs = 110.0f;
                p.fltSplitMode = 1; p.fltCutoffHz = 3900.0f; p.fltDrive = 0.56f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 1.4f; p.fx.phaserDepth = 0.60f; p.fx.phaserMix = 0.40f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.34f; p.fx.distMix = 0.28f;
                break;
            case 11: // Velvet Flute
                p.osc1Table = 0; p.osc1WtPos = 0.22f; p.noiseType = 2; p.noiseLevel = 0.14f; p.noiseTone = 0.70f;
                p.fltType = 1; p.fltCutoffHz = 2400.0f; p.env1AttackMs = 28.0f; p.glideMs = 52.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.64f; p.fx.reverbMix = 0.30f;
                break;
            case 12: // Chrome Buzz
                p.osc1Table = 6; p.osc1WtPos = 0.66f; p.osc1Unison = 3; p.osc1DetuneCents = 16.0f;
                p.fltSplitMode = 0; p.fltCutoffHz = 3200.0f; p.fltDrive = 0.52f;
                p.lfo1RateHz = 6.5f; p.lfo1ToWt = 0.28f;
                break;
            case 13: // Solar Flare Lead
                p.voiceMode = 0; p.osc1Table = 1; p.osc1WtPos = 0.55f; p.osc1Unison = 5; p.osc1DetuneCents = 14.0f;
                p.fltSplitMode = 2; p.fltCutoffHz = 5200.0f; p.fltDrive = 0.30f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.70f; p.fx.reverbMix = 0.28f;
                break;
            case 14: // Shadow Koto Lead (PhysMod)
                p.osc1Mode = 4; p.osc1WtPos = 0.54f; p.osc1Level = 0.85f;
                p.fltType = 0; p.fltCutoffHz = 2300.0f; p.fltReso = 0.28f; p.env1DecayMs = 460.0f; p.env1Sustain = 0.30f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 340.0f; p.fx.delayMix = 0.24f;
                break;
            case 15: // Peach Ribbon
                p.osc1Table = 1; p.osc1WtPos = 0.28f; p.osc1Unison = 3; p.osc1DetuneCents = 9.0f; p.glideMs = 62.0f;
                p.fltType = 1; p.fltCutoffHz = 3000.0f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 0.9f; p.fx.chorusDepth = 0.55f; p.fx.chorusMix = 0.42f;
                r.modRoutes = { { ModSource::Velocity, ModDest::FilterCutoff, 0.35f, true } };
                break;
            case 16: // Cyber Fang (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.48f; p.osc1Unison = 4; p.osc1DetuneCents = 16.0f;
                p.osc2Level = 0.35f; p.osc2Table = 7; p.osc2Semi = 12;
                p.fltSplitMode = 0; p.fltCutoffHz = 4200.0f; p.fltDrive = 0.48f;
                break;
            default: // 17: Dream Choir Lead (Sample)
                p.osc1Mode = 3; p.osc1Table = 1; p.osc1Level = 0.82f; p.glideMs = 58.0f;
                p.fltType = 1; p.fltCutoffHz = 3600.0f; p.env1AttackMs = 32.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 360.0f; p.fx.delayMix = 0.26f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.72f; p.fx.reverbMix = 0.32f;
                break;
        }
    }

    static void buildPad(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 0; // Poly
        p.osc1Level = 0.72f;
        p.subLevel = 0.14f;
        p.fltType = 1; // SVF LP
        p.fltCutoffHz = 2200.0f;
        p.fltReso = 0.14f;
        p.fltEnvAmt = 0.28f;
        p.fltDrive = 0.18f;
        p.env1AttackMs = 240.0f;
        p.env1DecayMs = 700.0f;
        p.env1Sustain = 0.78f;
        p.env1ReleaseMs = 680.0f;
        p.env2AttackMs = 320.0f;
        p.env2DecayMs = 900.0f;
        p.env2Sustain = 0.45f;
        p.env2ReleaseMs = 650.0f;
        p.lfo1RateHz = 0.35f;
        p.lfo1ToWt = 0.24f;
        p.masterGainDb = -4.5f;
        r.fxOrder = { 1, 2, 3, 4, 5, 0, 6 };

        switch (i) {
            case 0: // Pluggnb Heaven
                p.osc1Table = 0; p.osc1WtPos = 0.48f; p.osc1Unison = 5; p.osc1DetuneCents = 14.0f; p.osc1Width = 0.95f;
                p.osc2Level = 0.38f; p.osc2Table = 4; p.osc2Semi = 12; p.osc2WtPos = 0.30f;
                p.fltCutoffHz = 2600.0f; p.env1AttackMs = 180.0f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 0.7f; p.fx.chorusDepth = 0.55f; p.fx.chorusMix = 0.44f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.76f; p.fx.reverbDamp = 0.35f; p.fx.reverbMix = 0.36f;
                break;
            case 1: // Dark Cathedral (Sample Choir)
                p.osc1Mode = 3; p.osc1Table = 1; p.osc1Level = 0.76f;
                p.osc2Mode = 0; p.osc2Table = 1; p.osc2Level = 0.40f; p.osc2Unison = 3; p.osc2DetuneCents = 12.0f;
                p.fltType = 0; p.fltCutoffHz = 1500.0f; p.env1AttackMs = 310.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.85f; p.fx.reverbDamp = 0.50f; p.fx.reverbMix = 0.42f;
                break;
            case 2: // Rage Storm Wall
                p.osc1Table = 2; p.osc1WtPos = 0.55f; p.osc1Unison = 7; p.osc1DetuneCents = 24.0f; p.osc1Width = 1.0f;
                p.fltType = 4; p.fltSplitMode = 2; p.fltCutoffHz = 3400.0f; p.fltDrive = 0.42f; p.env1AttackMs = 140.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.65f; p.fx.reverbMix = 0.28f;
                break;
            case 3: // Granular Mist
                p.osc1Mode = 2; p.osc1Table = 5; p.osc1WtPos = 0.45f; p.osc1Unison = 3; p.osc1DetuneCents = 12.0f;
                p.fltCutoffHz = 2800.0f; p.env1AttackMs = 320.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.35f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.40f;
                r.modRoutes = { { ModSource::Lfo2, ModDest::Osc1WtPos, 0.32f, true } };
                break;
            case 4: // Amber Tape Pad
                p.osc1Table = 0; p.osc1WtPos = 0.58f; p.osc1Unison = 4; p.osc1DetuneCents = 16.0f;
                p.noiseType = 3; p.noiseLevel = 0.10f; p.noiseTone = 0.45f;
                p.fltType = 0; p.fltCutoffHz = 1650.0f; p.fltDrive = 0.26f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 0.5f; p.fx.chorusMix = 0.36f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.62f; p.fx.reverbMix = 0.30f;
                break;
            case 5: // Ice Palace
                p.osc1Table = 5; p.osc1WtPos = 0.50f; p.osc1Unison = 4; p.osc1DetuneCents = 11.0f;
                p.osc3Level = 0.20f; p.osc3Table = 4; p.osc3Semi = 12;
                p.fltCutoffHz = 2900.0f; p.env1AttackMs = 200.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.82f; p.fx.reverbDamp = 0.55f; p.fx.reverbMix = 0.36f;
                break;
            case 6: // Midnight Brass Pad (Sample)
                p.osc1Mode = 3; p.osc1Table = 2; p.osc1Level = 0.78f;
                p.fltType = 0; p.fltCutoffHz = 1300.0f; p.fltEnvAmt = 0.38f; p.fltDrive = 0.25f; p.env1AttackMs = 280.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.70f; p.fx.reverbMix = 0.32f;
                break;
            case 7: // Phased Horizon
                p.osc1Table = 1; p.osc1WtPos = 0.40f; p.osc1Unison = 5; p.osc1DetuneCents = 15.0f;
                p.fltCutoffHz = 2900.0f; p.lfo1ToCut = 0.22f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 0.32f; p.fx.phaserDepth = 0.68f; p.fx.phaserFeedback = 0.55f; p.fx.phaserMix = 0.48f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.74f; p.fx.reverbMix = 0.32f;
                break;
            case 8: // Gritty Industrial
                p.osc1Table = 6; p.osc1WtPos = 0.52f; p.osc1Unison = 4; p.osc1DetuneCents = 18.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 1900.0f; p.fltDrive = 0.52f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.28f; p.fx.distMix = 0.26f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.72f; p.fx.reverbMix = 0.34f;
                break;
            case 9: // Silk Strings (Sample)
                p.osc1Mode = 3; p.osc1Table = 3; p.osc1Level = 0.80f;
                p.osc2Mode = 0; p.osc2Table = 0; p.osc2WtPos = 0.30f; p.osc2Level = 0.28f; p.osc2Unison = 3;
                p.fltCutoffHz = 3100.0f; p.env1AttackMs = 260.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.32f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.78f; p.fx.reverbMix = 0.36f;
                break;
            case 10: // Aurora Bloom (Granular)
                p.osc1Mode = 2; p.osc1Table = 4; p.osc1WtPos = 0.60f; p.osc1Unison = 3; p.osc1DetuneCents = 10.0f;
                p.osc2Mode = 0; p.osc2Table = 5; p.osc2Level = 0.32f; p.osc2Semi = 12;
                p.fltCutoffHz = 4200.0f; p.env1AttackMs = 280.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.36f;
                break;
            case 11: // Hollow Void
                p.osc1Table = 5; p.osc1WtPos = 0.28f; p.osc1Unison = 4; p.osc1DetuneCents = 14.0f;
                p.fltType = 2; p.fltCutoffHz = 1100.0f; p.fltReso = 0.32f; p.lfo1ToCut = 0.30f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.82f; p.fx.reverbMix = 0.40f;
                break;
            case 12: // Neon Cloud 9
                p.osc1Table = 4; p.osc1WtPos = 0.45f; p.osc1Unison = 5; p.osc1DetuneCents = 13.0f;
                p.fltCutoffHz = 3600.0f; p.env1AttackMs = 95.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.42f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.68f; p.fx.reverbMix = 0.30f;
                break;
            case 13: // Solen Formant Choir (Sample + WT)
                p.osc1Mode = 3; p.osc1Table = 5; p.osc1Level = 0.72f;
                p.osc2Mode = 0; p.osc2Table = 1; p.osc2Level = 0.42f; p.osc2WtPos = 0.48f; p.osc2Unison = 3;
                p.fltCutoffHz = 2800.0f; p.env1AttackMs = 250.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.78f; p.fx.reverbMix = 0.36f;
                break;
            case 14: // Cinder Haze (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.44f; p.osc1Unison = 4; p.osc1DetuneCents = 15.0f;
                p.fltType = 4; p.fltSplitMode = 1; p.fltCutoffHz = 2000.0f; p.fltDrive = 0.38f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.70f; p.fx.reverbMix = 0.32f;
                break;
            case 15: // Velvet Nebula (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.24f; p.osc1Unison = 4; p.osc1DetuneCents = 12.0f;
                p.fltCutoffHz = 2400.0f; p.env1AttackMs = 300.0f;
                r.modRoutes = { { ModSource::Lfo2, ModDest::Pan, 0.40f, true } };
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.38f;
                break;
            case 16: // Mosh Swell
                p.osc1Table = 2; p.osc1WtPos = 0.68f; p.osc1Unison = 6; p.osc1DetuneCents = 22.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 2800.0f; p.fltEnvAmt = 0.55f; p.fltDrive = 0.46f;
                p.env1AttackMs = 220.0f; p.env2AttackMs = 280.0f;
                break;
            default: // 17: Twilight Glass
                p.osc1Table = 5; p.osc1WtPos = 0.42f; p.osc1Unison = 4; p.osc1DetuneCents = 12.0f;
                p.fltType = 0; p.fltCutoffHz = 1900.0f; p.env1AttackMs = 170.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 360.0f; p.fx.delayFeedback = 0.40f; p.fx.delayMix = 0.26f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.72f; p.fx.reverbMix = 0.30f;
                break;
        }
    }

    static void buildPluck(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 0;
        p.osc1Level = 0.82f;
        p.subLevel = 0.12f;
        p.fltType = 1;
        p.fltCutoffHz = 920.0f;
        p.fltReso = 0.20f;
        p.fltEnvAmt = 0.62f;
        p.fltDrive = 0.22f;
        p.env1AttackMs = 1.5f;
        p.env1DecayMs = 260.0f;
        p.env1Sustain = 0.04f;
        p.env1ReleaseMs = 180.0f;
        p.env2AttackMs = 1.5f;
        p.env2DecayMs = 160.0f;
        p.env2Sustain = 0.02f;
        p.env2ReleaseMs = 140.0f;
        p.masterGainDb = -3.8f;
        r.fxOrder = { 0, 1, 3, 4, 5, 6, 2 };

        switch (i) {
            case 0: // Pluggnb Crystal
                p.osc1Table = 4; p.osc1WtPos = 0.35f; p.osc1Unison = 3; p.osc1DetuneCents = 9.0f;
                p.fltCutoffHz = 1100.0f; p.fltEnvAmt = 0.68f; p.env1DecayMs = 290.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 250.0f; p.fx.delayFeedback = 0.36f; p.fx.delayMix = 0.26f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.60f; p.fx.reverbMix = 0.24f;
                break;
            case 1: // Rage Staccato
                p.osc1Table = 2; p.osc1WtPos = 0.50f; p.osc1Unison = 5; p.osc1DetuneCents = 17.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 1350.0f; p.fltDrive = 0.52f;
                p.env1DecayMs = 210.0f; p.punchAmtSt = 6.0f; p.punchDecayMs = 18.0f;
                break;
            case 2: // Karplus Harp (PhysMod)
                p.osc1Mode = 4; p.osc1WtPos = 0.68f; p.osc1Level = 0.86f;
                p.fltCutoffHz = 2800.0f; p.fltEnvAmt = 0.35f; p.env1DecayMs = 460.0f; p.env1ReleaseMs = 320.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.28f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.68f; p.fx.reverbMix = 0.30f;
                break;
            case 3: // Kalimba Dew (Sample)
                p.osc1Mode = 3; p.osc1Table = 4; p.osc1Level = 0.84f; p.subLevel = 0.20f;
                p.fltCutoffHz = 2200.0f; p.fltEnvAmt = 0.42f; p.env1DecayMs = 360.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 290.0f; p.fx.delayMix = 0.22f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.24f;
                break;
            case 4: // Dark Marimba (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.34f; p.fltType = 0; p.fltCutoffHz = 780.0f; p.fltEnvAmt = 0.55f;
                p.env1DecayMs = 250.0f; p.env2DecayMs = 110.0f; p.subLevel = 0.18f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.55f; p.fx.reverbMix = 0.22f;
                break;
            case 5: // Neon Arp Pin
                p.osc1Table = 1; p.osc1WtPos = 0.58f; p.osc1Unison = 2; p.osc1DetuneCents = 8.0f;
                p.osc2Table = 4; p.osc2Semi = 12; p.osc2Level = 0.32f;
                p.fltCutoffHz = 2500.0f; p.fltEnvAmt = 0.55f; p.punchAmtSt = 5.0f; p.punchDecayMs = 14.0f;
                p.env1DecayMs = 240.0f; p.env2DecayMs = 180.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 200.0f; p.fx.delayMix = 0.24f;
                break;
            case 6: // Chrome Pick
                p.osc1Table = 6; p.osc1WtPos = 0.58f; p.osc1Unison = 3; p.osc1DetuneCents = 13.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 1500.0f; p.fltDrive = 0.56f;
                p.env1DecayMs = 230.0f;
                break;
            case 7: // Velvet Guitar (PhysMod)
                p.osc1Mode = 4; p.osc1WtPos = 0.42f; p.osc1Level = 0.85f;
                p.fltType = 0; p.fltCutoffHz = 1650.0f; p.fltEnvAmt = 0.40f; p.env1DecayMs = 420.0f; p.env1ReleaseMs = 260.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.58f; p.fx.reverbMix = 0.24f;
                break;
            case 8: // Acid Bleep Pluck
                p.osc1Table = 2; p.osc1WtPos = 0.65f; p.fltType = 4; p.fltSplitMode = 1;
                p.fltCutoffHz = 1850.0f; p.fltReso = 0.44f; p.fltEnvAmt = 0.68f; p.fltDrive = 0.50f;
                p.env1DecayMs = 210.0f; p.env2DecayMs = 160.0f;
                break;
            case 9: // Starlight Pizz
                p.osc1Table = 5; p.osc1WtPos = 0.52f; p.osc2Level = 0.35f; p.osc2Table = 4; p.osc2Semi = 12;
                p.fltCutoffHz = 1600.0f; p.fltEnvAmt = 0.58f; p.env1DecayMs = 310.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 270.0f; p.fx.delayMix = 0.28f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.26f;
                break;
            case 10: // Shadow Koto (PhysMod)
                p.osc1Mode = 4; p.osc1WtPos = 0.78f; p.osc1Level = 0.82f;
                p.fltType = 0; p.fltCutoffHz = 1400.0f; p.fltReso = 0.28f; p.env1DecayMs = 300.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.62f; p.fx.reverbMix = 0.24f;
                break;
            case 11: // Bubblegum Pluck (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.22f; p.osc1Unison = 2; p.osc1DetuneCents = 7.0f;
                p.fltCutoffHz = 1450.0f; p.fltEnvAmt = 0.60f; p.env1DecayMs = 240.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.30f;
                break;
            case 12: // Iron Mandolin (PhysMod + Dist)
                p.osc1Mode = 4; p.osc1WtPos = 0.40f; p.osc1Level = 0.72f; p.env1AttackMs = 8.0f;
                p.osc2Table = 6; p.osc2WtPos = 0.45f; p.osc2Level = 0.52f;
                p.fltType = 4; p.fltSplitMode = 1; p.fltCutoffHz = 2200.0f; p.fltDrive = 0.34f; p.env1DecayMs = 420.0f; p.env1Sustain = 0.20f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.22f; p.fx.distMix = 0.22f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.52f; p.fx.reverbMix = 0.22f;
                break;
            case 13: // Glass Droplet
                p.osc1Table = 5; p.osc1WtPos = 0.30f; p.osc1Unison = 2; p.osc1DetuneCents = 6.0f;
                p.fltCutoffHz = 1800.0f; p.fltEnvAmt = 0.50f; p.env1DecayMs = 330.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.68f; p.fx.reverbMix = 0.30f;
                break;
            case 14: // Midnight Clav
                p.osc1Mode = 1; p.osc1WtPos = 0.48f; p.fltType = 1; p.fltCutoffHz = 2100.0f; p.fltReso = 0.24f; p.fltEnvAmt = 0.52f;
                p.env1DecayMs = 290.0f; p.env1Sustain = 0.14f; p.env2DecayMs = 160.0f; p.masterGainDb = -2.2f;
                r.modRoutes = { { ModSource::Velocity, ModDest::FilterCutoff, 0.42f, true } };
                break;
            case 15: // Peach Sitar
                p.osc1Table = 1; p.osc1WtPos = 0.56f; p.osc1Unison = 2; p.osc1DetuneCents = 10.0f;
                p.fltCutoffHz = 1350.0f; p.fltReso = 0.32f; p.fltEnvAmt = 0.52f; p.env1DecayMs = 370.0f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 0.7f; p.fx.phaserDepth = 0.52f; p.fx.phaserMix = 0.36f;
                break;
            case 16: // Cyber Snap (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.45f; p.osc1Unison = 3; p.osc1DetuneCents = 12.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 1400.0f; p.fltDrive = 0.48f;
                p.punchAmtSt = 8.0f; p.punchDecayMs = 16.0f; p.env1DecayMs = 230.0f;
                break;
            default: // 17: Cloud Harp (Granular + WT)
                p.osc1Mode = 0; p.osc1Table = 4; p.osc1WtPos = 0.25f; p.osc1Level = 0.72f;
                p.osc2Mode = 2; p.osc2Table = 5; p.osc2Level = 0.36f; p.osc2WtPos = 0.55f;
                p.fltCutoffHz = 2100.0f; p.fltEnvAmt = 0.45f; p.env1DecayMs = 440.0f; p.env1ReleaseMs = 360.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.76f; p.fx.reverbMix = 0.34f;
                break;
        }
    }

    static void buildKeys(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 0;
        p.osc1Level = 0.78f;
        p.subLevel = 0.14f;
        p.fltType = 1;
        p.fltCutoffHz = 2100.0f;
        p.fltReso = 0.14f;
        p.fltEnvAmt = 0.38f;
        p.fltDrive = 0.18f;
        p.env1AttackMs = 4.0f;
        p.env1DecayMs = 680.0f;
        p.env1Sustain = 0.32f;
        p.env1ReleaseMs = 320.0f;
        p.env2AttackMs = 3.0f;
        p.env2DecayMs = 360.0f;
        p.env2Sustain = 0.15f;
        p.env2ReleaseMs = 240.0f;
        p.masterGainDb = -4.0f;
        r.fxOrder = { 0, 1, 2, 3, 4, 5, 6 };

        switch (i) {
            case 0: // Pluggnb Rhodes
                p.osc1Table = 0; p.osc1WtPos = 0.18f; p.osc1Unison = 2; p.osc1DetuneCents = 6.0f;
                p.osc2Mode = 1; p.osc2Level = 0.28f; p.osc2WtPos = 0.26f; p.osc2Semi = 12;
                p.fltCutoffHz = 2200.0f; p.env1DecayMs = 820.0f; p.env1Sustain = 0.28f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 0.85f; p.fx.chorusDepth = 0.48f; p.fx.chorusMix = 0.36f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.58f; p.fx.reverbMix = 0.24f;
                break;
            case 1: // Ceramic Tine EP (Sample)
                p.osc1Mode = 3; p.osc1Table = 0; p.osc1Level = 0.84f;
                p.osc2Mode = 1; p.osc2Level = 0.22f; p.osc2WtPos = 0.20f;
                p.fltCutoffHz = 2800.0f; p.env1DecayMs = 760.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.28f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.54f; p.fx.reverbMix = 0.22f;
                break;
            case 2: // Dreamy DX Tines (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.32f; p.osc1Unison = 3; p.osc1DetuneCents = 8.0f;
                p.fltCutoffHz = 3400.0f; p.env1DecayMs = 850.0f; p.env1Sustain = 0.26f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 1.0f; p.fx.chorusMix = 0.40f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.68f; p.fx.reverbMix = 0.28f;
                break;
            case 3: // Dark Piano Noir
                p.osc1Table = 0; p.osc1WtPos = 0.38f; p.osc1Unison = 2; p.osc1DetuneCents = 7.0f;
                p.noiseType = 3; p.noiseLevel = 0.08f; p.noiseTone = 0.40f;
                p.fltType = 0; p.fltCutoffHz = 1350.0f; p.fltDrive = 0.24f; p.env1DecayMs = 640.0f; p.env1Sustain = 0.18f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.65f; p.fx.reverbMix = 0.26f;
                break;
            case 4: // Rage Synth Brass
                p.osc1Table = 2; p.osc1WtPos = 0.44f; p.osc1Unison = 5; p.osc1DetuneCents = 16.0f;
                p.fltType = 4; p.fltSplitMode = 1; p.fltCutoffHz = 2600.0f; p.fltEnvAmt = 0.52f; p.fltDrive = 0.46f;
                p.env1AttackMs = 10.0f; p.env1DecayMs = 420.0f; p.env1Sustain = 0.62f;
                break;
            case 5: // Amber Wurlie
                p.osc1Table = 1; p.osc1WtPos = 0.26f; p.osc1Unison = 2; p.osc1DetuneCents = 5.0f;
                p.fltType = 4; p.fltSplitMode = 1; p.fltCutoffHz = 1900.0f; p.fltDrive = 0.36f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.22f; p.fx.distTone = 0.58f; p.fx.distMix = 0.24f;
                break;
            case 6: // Crystal Celesta
                p.osc1Table = 4; p.osc1WtPos = 0.42f; p.osc2Level = 0.32f; p.osc2Table = 5; p.osc2Semi = 12;
                p.fltCutoffHz = 4400.0f; p.env1DecayMs = 560.0f; p.env1Sustain = 0.12f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.66f; p.fx.reverbMix = 0.28f;
                break;
            case 7: // LoFi Tape Keys
                p.osc1Table = 0; p.osc1WtPos = 0.30f; p.osc1Unison = 3; p.osc1DetuneCents = 11.0f;
                p.noiseType = 3; p.noiseLevel = 0.10f; p.noiseTone = 0.38f;
                p.fltType = 0; p.fltCutoffHz = 1450.0f; p.lfo1RateHz = 0.6f;
                r.modRoutes = { { ModSource::Lfo1, ModDest::Osc1Pitch, 0.03f, true } };
                p.fx.chorusOn = true; p.fx.chorusMix = 0.32f;
                break;
            case 8: // Gothic Organ
                p.osc1Table = 5; p.osc1WtPos = 0.48f; p.osc2Level = 0.45f; p.osc2Table = 0; p.osc2Semi = 12; p.osc2WtPos = 0.05f;
                p.fltType = 0; p.fltCutoffHz = 1850.0f; p.env1DecayMs = 500.0f; p.env1Sustain = 0.78f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.76f; p.fx.reverbMix = 0.34f;
                break;
            case 9: // Neon Polysynth
                p.osc1Table = 0; p.osc1WtPos = 0.66f; p.osc1Unison = 4; p.osc1DetuneCents = 13.0f;
                p.fltCutoffHz = 2400.0f; p.fltEnvAmt = 0.50f; p.env1DecayMs = 540.0f; p.env1Sustain = 0.48f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.34f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.24f;
                break;
            case 10: // Gritty Clav Keys
                p.osc1Mode = 1; p.osc1WtPos = 0.52f; p.fltType = 4; p.fltSplitMode = 0;
                p.fltCutoffHz = 2300.0f; p.fltDrive = 0.48f; p.env1DecayMs = 360.0f; p.env1Sustain = 0.16f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.28f; p.fx.distMix = 0.24f;
                break;
            case 11: // Velvet Chord Pad
                p.osc1Table = 1; p.osc1WtPos = 0.22f; p.osc1Unison = 4; p.osc1DetuneCents = 10.0f;
                p.fltCutoffHz = 2000.0f; p.env1AttackMs = 38.0f; p.env1Sustain = 0.62f; p.env1ReleaseMs = 460.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.38f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.68f; p.fx.reverbMix = 0.30f;
                break;
            case 12: // Glass Marimba Keys (Sample)
                p.osc1Mode = 3; p.osc1Table = 4; p.osc1Level = 0.72f;
                p.osc2Mode = 3; p.osc2Table = 1; p.osc2Level = 0.38f;
                p.fltCutoffHz = 3200.0f; p.env1DecayMs = 580.0f; p.env1Sustain = 0.22f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.26f;
                break;
            case 13: // Mosh Stabs
                p.osc1Table = 2; p.osc1WtPos = 0.62f; p.osc1Unison = 6; p.osc1DetuneCents = 20.0f;
                p.osc2Level = 0.38f; p.osc2Table = 6; p.osc2Semi = 12;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 3600.0f; p.fltDrive = 0.54f;
                p.env1DecayMs = 280.0f; p.env1Sustain = 0.25f;
                p.masterGainDb = -4.8f;
                break;
            case 14: // Midnight Bowed Keys (Sample)
                p.osc1Mode = 3; p.osc1Table = 3; p.osc1Level = 0.72f; p.subLevel = 0.22f;
                p.fltType = 0; p.fltCutoffHz = 1800.0f; p.env1AttackMs = 24.0f; p.env1Sustain = 0.55f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.70f; p.fx.reverbMix = 0.30f;
                break;
            case 15: // Sunset FM Keys
                p.osc1Mode = 1; p.osc1WtPos = 0.18f; p.osc1Unison = 2; p.osc1DetuneCents = 7.0f;
                p.osc2Table = 1; p.osc2WtPos = 0.42f; p.osc2Level = 0.38f;
                p.fltType = 0; p.fltCutoffHz = 1850.0f; p.env1DecayMs = 740.0f; p.env1Sustain = 0.36f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 0.65f; p.fx.phaserDepth = 0.72f; p.fx.phaserMix = 0.54f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.24f;
                break;
            case 16: // Chrome Harpsichord (PhysMod)
                p.osc1Mode = 0; p.osc1Table = 6; p.osc1WtPos = 0.42f; p.osc1Level = 0.76f; p.env1AttackMs = 8.0f;
                p.osc2Mode = 4; p.osc2WtPos = 0.45f; p.osc2Level = 0.32f;
                p.fltType = 1; p.fltCutoffHz = 4200.0f; p.env1DecayMs = 580.0f; p.env1Sustain = 0.32f; p.masterGainDb = -2.5f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.24f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.55f; p.fx.reverbMix = 0.24f;
                break;
            default: // 17: Cloud Nine Piano
                p.osc1Mode = 3; p.osc1Table = 0; p.osc1Level = 0.78f;
                p.osc2Mode = 0; p.osc2Table = 4; p.osc2Level = 0.28f; p.osc2Semi = 12;
                p.fltCutoffHz = 3000.0f; p.env1DecayMs = 920.0f; p.env1ReleaseMs = 520.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.36f;
                break;
        }
    }

    static void buildBell(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 0;
        p.osc1Level = 0.80f;
        p.subLevel = 0.05f;
        p.fltType = 1;
        p.fltCutoffHz = 4200.0f;
        p.fltReso = 0.16f;
        p.fltEnvAmt = 0.30f;
        p.fltDrive = 0.16f;
        p.env1AttackMs = 1.5f;
        p.env1DecayMs = 720.0f;
        p.env1Sustain = 0.05f;
        p.env1ReleaseMs = 540.0f;
        p.masterGainDb = -4.0f;
        r.fxOrder = { 0, 1, 3, 4, 5, 6, 2 };

        switch (i) {
            case 0: // Pluggnb Fairy Bell
                p.osc1Table = 4; p.osc1WtPos = 0.38f; p.osc1Unison = 3; p.osc1DetuneCents = 8.0f;
                p.osc2Mode = 1; p.osc2Level = 0.30f; p.osc2WtPos = 0.32f; p.osc2Semi = 12;
                p.fltCutoffHz = 5200.0f; p.env1DecayMs = 780.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 260.0f; p.fx.delayFeedback = 0.38f; p.fx.delayMix = 0.24f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.72f; p.fx.reverbMix = 0.30f;
                break;
            case 1: // Glass Chime
                p.osc1Table = 5; p.osc1WtPos = 0.56f; p.osc1Unison = 2; p.osc1DetuneCents = 6.0f;
                p.fltCutoffHz = 5800.0f; p.env1DecayMs = 820.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.74f; p.fx.reverbMix = 0.32f;
                break;
            case 2: // Dark Trap Bell (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.58f; p.osc1Unison = 2; p.osc1DetuneCents = 10.0f;
                p.fltType = 0; p.fltCutoffHz = 2400.0f; p.fltDrive = 0.28f; p.env1DecayMs = 950.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.78f; p.fx.reverbDamp = 0.55f; p.fx.reverbMix = 0.34f;
                break;
            case 3: // Rage Cyber Bell
                p.osc1Table = 6; p.osc1WtPos = 0.65f; p.osc1Unison = 4; p.osc1DetuneCents = 15.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 4600.0f; p.fltDrive = 0.54f; p.env1DecayMs = 540.0f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.26f; p.fx.distMix = 0.22f;
                break;
            case 4: // Celestial Musicbox
                p.osc1Table = 4; p.osc1WtPos = 0.44f; p.osc1Unison = 2; p.osc1DetuneCents = 5.0f;
                p.osc2Mode = 1; p.osc2Level = 0.34f; p.osc2Semi = 12; p.osc2WtPos = 0.28f;
                p.fltCutoffHz = 5600.0f; p.env1DecayMs = 540.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.34f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.68f; p.fx.reverbMix = 0.28f;
                break;
            case 5: // Ceramic Glock (Sample)
                p.osc1Mode = 3; p.osc1Table = 0; p.osc1Level = 0.76f;
                p.osc2Mode = 0; p.osc2Table = 4; p.osc2Level = 0.38f; p.osc2Semi = 12;
                p.fltCutoffHz = 5400.0f; p.env1DecayMs = 640.0f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.26f;
                break;
            case 6: // Cursed Tubular
                p.osc1Mode = 1; p.osc1WtPos = 0.38f; p.osc1Semi = 0; p.osc2Table = 5; p.osc2Semi = 12; p.osc2Level = 0.30f;
                p.fltType = 0; p.fltCutoffHz = 2900.0f; p.env1DecayMs = 1200.0f; p.env1ReleaseMs = 760.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.84f; p.fx.reverbMix = 0.38f;
                break;
            case 7: // Starlight Chime
                p.osc1Table = 4; p.osc1WtPos = 0.50f; p.osc1Unison = 4; p.osc1DetuneCents = 12.0f; p.osc1Width = 0.95f;
                p.osc3Level = 0.28f; p.osc3Table = 5; p.osc3Semi = 12;
                p.fltCutoffHz = 5600.0f; p.env1DecayMs = 880.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.78f; p.fx.reverbMix = 0.34f;
                break;
            case 8: // Rusty Anvil Bell
                p.osc1Table = 6; p.osc1WtPos = 0.78f; p.fltType = 4; p.fltSplitMode = 1;
                p.fltCutoffHz = 3600.0f; p.fltDrive = 0.58f; p.env1DecayMs = 620.0f;
                p.fx.distOn = true; p.fx.distType = 1; p.fx.distDrive = 0.30f; p.fx.distMix = 0.24f;
                break;
            case 9: // Kalimba Bell (Sample + FM)
                p.osc1Mode = 3; p.osc1Table = 4; p.osc1Level = 0.74f;
                p.osc2Mode = 1; p.osc2Level = 0.34f; p.osc2WtPos = 0.36f;
                p.fltCutoffHz = 4200.0f; p.env1DecayMs = 700.0f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.26f;
                break;
            case 10: // Frost Crystal (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.48f; p.osc1Unison = 3; p.osc1DetuneCents = 9.0f;
                p.fltCutoffHz = 6200.0f; p.env1DecayMs = 740.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 230.0f; p.fx.delayMix = 0.26f;
                p.fx.reverbOn = true; p.fx.reverbMix = 0.28f;
                break;
            case 11: // Velvet Vibraphone
                p.osc1Table = 4; p.osc1WtPos = 0.46f; p.osc2Table = 5; p.osc2Semi = 12; p.osc2Level = 0.32f;
                p.fltCutoffHz = 4400.0f; p.env1DecayMs = 960.0f;
                p.lfo1RateHz = 4.6f;
                r.modRoutes = { { ModSource::Lfo1, ModDest::Osc1Level, 0.22f, true } };
                p.fx.reverbOn = true; p.fx.reverbSize = 0.65f; p.fx.reverbMix = 0.28f;
                break;
            case 12: // Neon Laser Bell
                p.osc1Table = 4; p.osc1WtPos = 0.62f; p.punchAmtSt = 10.0f; p.punchDecayMs = 20.0f;
                p.fltType = 4; p.fltSplitMode = 2; p.fltCutoffHz = 5000.0f; p.fltDrive = 0.36f; p.env1DecayMs = 580.0f;
                break;
            case 13: // Hollow Temple Bell
                p.osc1Table = 5; p.osc1WtPos = 0.32f; p.fltType = 0; p.fltCutoffHz = 2600.0f; p.fltReso = 0.28f;
                p.env1DecayMs = 1150.0f; p.env2ToWt = 0.30f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.36f;
                break;
            case 14: // Sugar Plugg Bell
                p.osc1Table = 4; p.osc1WtPos = 0.28f; p.osc1Unison = 2; p.osc1DetuneCents = 7.0f;
                p.fltCutoffHz = 4600.0f; p.env1DecayMs = 480.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.30f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 220.0f; p.fx.delayMix = 0.20f;
                break;
            case 15: // Chrome Gonglet (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.55f; p.osc1Unison = 3; p.osc1DetuneCents = 12.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 4200.0f; p.fltDrive = 0.44f; p.env1DecayMs = 800.0f;
                break;
            case 16: // Aurora Windchime (Granular + Bell)
                p.osc1Table = 4; p.osc1WtPos = 0.42f; p.osc1Level = 0.72f;
                p.osc2Mode = 2; p.osc2Table = 5; p.osc2Level = 0.34f; p.osc2Semi = 12;
                p.fltCutoffHz = 5200.0f; p.env1DecayMs = 900.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.36f;
                break;
            default: // 17: Karplus Bell (PhysMod)
                p.osc1Mode = 4; p.osc1WtPos = 0.60f; p.osc1Level = 0.84f; p.env1AttackMs = 6.5f;
                p.fltCutoffHz = 3800.0f; p.env1DecayMs = 820.0f; p.env1ReleaseMs = 560.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.70f; p.fx.reverbMix = 0.30f;
                break;
        }
    }

    static void buildTexture(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 0;
        p.osc1Level = 0.70f;
        p.subLevel = 0.10f;
        p.fltType = 1;
        p.fltCutoffHz = 2400.0f;
        p.fltReso = 0.22f;
        p.fltEnvAmt = 0.24f;
        p.fltDrive = 0.22f;
        p.env1AttackMs = 320.0f;
        p.env1DecayMs = 800.0f;
        p.env1Sustain = 0.78f;
        p.env1ReleaseMs = 720.0f;
        p.lfo1RateHz = 0.45f;
        p.lfo1ToWt = 0.35f;
        p.lfo1ToCut = 0.22f;
        p.masterGainDb = -4.5f;
        r.fxOrder = { 1, 2, 3, 4, 5, 0, 6 };

        switch (i) {
            case 0: // Granular Rain
                p.osc1Mode = 2; p.osc1Table = 4; p.osc1WtPos = 0.55f; p.osc1Unison = 3; p.osc1DetuneCents = 14.0f;
                p.noiseType = 2; p.noiseLevel = 0.14f; p.noiseTone = 0.72f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.84f; p.fx.reverbMix = 0.42f;
                break;
            case 1: // Vinyl Attic Haze
                p.osc1Table = 0; p.osc1WtPos = 0.42f; p.osc1Unison = 4; p.osc1DetuneCents = 15.0f;
                p.noiseType = 3; p.noiseLevel = 0.18f; p.noiseTone = 0.44f;
                p.fltType = 0; p.fltCutoffHz = 1500.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.38f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.68f; p.fx.reverbMix = 0.32f;
                break;
            case 2: // Dark Alley Drone
                p.osc1Table = 1; p.osc1WtPos = 0.30f; p.osc1Unison = 4; p.osc1DetuneCents = 18.0f;
                p.fltType = 2; p.fltCutoffHz = 900.0f; p.fltReso = 0.36f; p.lfo1RateHz = 0.25f; p.lfo1ToCut = 0.34f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.82f; p.fx.reverbMix = 0.40f;
                break;
            case 3: // Rage Static Bed
                p.osc1Table = 2; p.osc1WtPos = 0.65f; p.osc1Unison = 5; p.osc1DetuneCents = 22.0f;
                p.noiseType = 0; p.noiseLevel = 0.16f; p.noiseTone = 0.60f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 2800.0f; p.fltDrive = 0.50f;
                break;
            case 4: // Glass Choir Mist (Sample)
                p.osc1Mode = 3; p.osc1Table = 1; p.osc1Level = 0.78f;
                p.fltCutoffHz = 3000.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.88f; p.fx.reverbMix = 0.46f;
                break;
            case 5: // Cyber Swarm (Granular)
                p.osc1Mode = 2; p.osc1Table = 7; p.osc1WtPos = 0.58f; p.osc1Unison = 3;
                p.lfo2Shape = 3; p.lfo2RateHz = 2.4f;
                r.modRoutes = { { ModSource::Lfo2, ModDest::Pan, 0.55f, true }, { ModSource::Lfo1, ModDest::Osc1WtPos, 0.45f, true } };
                p.fx.delayOn = true; p.fx.delayTimeMs = 240.0f; p.fx.delayMix = 0.30f;
                break;
            case 6: // Pluggnb Air Bed
                p.osc1Table = 5; p.osc1WtPos = 0.40f; p.osc1Unison = 4; p.osc1DetuneCents = 11.0f;
                p.noiseType = 2; p.noiseLevel = 0.12f; p.noiseTone = 0.80f;
                p.fltCutoffHz = 3800.0f;
                p.fx.chorusOn = true; p.fx.chorusMix = 0.42f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.78f; p.fx.reverbMix = 0.38f;
                break;
            case 7: // Submerged Formant (Sample + Phaser)
                p.osc1Mode = 3; p.osc1Table = 5; p.osc1Level = 0.76f;
                p.fltType = 0; p.fltCutoffHz = 1350.0f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 0.28f; p.fx.phaserDepth = 0.70f; p.fx.phaserFeedback = 0.58f; p.fx.phaserMix = 0.52f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.38f;
                break;
            case 8: // Solar Wind
                p.osc1Table = 4; p.osc1WtPos = 0.60f; p.osc1Unison = 5; p.osc1DetuneCents = 16.0f;
                p.noiseType = 2; p.noiseLevel = 0.16f; p.noiseTone = 0.76f;
                p.fltType = 4; p.fltSplitMode = 2; p.fltCutoffHz = 4200.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 380.0f; p.fx.delayMix = 0.28f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.76f; p.fx.reverbMix = 0.34f;
                break;
            case 9: // Bowed Ghost (Sample)
                p.osc1Mode = 3; p.osc1Table = 3; p.osc1Level = 0.76f;
                p.fltType = 2; p.fltCutoffHz = 1400.0f; p.fltReso = 0.26f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.84f; p.fx.reverbMix = 0.42f;
                break;
            case 10: // Neon Pulse Weave
                p.osc1Table = 2; p.osc1WtPos = 0.45f; p.osc1Unison = 4; p.osc1DetuneCents = 16.0f;
                p.lfo1Shape = 2; p.lfo1RateHz = 3.6f; p.lfo1ToCut = 0.40f;
                p.fltCutoffHz = 2200.0f; p.env1AttackMs = 120.0f;
                break;
            case 11: // Peach Tape Clouds
                p.osc1Table = 1; p.osc1WtPos = 0.34f; p.osc1Unison = 5; p.osc1DetuneCents = 14.0f;
                p.fltCutoffHz = 2400.0f;
                p.fx.chorusOn = true; p.fx.chorusRateHz = 0.65f; p.fx.chorusDepth = 0.60f; p.fx.chorusMix = 0.46f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.78f; p.fx.reverbMix = 0.36f;
                break;
            case 12: // Metallic Shimmer (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.42f; p.osc1Unison = 3; p.osc1DetuneCents = 10.0f;
                p.osc2Table = 5; p.osc2Level = 0.30f; p.osc2Semi = 12;
                p.fltCutoffHz = 4400.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.82f; p.fx.reverbMix = 0.38f;
                break;
            case 13: // Cinder Crackle Bed (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.50f; p.osc1Unison = 4; p.osc1DetuneCents = 16.0f;
                p.noiseType = 3; p.noiseLevel = 0.14f; p.noiseTone = 0.50f;
                p.fltType = 4; p.fltSplitMode = 1; p.fltCutoffHz = 2100.0f; p.fltDrive = 0.40f;
                break;
            case 14: // Karplus Wind Harp (PhysMod)
                p.osc1Mode = 4; p.osc1WtPos = 0.64f; p.osc1Level = 0.82f;
                p.fltCutoffHz = 3000.0f; p.env1AttackMs = 180.0f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.84f; p.fx.reverbMix = 0.42f;
                break;
            case 15: // Midnight Radio
                p.osc1Table = 0; p.osc1WtPos = 0.68f; p.osc1Unison = 3; p.osc1DetuneCents = 12.0f;
                p.osc2Table = 5; p.osc2Semi = 12; p.osc2Level = 0.32f;
                p.noiseType = 3; p.noiseLevel = 0.16f; p.noiseTone = 0.60f;
                p.fltType = 1; p.fltCutoffHz = 3400.0f; p.fltReso = 0.24f; p.masterGainDb = -2.5f;
                break;
            case 16: // Crystal Cave (Granular)
                p.osc1Mode = 2; p.osc1Table = 5; p.osc1WtPos = 0.66f; p.osc1Unison = 3;
                p.fltCutoffHz = 4600.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 310.0f; p.fx.delayFeedback = 0.45f; p.fx.delayMix = 0.32f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.36f;
                break;
            default: // 17: Mosh Tension Bed
                p.osc1Table = 6; p.osc1WtPos = 0.48f; p.osc1Unison = 5; p.osc1DetuneCents = 20.0f;
                p.fltType = 4; p.fltSplitMode = 0; p.fltCutoffHz = 1800.0f; p.fltEnvAmt = 0.48f; p.fltDrive = 0.52f;
                p.env2AttackMs = 450.0f;
                break;
        }
    }

    static void buildFX(int i, PatchRecipe& r)
    {
        auto& p = r.params;
        p.voiceMode = 1; // Mono
        p.osc1Level = 0.78f;
        p.subLevel = 0.15f;
        p.fltType = 4;
        p.fltSplitMode = 0;
        p.fltCutoffHz = 2600.0f;
        p.fltReso = 0.34f;
        p.fltEnvAmt = 0.50f;
        p.fltDrive = 0.38f;
        p.env1AttackMs = 4.0f;
        p.env1DecayMs = 480.0f;
        p.env1Sustain = 0.25f;
        p.env1ReleaseMs = 320.0f;
        p.masterGainDb = -4.2f;
        r.fxOrder = { 0, 2, 1, 3, 4, 5, 6 };

        switch (i) {
            case 0: // Rage Laser Zap
                p.osc1Table = 2; p.osc1WtPos = 0.55f; p.osc1Unison = 3; p.osc1DetuneCents = 14.0f; p.osc1Width = 0.65f;
                p.punchAmtSt = 24.0f; p.punchDecayMs = 95.0f;
                p.fltCutoffHz = 3800.0f; p.fltDrive = 0.54f; p.env1DecayMs = 320.0f; p.env1Sustain = 0.05f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 160.0f; p.fx.delayMix = 0.26f;
                break;
            case 1: // Pluggnb Sparkle
                p.voiceMode = 0; p.osc1Table = 4; p.osc1WtPos = 0.45f; p.osc1Unison = 4; p.osc1DetuneCents = 14.0f;
                p.lfo1Shape = 1; p.lfo1RateHz = 7.5f; p.lfo1ToWt = 0.45f;
                p.fltType = 1; p.fltCutoffHz = 5200.0f; p.env1AttackMs = 45.0f; p.env1DecayMs = 620.0f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 210.0f; p.fx.delayMix = 0.30f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.78f; p.fx.reverbMix = 0.36f;
                break;
            case 2: // Sub Impact Boom
                p.osc1Table = 3; p.osc1WtPos = 0.12f; p.subLevel = 0.80f; p.punchAmtSt = 22.0f; p.punchDecayMs = 130.0f;
                p.fltType = 0; p.fltCutoffHz = 340.0f; p.fltDrive = 0.38f; p.env1DecayMs = 980.0f; p.env1Sustain = 0.08f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.74f; p.fx.reverbDamp = 0.65f; p.fx.reverbMix = 0.26f;
                break;
            case 3: // Phaser Riser
                p.osc1Table = 2; p.osc1Unison = 5; p.osc1DetuneCents = 20.0f;
                p.env1AttackMs = 380.0f; p.env1Sustain = 0.85f; p.fltCutoffHz = 1200.0f; p.fltEnvAmt = 0.72f; p.env2AttackMs = 450.0f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 1.8f; p.fx.phaserDepth = 0.75f; p.fx.phaserFeedback = 0.65f; p.fx.phaserMix = 0.55f;
                break;
            case 4: // Cyber Glitch Burst (FM)
                p.osc1Mode = 1; p.osc1WtPos = 0.75f; p.lfo1Shape = 3; p.lfo1RateHz = 11.0f; p.lfo1ToWt = 0.55f; p.lfo1ToCut = 0.40f;
                p.fltSplitMode = 0; p.fltCutoffHz = 3200.0f; p.fltDrive = 0.55f; p.env1DecayMs = 420.0f;
                break;
            case 5: // Velvet Reverse Air
                p.osc1Table = 5; p.osc1WtPos = 0.35f; p.noiseType = 2; p.noiseLevel = 0.24f; p.noiseTone = 0.78f;
                p.fltType = 1; p.fltCutoffHz = 3600.0f; p.env1AttackMs = 420.0f; p.env1Sustain = 0.75f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.76f; p.fx.reverbMix = 0.36f;
                break;
            case 6: // Acid Siren Drop
                p.osc1Table = 6; p.osc1WtPos = 0.52f; p.punchAmtSt = 18.0f; p.punchDecayMs = 150.0f;
                p.fltSplitMode = 0; p.fltCutoffHz = 1400.0f; p.fltReso = 0.56f; p.fltDrive = 0.56f;
                break;
            case 7: // Glass Shatter FX (FM)
                p.voiceMode = 0; p.osc1Mode = 1; p.osc1WtPos = 0.70f; p.osc1Unison = 3; p.osc1DetuneCents = 18.0f;
                p.fltType = 1; p.fltCutoffHz = 5800.0f; p.env1DecayMs = 380.0f; p.env1Sustain = 0.05f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 140.0f; p.fx.delayFeedback = 0.50f; p.fx.delayMix = 0.35f;
                break;
            case 8: // Dark Portal Sweep (Granular)
                p.osc1Mode = 2; p.osc1Table = 1; p.osc1WtPos = 0.42f; p.osc1Unison = 3; p.osc1Level = 0.90f;
                p.osc2Table = 1; p.osc2WtPos = 0.35f; p.osc2Level = 0.45f;
                p.fltType = 1; p.fltCutoffHz = 2600.0f; p.fltReso = 0.36f; p.lfo1RateHz = 0.7f; p.lfo1ToCut = 0.45f;
                p.env1AttackMs = 60.0f; p.env1Sustain = 0.72f; p.masterGainDb = -1.5f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.36f;
                break;
            case 9: // Arcade Coin Blip
                p.osc1Table = 4; p.osc1WtPos = 0.62f; p.osc2Table = 0; p.osc2Semi = 12; p.osc2Level = 0.38f;
                p.punchAmtSt = 10.0f; p.punchDecayMs = 32.0f;
                p.fltType = 1; p.fltCutoffHz = 5600.0f; p.env1DecayMs = 240.0f; p.env1Sustain = 0.04f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 150.0f; p.fx.delayMix = 0.25f;
                break;
            case 10: // Industrial Clang
                p.osc1Table = 6; p.osc1WtPos = 0.82f; p.osc2Mode = 1; p.osc2Level = 0.48f; p.osc2WtPos = 0.68f; p.osc2Semi = 7;
                p.fltSplitMode = 1; p.fltCutoffHz = 3400.0f; p.fltDrive = 0.62f; p.env1DecayMs = 540.0f; p.env1Sustain = 0.06f;
                p.fx.distOn = true; p.fx.distType = 1; p.fx.distDrive = 0.36f; p.fx.distMix = 0.30f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.74f; p.fx.reverbMix = 0.32f;
                break;
            case 11: // Starlight Downlifter
                p.osc1Table = 4; p.osc1WtPos = 0.50f; p.osc1Unison = 4; p.osc1DetuneCents = 14.0f;
                p.punchAmtSt = 16.0f; p.punchDecayMs = 220.0f; p.fltType = 1; p.fltCutoffHz = 4400.0f;
                p.env1DecayMs = 760.0f; p.env1Sustain = 0.10f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.80f; p.fx.reverbMix = 0.36f;
                break;
            case 12: // Mosh Horn Blast (Sample Brass)
                p.osc1Mode = 3; p.osc1Table = 2; p.osc1Level = 0.84f; p.subLevel = 0.35f;
                p.osc2Mode = 0; p.osc2Table = 2; p.osc2Level = 0.42f; p.osc2Unison = 4; p.osc2DetuneCents = 18.0f;
                p.fltSplitMode = 1; p.fltCutoffHz = 3200.0f; p.fltDrive = 0.58f; p.env1DecayMs = 640.0f; p.env1Sustain = 0.60f;
                p.fx.distOn = true; p.fx.distType = 0; p.fx.distDrive = 0.36f; p.fx.distMix = 0.30f;
                break;
            case 13: // Vinyl Stop Plunge
                p.osc1Table = 0; p.osc1WtPos = 0.65f; p.osc1Unison = 3; p.osc1DetuneCents = 12.0f;
                p.noiseType = 3; p.noiseLevel = 0.14f;
                p.punchAmtSt = 24.0f; p.punchDecayMs = 240.0f; p.fltType = 0; p.fltCutoffHz = 1800.0f;
                break;
            case 14: // Plasma Telemetry (Custom WT)
                p.osc1WtSource = 1; p.osc1WtPos = 0.50f; p.lfo1Shape = 0; p.lfo1RateHz = 9.0f; p.lfo1ToWt = 0.50f; p.lfo1ToCut = 0.36f;
                p.fltCutoffHz = 3600.0f; p.env1Sustain = 0.55f;
                break;
            case 15: // Hollow Echo Ping
                p.osc1Table = 5; p.osc1WtPos = 0.42f; p.osc1Level = 0.92f;
                p.fltType = 1; p.fltCutoffHz = 2800.0f; p.fltReso = 0.38f;
                p.env1DecayMs = 460.0f; p.env1Sustain = 0.14f; p.masterGainDb = -1.5f;
                p.fx.delayOn = true; p.fx.delayTimeMs = 280.0f; p.fx.delayFeedback = 0.55f; p.fx.delayMix = 0.38f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.72f; p.fx.reverbMix = 0.30f;
                break;
            case 16: // Granular Warp
                p.osc1Mode = 2; p.osc1Table = 6; p.osc1WtPos = 0.55f; p.osc1Unison = 3;
                p.lfo1RateHz = 3.2f; p.lfo1ToWt = 0.48f; p.env1Sustain = 0.60f;
                p.fx.phaserOn = true; p.fx.phaserRateHz = 1.4f; p.fx.phaserDepth = 0.65f; p.fx.phaserMix = 0.48f;
                break;
            default: // 17: Neon Whoosh Hit
                p.osc1Table = 2; p.osc1WtPos = 0.40f; p.noiseType = 0; p.noiseLevel = 0.32f; p.noiseTone = 0.68f;
                p.fltSplitMode = 2; p.fltCutoffHz = 2800.0f; p.fltEnvAmt = 0.65f;
                p.env1AttackMs = 140.0f; p.env1DecayMs = 460.0f; p.env1Sustain = 0.15f;
                p.fx.reverbOn = true; p.fx.reverbSize = 0.70f; p.fx.reverbMix = 0.32f;
                break;
        }
    }

    std::vector<FactoryPresetMeta> metas_;
    mutable std::mutex fpMutex_;
    mutable std::array<std::vector<AudioFingerprint>, kNumSoundTypes> typeFingerprints_;
};

} // namespace solen
