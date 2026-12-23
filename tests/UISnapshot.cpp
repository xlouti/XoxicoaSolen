#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_graphics/juce_graphics.h>
#include <iostream>

static bool renderTab(XoxicoaSolenEditor& ed, int tab, const juce::File& outFile)
{
    ed.setActiveTab(tab);
    ed.refreshDisplays();
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.0f);
    outFile.getParentDirectory().createDirectory();
    if (outFile.existsAsFile()) outFile.deleteFile();
    juce::FileOutputStream out(outFile);
    if (!out.openedOk()) {
        std::cerr << "Failed to open " << outFile.getFullPathName() << std::endl;
        return false;
    }
    juce::PNGImageFormat png;
    const bool ok = png.writeImageToStream(img, out);
    std::cout << (ok ? "Saved UI snapshot: " : "FAILED UI snapshot: ") << outFile.getFullPathName() << std::endl;
    return ok;
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outDir(argc > 1 ? argv[1] : "/workspace/plugin/solen-delivery/stage5");

    XoxicoaSolenProcessor proc;
    // Load a standout Rage Lead preset ("Glokk Fang Saw", index 36) with active FX & modulation
    proc.loadFactoryPreset(36);
    proc.addOrUpdateModRoute(solen::ModSource::Lfo1, solen::ModDest::FilterCutoff, 0.42f);
    proc.addOrUpdateModRoute(solen::ModSource::Env3, solen::ModDest::Osc1WtPos, 0.50f);
    proc.addOrUpdateModRoute(solen::ModSource::Velocity, solen::ModDest::Osc2Level, 0.30f);

    proc.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buf(2, 4096);
    buf.clear();
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
    proc.processBlock(buf, midi);

    std::unique_ptr<juce::AudioProcessorEditor> edPtr(proc.createEditor());
    auto* ed = dynamic_cast<XoxicoaSolenEditor*>(edPtr.get());
    if (!ed) return 1;
    ed->setSize(1060, 740);

    bool ok = true;
    ok &= renderTab(*ed, 0, outDir.getChildFile("Xoxicoa_Solen_v0.5.0_UI.png"));
    ok &= renderTab(*ed, 1, outDir.getChildFile("Xoxicoa_Solen_v0.5.0_Tab_WaveEdit.png"));
    ok &= renderTab(*ed, 2, outDir.getChildFile("Xoxicoa_Solen_v0.5.0_Tab_Mod.png"));
    ok &= renderTab(*ed, 3, outDir.getChildFile("Xoxicoa_Solen_v0.5.0_Tab_FX.png"));
    ok &= renderTab(*ed, 4, outDir.getChildFile("Xoxicoa_Solen_v0.5.0_Tab_Presets.png"));
    return ok ? 0 : 1;
}
