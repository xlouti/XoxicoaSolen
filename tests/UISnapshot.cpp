#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_graphics/juce_graphics.h>
#include <iostream>

static bool renderTab(XoxicoaSolenEditor& ed, int tabIdx, const juce::File& outFile)
{
    ed.setActiveTab(tabIdx);
    ed.refreshDisplays();
    juce::Image img(juce::Image::ARGB, ed.getWidth() * 2, ed.getHeight() * 2, true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(2.0f));
        ed.paintEntireComponent(g, false);
    }
    outFile.getParentDirectory().createDirectory();
    outFile.deleteFile();
    juce::FileOutputStream out(outFile);
    juce::PNGImageFormat png;
    const bool ok = png.writeImageToStream(img, out);
    std::cout << (ok ? "Saved UI snapshot: " : "FAILED UI snapshot: ") << outFile.getFullPathName() << std::endl;
    return ok;
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outDir(argc > 1 ? argv[1] : "/workspace/plugin/solen-delivery/stage4");

    XoxicoaSolenProcessor proc;
    solen::GeneratorControls ctrl;
    ctrl.type = static_cast<int>(solen::SoundType::Lead);
    ctrl.mood = static_cast<int>(solen::SoundMood::Rage);
    ctrl.brightness = 0.72f;
    ctrl.movement = 0.58f;
    ctrl.complexity = 0.65f;
    ctrl.weirdness = 0.28f;
    proc.setGeneratorControls(ctrl);
    proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x501E4001CAFEBABEULL);

    // Add a couple of modulation routes so MOD tab and knob indicators show live state
    proc.addOrUpdateModRoute(solen::ModSource::Lfo1, solen::ModDest::FilterCutoff, 0.42f);
    proc.addOrUpdateModRoute(solen::ModSource::Env3, solen::ModDest::Osc1WtPos, 0.55f);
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
    ed->setSize(1040, 730);

    bool ok = true;
    ok &= renderTab(*ed, 0, outDir.getChildFile("Xoxicoa_Solen_v0.4.0_UI.png"));
    ok &= renderTab(*ed, 1, outDir.getChildFile("Xoxicoa_Solen_v0.4.0_Tab_WaveEdit.png"));
    ok &= renderTab(*ed, 2, outDir.getChildFile("Xoxicoa_Solen_v0.4.0_Tab_Mod.png"));
    ok &= renderTab(*ed, 3, outDir.getChildFile("Xoxicoa_Solen_v0.4.0_Tab_FX.png"));
    return ok ? 0 : 1;
}
