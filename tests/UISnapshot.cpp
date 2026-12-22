#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_graphics/juce_graphics.h>
#include <iostream>

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outFile(argc > 1 ? argv[1] : "/workspace/plugin/solen-delivery/stage3/Xoxicoa_Solen_v0.3.0_UI.png");

    XoxicoaSolenProcessor proc;
    solen::GeneratorControls ctrl;
    ctrl.type = static_cast<int>(solen::SoundType::Lead);
    ctrl.mood = static_cast<int>(solen::SoundMood::Rage);
    ctrl.brightness = 0.72f;
    ctrl.movement = 0.58f;
    ctrl.complexity = 0.65f;
    ctrl.weirdness = 0.28f;
    proc.setGeneratorControls(ctrl);
    proc.runSyncAction(XoxicoaSolenProcessor::GenAction::Generate, 0x501E3001CAFEBABEULL);

    proc.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> buf(2, 4096);
    buf.clear();
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
    proc.processBlock(buf, midi);

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(1040, 720);
    if (auto* solenEd = dynamic_cast<XoxicoaSolenEditor*>(ed.get()))
        solenEd->refreshDisplays();

    // Render at 2x Retina scale (2080 x 1440)
    juce::Image img(juce::Image::ARGB, 1040 * 2, 720 * 2, true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(2.0f));
        ed->paintEntireComponent(g, false);
    }

    outFile.getParentDirectory().createDirectory();
    outFile.deleteFile();
    juce::FileOutputStream out(outFile);
    juce::PNGImageFormat png;
    const bool ok = png.writeImageToStream(img, out);
    std::cout << (ok ? "Saved UI snapshot: " : "FAILED UI snapshot: ") << outFile.getFullPathName() << std::endl;
    return ok ? 0 : 1;
}
