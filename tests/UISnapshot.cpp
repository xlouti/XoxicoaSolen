#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_graphics/juce_graphics.h>
#include <iostream>

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outFile(argc > 1 ? argv[1] : "/workspace/plugin/solen-delivery/stage2/Xoxicoa_Solen_v0.2.0_UI.png");

    XoxicoaSolenProcessor proc;
    auto setP = [&](const char* id, float plain) {
        if (auto* p = proc.getAPVTS().getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(plain));
    };
    // Showcase a rich Split-Fold + Rage Saw state in the screenshot so all 3 displays show real active curves
    setP(solen::ParamID::osc1Table, 2.0f);    // Rage Saw
    setP(solen::ParamID::osc1WtPos, 0.55f);   // 55%
    setP(solen::ParamID::osc1Unison, 5.0f);   // 5 voices
    setP(solen::ParamID::osc1Detune, 14.0f);  // 14 ct
    setP(solen::ParamID::fltType, 4.0f);      // Split-Fold
    setP(solen::ParamID::fltSplitMode, 0.0f); // Wavefold
    setP(solen::ParamID::fltCutoff, 920.0f);  // 920 Hz
    setP(solen::ParamID::fltReso, 0.38f);     // 38%
    setP(solen::ParamID::fltDrive, 0.55f);    // 55%
    setP(solen::ParamID::punchAmt, 12.0f);    // 12 st
    setP(solen::ParamID::masterGain, 3.0f);

    proc.prepareToPlay(48000.0, 512);

    juce::AudioBuffer<float> buf(2, 4096);
    buf.clear();
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 52, 0.9f), 0);
    proc.processBlock(buf, midi);

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(960, 660);
    if (auto* solenEd = dynamic_cast<XoxicoaSolenEditor*>(ed.get()))
        solenEd->refreshDisplays();

    // Render at 2x Retina scale (1920 x 1320)
    juce::Image img(juce::Image::ARGB, 960 * 2, 660 * 2, true);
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
