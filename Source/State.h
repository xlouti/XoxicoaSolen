#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace solen {

inline constexpr int kCurrentStateSchemaVersion = 3;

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

struct SectionLocks {
    bool osc    = false;
    bool filter = false;
    bool env    = false;
    bool mod    = false;
    bool play   = false;
};

struct GeneratorControls {
    int type = 0;         // SoundType
    int mood = 0;         // SoundMood
    float brightness = 0.55f;
    float movement   = 0.45f;
    float complexity = 0.50f;
    float weirdness  = 0.25f;
};

// Forward-compatible embedded wavetable record (persisted inside DAW project state from Stage 1 onward).
struct EmbeddedWavetable {
    int slot = 0;
    juce::String name;
    int frameCount = 0;
    int frameSize = 0;
    std::vector<float> samples; // frameCount * frameSize
};

struct ExtraPluginState {
    int schemaVersion = kCurrentStateSchemaVersion;
    int loadedSchemaVersion = kCurrentStateSchemaVersion;
    uint64_t randomSeed = 0x501E4A11C0DE0001ULL;
    bool randomSeedLocked = true;
    std::vector<EmbeddedWavetable> wavetables;

    // Stage 3 additions (defaults keep v1/v2 states untouched)
    juce::String patchName = "Init Solen";
    int patchType = 0;
    int patchMood = 0;
    float patchScore = 0.0f;
    bool isGenerated = false;
    bool isFavorite = false;
    std::array<MacroDefinition, 4> macros = {
        MacroDefinition{ "Tone",   { MacroRoute{ MacroTarget::CutoffOct, 1.4f }, MacroRoute{ MacroTarget::WtPos, 0.25f }, {} } },
        MacroDefinition{ "Grit",   { MacroRoute{ MacroTarget::Drive, 0.45f },    MacroRoute{ MacroTarget::Reso, 0.18f },  {} } },
        MacroDefinition{ "Motion", { MacroRoute{ MacroTarget::LfoToWt, 0.35f },  MacroRoute{ MacroTarget::LfoToCut, 0.28f }, {} } },
        MacroDefinition{ "Width",  { MacroRoute{ MacroTarget::Detune, 10.0f },   MacroRoute{ MacroTarget::Width, 0.45f }, {} } }
    };
    GeneratorControls genControls;
    SectionLocks locks;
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
    meta.setProperty("genBrightness", extra.genControls.brightness, nullptr);
    meta.setProperty("genMovement", extra.genControls.movement, nullptr);
    meta.setProperty("genComplexity", extra.genControls.complexity, nullptr);
    meta.setProperty("genWeirdness", extra.genControls.weirdness, nullptr);

    meta.setProperty("lockOsc", extra.locks.osc, nullptr);
    meta.setProperty("lockFilter", extra.locks.filter, nullptr);
    meta.setProperty("lockEnv", extra.locks.env, nullptr);
    meta.setProperty("lockMod", extra.locks.mod, nullptr);
    meta.setProperty("lockPlay", extra.locks.play, nullptr);

    juce::ValueTree macroList("Macros");
    for (int i = 0; i < 4; ++i) {
        juce::ValueTree m("Macro");
        m.setProperty("idx", i, nullptr);
        m.setProperty("name", extra.macros[static_cast<size_t>(i)].name, nullptr);
        for (int r = 0; r < 3; ++r) {
            const auto& rt = extra.macros[static_cast<size_t>(i)].routes[static_cast<size_t>(r)];
            m.setProperty("t" + juce::String(r), static_cast<int>(rt.target), nullptr);
            m.setProperty("d" + juce::String(r), rt.depth, nullptr);
        }
        macroList.addChild(m, -1, nullptr);
    }
    meta.addChild(macroList, -1, nullptr);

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
        extra.genControls.brightness = static_cast<float>(meta.getProperty("genBrightness", 0.55f));
        extra.genControls.movement   = static_cast<float>(meta.getProperty("genMovement", 0.45f));
        extra.genControls.complexity = static_cast<float>(meta.getProperty("genComplexity", 0.50f));
        extra.genControls.weirdness  = static_cast<float>(meta.getProperty("genWeirdness", 0.25f));

        extra.locks.osc    = static_cast<bool>(meta.getProperty("lockOsc", false));
        extra.locks.filter = static_cast<bool>(meta.getProperty("lockFilter", false));
        extra.locks.env    = static_cast<bool>(meta.getProperty("lockEnv", false));
        extra.locks.mod    = static_cast<bool>(meta.getProperty("lockMod", false));
        extra.locks.play   = static_cast<bool>(meta.getProperty("lockPlay", false));

        auto macroList = meta.getChildWithName("Macros");
        if (macroList.isValid()) {
            for (int i = 0; i < macroList.getNumChildren(); ++i) {
                auto m = macroList.getChild(i);
                if (!m.hasType("Macro")) continue;
                const int idx = static_cast<int>(m.getProperty("idx", i));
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
        // v1/v2 saved state: disable macro routes so legacy recall is 100% unaltered.
        for (auto& m : extra.macros)
            m.routes = {};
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
