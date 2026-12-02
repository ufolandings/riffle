#include <catch2/catch_test_macros.hpp>
#include "core/Engine.h"
#include "TestSignals.h"
#include <thread>

namespace
{
std::shared_ptr<juce::AudioBuffer<float>> clicks16 (double sr, int64_t stepLen)
{
    std::vector<int64_t> at;
    for (int i = 0; i < 16; ++i) at.push_back (i * stepLen);
    return std::make_shared<juce::AudioBuffer<float>> (test::clickTrain (16 * stepLen, sr, at));
}

void runHost (Engine& e, double sr, int total, int block, double bpm = 120)
{
    juce::AudioBuffer<float> out (2, block);
    double ppq = 0;
    FxParams fx; fx.returnA = 0; fx.returnB = 0;
    for (int s = 0; s < total; s += block)
    {
        out.clear();
        juce::MidiBuffer midi;
        e.process ({ true, ppq, bpm }, midi, out, fx, 0.0f);
        ppq += block * bpm / 60.0 / sr;
    }
}

void fillInOrder (Engine& e)
{
    e.editPattern ([&] (Pattern& p, const std::vector<Slice>& slices) {
        for (int i = 0; i < p.length(); ++i) p.at (i).pos = slices[(size_t) (i % (int) slices.size())].start;
    });
}
}

TEST_CASE("engine follows a sample-rate change", "[engine]")
{
    Engine e;
    e.prepare (44100, 512);
    REQUIRE (e.loadLoop (*clicks16 (44100, 5512), 44100, "clicks").isEmpty());
    e.setSliceSettings ({ SliceMode::Fixed, 0.5f, GridDiv::Sixteenth, 16, 1 }, false);
    fillInOrder (e);
    e.prepare (96000, 128);
    auto snap = e.snapshot();
    REQUIRE (std::abs (snap->loop->getNumSamples() - (int) std::llround (16 * 5512 * 96000.0 / 44100.0)) <= 2);
    REQUIRE (snap->slices.size() == 16);
    REQUIRE (std::abs (snap->slices[1].start - (int64_t) std::llround (5512 * 96000.0 / 44100.0)) <= 2);
    e.takeHitLog();
    runHost (e, 96000, 4 * 12000, 128);
    auto log = e.takeHitLog();
    REQUIRE (log.size() == 4);
    for (size_t i = 0; i < 4; ++i) REQUIRE (std::abs (log[i].sampleTime - (int64_t) i * 12000) <= 1);
    REQUIRE (log[1].slice == 1);
}

TEST_CASE("engine state round-trips across sample rates", "[engine]")
{
    Engine a;
    a.prepare (48000, 512);
    REQUIRE (a.loadLoop (*clicks16 (44100, 5512), 44100, "clicks").isEmpty());
    a.setSliceSettings ({ SliceMode::Fixed, 0.5f, GridDiv::Sixteenth, 8, 1 }, false);
    a.shuffle();
    a.editPattern ([] (Pattern& p, const std::vector<Slice>&) { p.at (2).locked = true; p.at (2).edit.ratchet = 2; });
    auto mb = writeState (a.getState());
    juce::String err;
    auto st = readState (mb.getData(), mb.getSize(), err);
    REQUIRE (st.has_value());
    Engine b;
    b.prepare (96000, 512);
    b.setState (*st);
    auto sa = a.snapshot(), sb = b.snapshot();
    REQUIRE (sb->slices.size() == sa->slices.size());
    REQUIRE (sb->pattern.at (2).locked);
    REQUIRE (sb->pattern.at (2).edit.ratchet == 2);
    for (int i = 0; i < 16; ++i)
        REQUIRE (Pattern::sliceIndexFor (sb->pattern.at (i).pos, sb->slices) == Pattern::sliceIndexFor (sa->pattern.at (i).pos, sa->slices));
    REQUIRE (b.loopName() == "clicks");
}

TEST_CASE("a new loop resets the pattern with a fresh shuffle", "[engine]")
{
    Engine e;
    e.prepare (44100, 512);
    e.loadLoop (*clicks16 (44100, 5512), 44100, "a");
    e.editPattern ([] (Pattern& p, const std::vector<Slice>&) { p.at (3).locked = true; });
    e.loadLoop (*clicks16 (44100, 4000), 44100, "b");
    auto s = e.snapshot();
    REQUIRE_FALSE (s->pattern.at (3).locked);
    REQUIRE (s->pattern.at (0).pos == 0);
    REQUIRE (e.features().size() == s->slices.size());
}

TEST_CASE("audition plays a slice even when stopped", "[engine]")
{
    Engine e;
    e.prepare (44100, 512);
    e.loadLoop (*clicks16 (44100, 5512), 44100, "a");
    e.setSliceSettings ({ SliceMode::Fixed, 0.5f, GridDiv::Sixteenth, 16, 1 }, false);
    e.audition (2);
    juce::AudioBuffer<float> out (2, 512);
    out.clear();
    juce::MidiBuffer midi;
    e.process ({ false, 0, 120 }, midi, out, FxParams {}, 0.0f);
    auto log = e.takeHitLog();
    REQUIRE (log.size() == 1);
    REQUIRE (log[0].slice == 2);
    REQUIRE (out.getMagnitude (0, 512) > 0.1f);
}

TEST_CASE("blocks larger than prepared are handled", "[engine]")
{
    Engine e;
    e.prepare (44100, 64);
    e.loadLoop (*clicks16 (44100, 5512), 44100, "a");
    juce::AudioBuffer<float> out (2, 4096);
    out.clear();
    juce::MidiBuffer midi;
    e.process ({ true, 0, 120 }, midi, out, FxParams {}, 0.0f);
    REQUIRE (out.getMagnitude (0, 4096) > 0.0f);
}

TEST_CASE("bad audio is rejected and leaves the engine usable", "[engine]")
{
    Engine e;
    e.prepare (44100, 512);
    juce::AudioBuffer<float> tooLong (2, 61 * 8000);
    tooLong.clear();
    REQUIRE (e.loadLoop (tooLong, 8000, "x").contains ("60 seconds"));
    REQUIRE (e.snapshot()->loop == nullptr);
    juce::AudioBuffer<float> out (2, 512);
    juce::MidiBuffer midi;
    e.process ({ true, 0, 120 }, midi, out, FxParams {}, 0.0f);
}

TEST_CASE("editing while the audio thread runs is safe", "[engine][threads]")
{
    Engine e;
    e.prepare (44100, 256);
    e.loadLoop (*clicks16 (44100, 2000), 44100, "a");
    std::atomic<bool> stop { false };
    std::thread audio ([&] {
        juce::AudioBuffer<float> out (2, 256);
        double ppq = 0;
        while (! stop)
        {
            out.clear();
            juce::MidiBuffer midi;
            e.process ({ true, ppq, 120 }, midi, out, FxParams {}, 0.0f);
            ppq += 256 * 2.0 / 44100;
        }
    });
    for (int i = 0; i < 1000; ++i)
    {
        if (i % 3 == 0) e.shuffle();
        e.editPattern ([i] (Pattern& p, const std::vector<Slice>&) { p.toggleLock (i % p.length()); });
        if (i % 100 == 0) e.setSliceSettings ({ SliceMode::Fixed, 0.5f, GridDiv::Sixteenth, 4 + (i / 100) % 4 * 4, 1 }, false);
        e.collectGarbage();
    }
    stop = true;
    audio.join();
    SUCCEED();
}

TEST_CASE("lowering the sample rate keeps steps on their slices", "[engine][review]")
{
    Engine e;
    e.prepare (96000, 512);
    REQUIRE (e.loadLoop (*clicks16 (96000, 12000), 96000, "clicks").isEmpty());
    e.setSliceSettings ({ SliceMode::Fixed, 0.5f, GridDiv::Sixteenth, 16, 1 }, false);
    fillInOrder (e);
    e.prepare (44100, 512);
    auto s = e.snapshot();
    for (int i = 0; i < 16; ++i) REQUIRE (Pattern::sliceIndexFor (s->pattern.at (i).pos, s->slices) == i);
}

TEST_CASE("export uses the feel settings", "[engine][review]")
{
    Engine e;
    e.prepare (48000, 512);
    e.loadLoop (*clicks16 (48000, 6000), 48000, "clicks");
    Feel silent; silent.chance = 0;
    FxParams fx; fx.returnA = 0; fx.returnB = 0;
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riffle-export-test");
    dir.deleteRecursively();
    auto f = e.renderForExport (fx, silent, 1, 0.0f, dir);
    REQUIRE (f.existsAsFile());
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (f.createInputStream().release(), true));
    juce::AudioBuffer<float> buf (2, (int) rd->lengthInSamples);
    rd->read (&buf, 0, buf.getNumSamples(), 0, true, true);
    REQUIRE (buf.getMagnitude (0, buf.getNumSamples()) < 1e-4f);
    dir.deleteRecursively();
}

TEST_CASE("each export gets its own file", "[engine][review]")
{
    Engine e;
    e.prepare (48000, 512);
    e.loadLoop (*clicks16 (48000, 6000), 48000, "clicks");
    FxParams fx; fx.returnA = 0; fx.returnB = 0;
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("riffle-export-test2");
    dir.deleteRecursively();
    auto a = e.renderForExport (fx, Feel {}, 1, 0.0f, dir);
    auto b = e.renderForExport (fx, Feel {}, 1, 0.0f, dir);
    REQUIRE (a.existsAsFile());
    REQUIRE (b.existsAsFile());
    REQUIRE (a != b);
    dir.deleteRecursively();
}

TEST_CASE("a note in a later chunk of a big block lands at the right sample", "[engine][review]")
{
    Engine e;
    e.prepare (44100, 64);
    e.loadLoop (*clicks16 (44100, 5512), 44100, "a");
    e.setSliceSettings ({ SliceMode::Fixed, 0.5f, GridDiv::Sixteenth, 16, 1 }, false);
    e.takeHitLog();
    juce::AudioBuffer<float> out (2, 256);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 61, (juce::uint8) 100), 150);
    e.process ({ false, 0, 120 }, midi, out, FxParams {}, 0.0f);
    auto log = e.takeHitLog();
    REQUIRE (log.size() == 1);
    REQUIRE (log[0].sampleTime == 150);
}
