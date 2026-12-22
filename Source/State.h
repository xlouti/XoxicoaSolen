#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace solen {

inline constexpr int kCurrentStateSchemaVersion = 2;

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
};

inline juce::ValueTree serializeExtraState(const ExtraPluginState& extra)
{
    juce::ValueTree meta("SolenMeta");
    meta.setProperty("schemaVersion", kCurrentStateSchemaVersion, nullptr);
    meta.setProperty("randomSeed", static_cast<juce::int64>(extra.randomSeed), nullptr);
    meta.setProperty("randomSeedLocked", extra.randomSeedLocked, nullptr);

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
        return extra;
    }

    const int ver = static_cast<int>(meta.getProperty("schemaVersion", 1));
    extra.loadedSchemaVersion = ver;
    extra.randomSeed = static_cast<uint64_t>(static_cast<juce::int64>(
        meta.getProperty("randomSeed", static_cast<juce::int64>(extra.randomSeed))));
    extra.randomSeedLocked = static_cast<bool>(meta.getProperty("randomSeedLocked", true));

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
