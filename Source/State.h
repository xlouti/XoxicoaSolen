#pragma once
#include "dsp/ModMatrix.h"
#include "dsp/EffectsRack.h"
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace solen {

inline constexpr int kCurrentStateSchemaVersion = 4;

struct EmbeddedWavetable {
    int slot = 0;
    juce::String name;
    int frameCount = 0;
    int frameSize = 0;
    std::vector<float> samples; // frameCount * frameSize
};

struct EmbeddedSample {
    juce::String name;
    double sampleRate = 48000.0;
    double rootFreqHz = 261.6255653;
    std::vector<float> mono;
};

enum class MacroTarget : int {
    None = 0,
    CutoffOct,    // octaves (-2.5 .. +2.5)
    WtPos,        // -0.6 .. +0.6
    Drive,        // -0.6 .. +0.6
    Reso,         // -0.45 .. +0.45
    Detune,       // cents (-18 .. +18)
    Width,        // -0.6 .. +0.6
    SubLevel,     // -0.6 .. +0.6
    PunchAmt,     // semitones (-14 .. +14)
    EnvAmt,       // -0.6 .. +0.6
    LfoRate,      // multiplicative octaves (-2.0 .. +2.0)
    LfoToWt,      // -0.6 .. +0.6
    LfoToCut,     // -0.6 .. +0.6
    Env2ToWt,     // -0.6 .. +0.6
    Env1DecayMul, // multiplicative octaves (-1.5 .. +1.5)
    Env1RelMul    // multiplicative octaves (-1.5 .. +1.5)
};

struct MacroRoute {
    MacroTarget target = MacroTarget::None;
    float depth = 0.0f;
};

struct MacroDefinition {
    juce::String name = "Macro";
    std::array<MacroRoute, 3> routes{};
};

struct GeneratorControls {
    int type = 0; // SoundType
    int mood = 0; // SoundMood
    float brightness = 0.55f;
    float movement   = 0.45f;
    float complexity = 0.50f;
    float weirdness  = 0.20f;
};

struct SectionLocks {
    bool osc    = false;
    bool filter = false;
    bool env    = false;
    bool mod    = false;
    bool play   = false;
};

struct ExtraPluginState {
    int schemaVersion = kCurrentStateSchemaVersion;
    int loadedSchemaVersion = kCurrentStateSchemaVersion;
    uint64_t randomSeed = 0x501E4000C0FFEE11ULL;
    bool randomSeedLocked = true;

    // Stage 3 metadata
    juce::String patchName = "Init Solen";
    int patchType = 0;
    int patchMood = 0;
    float patchScore = 0.0f;
    bool isGenerated = false;
    bool isFavorite = false;
    GeneratorControls genControls;
    SectionLocks locks;
    std::array<MacroDefinition, 4> macros = {{
        { "Tone",   {{ { MacroTarget::CutoffOct, 1.5f },  { MacroTarget::WtPos, 0.35f }, {} }} },
        { "Grit",   {{ { MacroTarget::Drive, 0.45f },     { MacroTarget::Reso, 0.20f },  {} }} },
        { "Motion", {{ { MacroTarget::LfoToWt, 0.40f },   { MacroTarget::LfoToCut, 0.30f }, {} }} },
        { "Width",  {{ { MacroTarget::Detune, 10.0f },    { MacroTarget::Width, 0.40f }, {} }} }
    }};
    std::vector<EmbeddedWavetable> wavetables;

    // Stage 4 additions: Modulation Matrix, Reorderable FX order, Microtuning (.scl), Custom WAV sample
    std::vector<ModRoute> modRoutes;
    std::array<int, kNumEffects> fxOrder = { 0, 1, 2, 3, 4, 5, 6 };
    juce::String scalaName;
    juce::String scalaText;
    EmbeddedSample customSample;
};

inline juce::ValueTree serializeExtraState(const ExtraPluginState& extra)
{
    juce::ValueTree meta("SolenMeta");
    meta.setProperty("schemaVersion", kCurrentStateSchemaVersion, nullptr);
    meta.setProperty("randomSeed", static_cast<juce::int64>(extra.randomSeed), nullptr);
    meta.setProperty("randomSeedLocked", extra.randomSeedLocked, nullptr);

    meta.setProperty("patchName", extra.patchName, nullptr);
    meta.setProperty("patchType", extra.patchType, nullptr);
    meta.setProperty("patchMood", extra.patchMood, nullptr);
    meta.setProperty("patchScore", extra.patchScore, nullptr);
    meta.setProperty("isGenerated", extra.isGenerated, nullptr);
    meta.setProperty("isFavorite", extra.isFavorite, nullptr);

    meta.setProperty("genType", extra.genControls.type, nullptr);
    meta.setProperty("genMood", extra.genControls.mood, nullptr);
    meta.setProperty("genBright", extra.genControls.brightness, nullptr);
    meta.setProperty("genMove", extra.genControls.movement, nullptr);
    meta.setProperty("genComp", extra.genControls.complexity, nullptr);
    meta.setProperty("genWeird", extra.genControls.weirdness, nullptr);

    meta.setProperty("lockOsc", extra.locks.osc, nullptr);
    meta.setProperty("lockFlt", extra.locks.filter, nullptr);
    meta.setProperty("lockEnv", extra.locks.env, nullptr);
    meta.setProperty("lockMod", extra.locks.mod, nullptr);
    meta.setProperty("lockPlay", extra.locks.play, nullptr);

    // Stage 4: FX order & Scala tuning
    juce::String fxOrderStr;
    for (int i = 0; i < kNumEffects; ++i) {
        if (i > 0) fxOrderStr += ",";
        fxOrderStr += juce::String(extra.fxOrder[static_cast<size_t>(i)]);
    }
    meta.setProperty("fxOrder", fxOrderStr, nullptr);
    meta.setProperty("scalaName", extra.scalaName, nullptr);
    meta.setProperty("scalaText", extra.scalaText, nullptr);

    juce::ValueTree macroList("Macros");
    for (int i = 0; i < 4; ++i) {
        juce::ValueTree m("Macro");
        m.setProperty("index", i, nullptr);
        m.setProperty("name", extra.macros[static_cast<size_t>(i)].name, nullptr);
        for (int r = 0; r < 3; ++r) {
            const auto& rt = extra.macros[static_cast<size_t>(i)].routes[static_cast<size_t>(r)];
            m.setProperty("t" + juce::String(r), static_cast<int>(rt.target), nullptr);
            m.setProperty("d" + juce::String(r), rt.depth, nullptr);
        }
        macroList.addChild(m, -1, nullptr);
    }
    meta.addChild(macroList, -1, nullptr);

    juce::ValueTree modList("ModRoutes");
    for (const auto& rt : extra.modRoutes) {
        juce::ValueTree node("Route");
        node.setProperty("src", static_cast<int>(rt.source), nullptr);
        node.setProperty("dst", static_cast<int>(rt.dest), nullptr);
        node.setProperty("depth", rt.depth, nullptr);
        node.setProperty("on", rt.enabled, nullptr);
        modList.addChild(node, -1, nullptr);
    }
    meta.addChild(modList, -1, nullptr);

    juce::ValueTree wtList("Wavetables");
    for (const auto& wt : extra.wavetables) {
        juce::ValueTree node("Wavetable");
        node.setProperty("slot", wt.slot, nullptr);
        node.setProperty("name", wt.name, nullptr);
        node.setProperty("frameCount", wt.frameCount, nullptr);
        node.setProperty("frameSize", wt.frameSize, nullptr);
        if (!wt.samples.empty()) {
            juce::MemoryBlock mb(wt.samples.data(), wt.samples.size() * sizeof(float));
            node.setProperty("data", mb.toBase64Encoding(), nullptr);
        }
        wtList.addChild(node, -1, nullptr);
    }
    meta.addChild(wtList, -1, nullptr);

    if (!extra.customSample.mono.empty()) {
        juce::ValueTree smp("CustomSample");
        smp.setProperty("name", extra.customSample.name, nullptr);
        smp.setProperty("sr", extra.customSample.sampleRate, nullptr);
        smp.setProperty("rootHz", extra.customSample.rootFreqHz, nullptr);
        juce::MemoryBlock mb(extra.customSample.mono.data(), extra.customSample.mono.size() * sizeof(float));
        smp.setProperty("data", mb.toBase64Encoding(), nullptr);
        meta.addChild(smp, -1, nullptr);
    }

    return meta;
}

inline ExtraPluginState deserializeExtraState(const juce::ValueTree& root)
{
    ExtraPluginState extra;
    auto meta = root.getChildWithName("SolenMeta");
    if (!meta.isValid()) {
        extra.loadedSchemaVersion = 1;
        extra.schemaVersion = kCurrentStateSchemaVersion;
        for (auto& m : extra.macros)
            m.routes = {};
        return extra;
    }

    const int ver = static_cast<int>(meta.getProperty("schemaVersion", 1));
    extra.loadedSchemaVersion = ver;
    extra.randomSeed = static_cast<uint64_t>(static_cast<juce::int64>(
        meta.getProperty("randomSeed", static_cast<juce::int64>(extra.randomSeed))));
    extra.randomSeedLocked = static_cast<bool>(meta.getProperty("randomSeedLocked", true));

    if (ver >= 3) {
        extra.patchName   = meta.getProperty("patchName", "Init Solen").toString();
        extra.patchType   = static_cast<int>(meta.getProperty("patchType", 0));
        extra.patchMood   = static_cast<int>(meta.getProperty("patchMood", 0));
        extra.patchScore  = static_cast<float>(meta.getProperty("patchScore", 0.0f));
        extra.isGenerated = static_cast<bool>(meta.getProperty("isGenerated", false));
        extra.isFavorite  = static_cast<bool>(meta.getProperty("isFavorite", false));
        extra.genControls.type       = static_cast<int>(meta.getProperty("genType", 0));
        extra.genControls.mood       = static_cast<int>(meta.getProperty("genMood", 0));
        extra.genControls.brightness = static_cast<float>(meta.getProperty("genBright", 0.55f));
        extra.genControls.movement   = static_cast<float>(meta.getProperty("genMove", 0.45f));
        extra.genControls.complexity = static_cast<float>(meta.getProperty("genComp", 0.50f));
        extra.genControls.weirdness  = static_cast<float>(meta.getProperty("genWeird", 0.20f));
        extra.locks.osc    = static_cast<bool>(meta.getProperty("lockOsc", false));
        extra.locks.filter = static_cast<bool>(meta.getProperty("lockFlt", false));
        extra.locks.env    = static_cast<bool>(meta.getProperty("lockEnv", false));
        extra.locks.mod    = static_cast<bool>(meta.getProperty("lockMod", false));
        extra.locks.play   = static_cast<bool>(meta.getProperty("lockPlay", false));

        auto macroList = meta.getChildWithName("Macros");
        if (macroList.isValid()) {
            for (int i = 0; i < macroList.getNumChildren(); ++i) {
                auto m = macroList.getChild(i);
                const int idx = static_cast<int>(m.getProperty("index", i));
                if (idx < 0 || idx >= 4) continue;
                auto& dst = extra.macros[static_cast<size_t>(idx)];
                dst.name = m.getProperty("name", "Macro").toString();
                for (int r = 0; r < 3; ++r) {
                    dst.routes[static_cast<size_t>(r)].target =
                        static_cast<MacroTarget>(static_cast<int>(m.getProperty("t" + juce::String(r), 0)));
                    dst.routes[static_cast<size_t>(r)].depth =
                        static_cast<float>(m.getProperty("d" + juce::String(r), 0.0f));
                }
            }
        }
    } else {
        for (auto& m : extra.macros)
            m.routes = {};
    }

    if (ver >= 4) {
        auto fxStr = meta.getProperty("fxOrder", "").toString();
        if (fxStr.isNotEmpty()) {
            juce::StringArray tokens;
            tokens.addTokens(fxStr, ",", "");
            if (tokens.size() == kNumEffects) {
                std::array<bool, kNumEffects> seen{};
                bool valid = true;
                std::array<int, kNumEffects> parsed{};
                for (int i = 0; i < kNumEffects; ++i) {
                    const int v = tokens[i].getIntValue();
                    if (v < 0 || v >= kNumEffects || seen[static_cast<size_t>(v)]) {
                        valid = false;
                        break;
                    }
                    seen[static_cast<size_t>(v)] = true;
                    parsed[static_cast<size_t>(i)] = v;
                }
                if (valid)
                    extra.fxOrder = parsed;
            }
        }
        extra.scalaName = meta.getProperty("scalaName", "").toString();
        extra.scalaText = meta.getProperty("scalaText", "").toString();

        auto modList = meta.getChildWithName("ModRoutes");
        if (modList.isValid()) {
            extra.modRoutes.clear();
            for (int i = 0; i < modList.getNumChildren() && i < kMaxModRoutes; ++i) {
                auto node = modList.getChild(i);
                ModRoute rt;
                rt.source = static_cast<ModSource>(std::clamp(static_cast<int>(node.getProperty("src", 0)), 0, kNumModSources - 1));
                rt.dest = static_cast<ModDest>(std::clamp(static_cast<int>(node.getProperty("dst", 0)), 0, kNumModDests - 1));
                rt.depth = std::clamp(static_cast<float>(node.getProperty("depth", 0.0f)), -1.0f, 1.0f);
                rt.enabled = static_cast<bool>(node.getProperty("on", true));
                extra.modRoutes.push_back(rt);
            }
        }

        auto smp = meta.getChildWithName("CustomSample");
        if (smp.isValid()) {
            extra.customSample.name = smp.getProperty("name", "").toString();
            extra.customSample.sampleRate = static_cast<double>(smp.getProperty("sr", 48000.0));
            extra.customSample.rootFreqHz = static_cast<double>(smp.getProperty("rootHz", 261.6255653));
            auto b64 = smp.getProperty("data", "").toString();
            if (b64.isNotEmpty()) {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding(b64)) {
                    const size_t count = mb.getSize() / sizeof(float);
                    extra.customSample.mono.resize(count);
                    std::memcpy(extra.customSample.mono.data(), mb.getData(), count * sizeof(float));
                }
            }
        }
    }

    auto wtList = meta.getChildWithName("Wavetables");
    if (wtList.isValid()) {
        for (int i = 0; i < wtList.getNumChildren(); ++i) {
            auto node = wtList.getChild(i);
            if (!node.hasType("Wavetable"))
                continue;
            EmbeddedWavetable wt;
            wt.slot = static_cast<int>(node.getProperty("slot", 0));
            wt.name = node.getProperty("name", "").toString();
            wt.frameCount = static_cast<int>(node.getProperty("frameCount", 0));
            wt.frameSize = static_cast<int>(node.getProperty("frameSize", 0));
            auto b64 = node.getProperty("data", "").toString();
            if (b64.isNotEmpty() && wt.frameCount > 0 && wt.frameSize > 0) {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding(b64)) {
                    const size_t count = mb.getSize() / sizeof(float);
                    wt.samples.resize(count);
                    std::memcpy(wt.samples.data(), mb.getData(), count * sizeof(float));
                }
            }
            extra.wavetables.push_back(std::move(wt));
        }
    }

    extra.schemaVersion = kCurrentStateSchemaVersion;
    return extra;
}

} // namespace solen
