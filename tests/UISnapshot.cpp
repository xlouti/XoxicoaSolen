#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_graphics/juce_graphics.h>
#include <iostream>

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outFile(argc > 1 ? argv[1] : "/workspace/plugin/solen-delivery/stage1/Xoxicoa_Solen_v0.1.0_UI.png");

    XoxicoaSolenProcessor proc;
    proc.prepareToPlay(48000.0, 512);

    // Play a short note so the live oscilloscope renders a real waveform in the screenshot
    juce::AudioBuffer<float> buf(2, 2048);
    buf.clear();
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.9f), 0);
    proc.processBlock(buf, midi);

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(880, 540);
    // Pump one scope update via timer or direct paint after copying latest samples
    if (auto* scope = dynamic_cast<LiveScopeComponent*>(ed->getChildComponent(0))) {
        scope->refreshFromScope();
    }

    // Render at 2x Retina scale (1760 x 1080)
    juce::Image img(juce::Image::ARGB, 880 * 2, 540 * 2, true);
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
