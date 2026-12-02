#include "OfflineRenderer.h"
#include "Sequencer.h"
#include <juce_audio_formats/juce_audio_formats.h>

juce::AudioBuffer<float> renderPattern (const EngineSnapshot& snapIn, const FxParams& fx, double bpm, int passes,
                                        uint32_t seed, float outGainDb)
{
    if (snapIn.loop == nullptr || snapIn.slices.empty() || snapIn.pattern.length() == 0) return {};
    auto snap = std::make_shared<EngineSnapshot> (snapIn);
    snap->seqOn = true;
    if (snap->pitch != nullptr)
    {
        requestNeededPitches (*snap);
        snap->pitch->waitIdle();
    }
    const double sr = snap->sr;
    constexpr int block = 512;
    const double samplesPerPpq = 60.0 / bpm * sr;
    const double bodyPpq = (double) passes * snap->pattern.length() / (double) (int) snap->div;
    const int body = (int) std::llround (bodyPpq * samplesPerPpq);
    const int maxTail = (int) (4.0 * sr);
    const int silentNeeded = (int) (0.1 * sr);
    const float threshold = juce::Decibels::decibelsToGain (-80.0f);

    Sequencer seq;
    seq.prepare (sr, block);
    seq.setSeed (seed);
    FxBuses fxb;
    fxb.prepare (sr, block);
    const float gain = juce::Decibels::decibelsToGain (outGainDb);

    juce::AudioBuffer<float> all (2, body + maxTail), out (2, block), a (2, block), b (2, block);
    all.clear();
    int pos = 0, silentRun = 0;
    while (pos < body + maxTail)
    {
        const int n = juce::jmin (block, body + maxTail - pos);
        out.setSize (2, n, false, false, true); a.setSize (2, n, false, false, true); b.setSize (2, n, false, false, true);
        out.clear(); a.clear(); b.clear();
        const bool inBody = pos < body;
        // Stop the sequencer exactly at the end of the body.
        const int nThis = inBody ? juce::jmin (n, body - pos) : n;
        if (nThis < n) { out.setSize (2, nThis, false, false, true); a.setSize (2, nThis, false, false, true); b.setSize (2, nThis, false, false, true); }
        juce::MidiBuffer midi;
        seq.process ({ inBody, pos / samplesPerPpq, bpm }, midi, snap, out, a, b);
        fxb.process (a, b, out, fx, bpm);
        out.applyGain (gain);
        for (int c = 0; c < 2; ++c) all.copyFrom (c, pos, out, c, 0, nThis);
        pos += nThis;
        if (! inBody)
        {
            silentRun = out.getMagnitude (0, nThis) < threshold ? silentRun + nThis : 0;
            if (silentRun >= silentNeeded) break;
        }
    }
    all.setSize (2, pos, true);
    return all;
}

juce::File renderToWav (const EngineSnapshot& snap, const FxParams& fx, double bpm, int passes, uint32_t seed,
                        float outGainDb, const juce::String& loopName, const juce::File& dir)
{
    auto audio = renderPattern (snap, fx, bpm, passes, seed, outGainDb);
    if (audio.getNumSamples() == 0 || ! dir.createDirectory()) return {};
    auto base = juce::File::createLegalFileName ("Riffle " + (loopName.isEmpty() ? juce::String ("loop") : loopName)
                                                 + " " + juce::String (juce::roundToInt (bpm)) + "bpm");
    // Never overwrite: clips already in the DAW may point at earlier exports.
    auto f = dir.getNonexistentChildFile (base, ".wav", false);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (f.createOutputStream().release(), snap.sr, 2, 24, {}, 0));
    if (w == nullptr || ! w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples())) return {};
    return f;
}
