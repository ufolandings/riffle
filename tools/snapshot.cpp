// Renders the editor with a demo loop to a PNG, for checking the UI without a DAW.
#include "plugin/PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File out (argc > 1 ? juce::String (argv[1]) : juce::String ("riffle.png"));
    const double sr = 48000;
    RiffleProcessor proc;
    proc.prepareToPlay (sr, 512);

    // Demo loop: kick/snare/hat-ish pattern over 2 bars at 120 BPM.
    const int len = (int) (4.0 * sr);
    juce::AudioBuffer<float> a (2, len);
    a.clear();
    juce::Random rnd (5);
    for (int step = 0; step < 32; ++step)
    {
        const int at = step * len / 32;
        const bool kick = step % 8 == 0 || step % 8 == 3, snare = step % 8 == 4;
        if (! kick && ! snare && rnd.nextFloat() < 0.3f) continue;
        for (int i = 0; i < (int) (0.12 * sr) && at + i < len; ++i)
        {
            const float t = (float) i / (float) sr;
            float v = kick ? std::sin (2 * 3.14159f * (50 + 120 * std::exp (-t * 30)) * t) * std::exp (-t * 12)
                    : snare ? (rnd.nextFloat() * 2 - 1) * std::exp (-t * 25) * 0.7f
                            : (rnd.nextFloat() * 2 - 1) * std::exp (-t * 80) * 0.35f;
            for (int c = 0; c < 2; ++c) a.addSample (c, at + i, v * 0.8f);
        }
    }
    proc.engine.loadLoop (a, sr, "demo break");
    proc.engine.editPattern ([] (Pattern& p, const std::vector<Slice>&) { p.at (0).locked = true; p.at (8).locked = true; p.at (6).edit.ratchet = 3; });

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (argc > 3 ? juce::String (argv[2]).getIntValue() : 1100, argc > 3 ? juce::String (argv[3]).getIntValue() : 700);
    // Let change messages settle.
    for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat png;
    const bool ok = os.openedOk() && png.writeImageToStream (img, os);
    ed.reset();
    std::printf ("%s %s\n", ok ? "wrote" : "FAILED", out.getFullPathName().toRawUTF8());
    return ok ? 0 : 1;
}
