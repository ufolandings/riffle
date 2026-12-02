#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "core/Sequencer.h"
#include "TestSignals.h"

namespace
{
constexpr double sr = 48000;

struct Rig
{
    std::shared_ptr<EngineSnapshot> snap = std::make_shared<EngineSnapshot>();
    PitchCache cache;
    Sequencer seq;
    double ppq = 0, bpm = 120;
    bool playing = true;

    explicit Rig (int numSlices = 16, int64_t sliceLen = 6000)
    {
        std::vector<int64_t> at;
        for (int i = 0; i < numSlices; ++i) at.push_back (i * sliceLen);
        snap->loop = std::make_shared<juce::AudioBuffer<float>> (test::clickTrain (numSlices * sliceLen, sr, at));
        snap->sr = sr;
        for (int i = 0; i < numSlices; ++i) snap->slices.push_back ({ i * sliceLen, (i + 1) * sliceLen });
        snap->pattern.setLength (16);
        for (int i = 0; i < 16; ++i) snap->pattern.at (i).pos = snap->slices[(size_t) (i % numSlices)].start;
        snap->div = StepDiv::Sixteenth;
        snap->pitchMode = PitchMode::Classic;
        snap->seqOn = true;
        snap->pitch = &cache;
        cache.setSource (snap->loop, sr);
        seq.prepare (sr, 1024);
        seq.setSeed (1);
    }

    juce::AudioBuffer<float> run (int total, int block, juce::MidiBuffer* midiAt0 = nullptr)
    {
        juce::AudioBuffer<float> all (2, total), out (2, block), a (2, block), b (2, block);
        all.clear();
        for (int s = 0; s < total; s += block)
        {
            const int n = juce::jmin (block, total - s);
            out.setSize (2, n, false, false, true); a.setSize (2, n, false, false, true); b.setSize (2, n, false, false, true);
            out.clear(); a.clear(); b.clear();
            juce::MidiBuffer midi;
            if (midiAt0 != nullptr && s == 0) midi = *midiAt0;
            seq.process ({ playing, ppq, bpm }, midi, snap, out, a, b);
            all.copyFrom (0, s, out, 0, 0, n); all.copyFrom (1, s, out, 1, 0, n);
            if (playing) ppq += n * bpm / 60.0 / sr;
        }
        return all;
    }
};
}

TEST_CASE("hits land exactly on the 1/16 grid whatever the block size")
{
    for (int block : { 64, 512, 441 })
    {
        Rig r;
        r.run (16 * 6000, block);
        auto log = r.seq.takeLog();
        REQUIRE (log.size() == 16);
        for (size_t i = 0; i < log.size(); ++i)
        {
            REQUIRE (std::abs (log[i].sampleTime - (int64_t) i * 6000) <= 1);
            REQUIRE (log[i].step == (int) i);
            REQUIRE (log[i].slice == (int) i);
        }
    }
}

TEST_CASE("stopped transport is silent")
{
    Rig r;
    r.playing = false;
    auto out = r.run (24000, 512);
    REQUIRE (out.getMagnitude (0, 0, 24000) == 0.0f);
    REQUIRE (r.seq.takeLog().empty());
}

TEST_CASE("jumping back to the loop start restarts at step 0 without losing or doubling hits")
{
    Rig r;
    r.run (6000 * 6, 500);          // steps 0..5 (ppq 0 .. 1.5)
    r.ppq = 3.0;
    r.run (500, 500);               // ppq 3.0 → step 12 fires
    r.ppq = 0.0;                    // loop brace jump
    r.run (6000 * 2, 500);          // steps 0 and 1 again
    auto log = r.seq.takeLog();
    REQUIRE (log.size() == 6 + 1 + 2);
    REQUIRE (log[6].step == 12);
    REQUIRE (log[7].step == 0);
    REQUIRE (log[7].sampleTime == 6000 * 6 + 500);
    REQUIRE (log[8].step == 1);
}

TEST_CASE("starting mid-step waits for the next step")
{
    Rig r;
    r.ppq = 0.1; // inside step 0 (0.0–0.25)
    r.run (6000, 500);
    auto log = r.seq.takeLog();
    REQUIRE (log.size() == 1);
    REQUIRE (log[0].step == 1);
}

TEST_CASE("long slices at a slow tempo are choked by the next hit")
{
    Rig r (4, 48000); // one-second slices
    r.bpm = 70;
    int maxActive = 0;
    juce::AudioBuffer<float> out (2, 256), a (2, 256), b (2, 256);
    for (int s = 0; s < 48000 * 3; s += 256)
    {
        out.clear(); a.clear(); b.clear();
        juce::MidiBuffer midi;
        r.seq.process ({ true, r.ppq, r.bpm }, midi, r.snap, out, a, b);
        r.ppq += 256 * r.bpm / 60.0 / sr;
        maxActive = juce::jmax (maxActive, r.seq.activeSequencerVoices());
    }
    REQUIRE (maxActive == 1);
    REQUIRE (r.seq.takeLog().size() > 10);
}

TEST_CASE("chance controls how many steps play")
{
    Rig r0;
    r0.snap->feel.chance = 0;
    r0.run (16 * 6000, 512);
    REQUIRE (r0.seq.takeLog().empty());
    Rig r1;
    r1.snap->feel.chance = 1;
    r1.run (16 * 6000, 512);
    REQUIRE (r1.seq.takeLog().size() == 16);
}

TEST_CASE("nudge moves hits by up to half a step")
{
    Rig r;
    r.snap->feel.nudge = 1;
    r.run (32 * 6000, 512);
    auto log = r.seq.takeLog();
    REQUIRE (log.size() >= 30);
    bool anyOff = false;
    for (auto& h : log)
    {
        const int64_t grid = (int64_t) h.k * 6000;
        REQUIRE (std::abs (h.sampleTime - grid) <= 3001);
        if (std::abs (h.sampleTime - grid) > 2) anyOff = true;
    }
    REQUIRE (anyOff);
}

TEST_CASE("tighten shortens the gate to a quarter step at full")
{
    Rig r;
    r.snap->feel.tighten = 1;
    r.run (6000, 512);
    auto log = r.seq.takeLog();
    REQUIRE (log.size() == 1);
    REQUIRE (log[0].gate == 1500);
    Rig r0;
    r0.run (6000, 512);
    REQUIRE (r0.seq.takeLog()[0].gate == 0);
}

TEST_CASE("random pitch spreads hits up and down within range")
{
    Rig r;
    r.snap->feel.randomPitch = 12;
    r.run (64 * 6000, 512);
    int lo = 0, hi = 0;
    for (auto& h : r.seq.takeLog())
    {
        REQUIRE (std::abs (h.extraPitch) <= 12);
        lo = juce::jmin (lo, h.extraPitch); hi = juce::jmax (hi, h.extraPitch);
    }
    REQUIRE (lo < 0);
    REQUIRE (hi > 0);
}

TEST_CASE("rests make no hit")
{
    Rig r;
    for (int i = 1; i < 16; i += 2) r.snap->pattern.clear (i);
    r.run (16 * 6000, 512);
    REQUIRE (r.seq.takeLog().size() == 8);
}

TEST_CASE("MIDI notes from C3 play slices")
{
    Rig r;
    r.playing = false;
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 127), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 64), 100);
    midi.addEvent (juce::MidiMessage::noteOn (1, 90, (juce::uint8) 127), 200); // beyond 16 slices: ignored
    midi.addEvent (juce::MidiMessage::noteOn (1, 40, (juce::uint8) 127), 300); // below C3: ignored
    r.run (512, 512, &midi);
    auto log = r.seq.takeLog();
    REQUIRE (log.size() == 2);
    REQUIRE (log[0].slice == 0);
    REQUIRE (log[0].step == -1);
    REQUIRE (log[1].slice == 2);
    REQUIRE (log[1].sampleTime == 100);
    REQUIRE (log[1].velocity == Catch::Approx (64.0f / 127.0f));
}

TEST_CASE("sequencer off leaves only MIDI")
{
    Rig r;
    r.snap->seqOn = false;
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 61, (juce::uint8) 100), 10);
    r.run (12000, 512, &midi);
    auto log = r.seq.takeLog();
    REQUIRE (log.size() == 1);
    REQUIRE (log[0].slice == 1);
}

TEST_CASE("output actually contains audio at hit times")
{
    Rig r;
    auto out = r.run (6000 * 4, 512);
    REQUIRE (out.getMagnitude (0, 6000, 200) > 0.2f);
    REQUIRE (out.getMagnitude (0, 5500, 400) < out.getMagnitude (0, 6000, 200));
}

TEST_CASE("an empty snapshot is silent and safe")
{
    Sequencer s;
    s.prepare (sr, 512);
    auto snap = std::make_shared<EngineSnapshot>();
    juce::AudioBuffer<float> out (2, 512), a (2, 512), b (2, 512);
    out.clear(); a.clear(); b.clear();
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 127), 0);
    s.process ({ true, 0.0, 120 }, midi, snap, out, a, b);
    s.process ({ true, 0.0, 120 }, midi, nullptr, out, a, b);
    REQUIRE (out.getMagnitude (0, 0, 512) == 0.0f);
}

TEST_CASE("requestNeededPitches renders every pitch the pattern can play")
{
    Rig r;
    r.snap->pitchMode = PitchMode::KeepLength;
    for (auto& st : r.snap->pattern.steps) st.edit.pitch = 3;
    r.snap->feel.randomPitch = 2;
    requestNeededPitches (*r.snap);
    r.cache.waitIdle();
    for (int semi = 1; semi <= 5; ++semi) REQUIRE (r.cache.get (semi) != nullptr);
    REQUIRE (r.cache.get (6) == nullptr);
    REQUIRE (r.cache.get (-1) == nullptr);
}

TEST_CASE("changing the step size mid-playback keeps playing", "[review]")
{
    Rig r;
    r.run (6000 * 40, 500);   // ten beats at 1/16
    r.seq.takeLog();
    r.snap->div = StepDiv::Eighth; // 12000 samples per step at 120 BPM
    r.run (12000 * 3, 500);
    auto log = r.seq.takeLog();
    REQUIRE (log.size() == 3);
    REQUIRE (log[0].sampleTime == 6000 * 40);
    REQUIRE (log[1].sampleTime == 6000 * 40 + 12000);
}

TEST_CASE("an Ableton loop brace wrapping inside a block plays the downbeat in full", "[review]")
{
    Rig r;
    // Brace = 1 beat (4 steps of 6000). Blocks of 7000 straddle the brace end.
    juce::AudioBuffer<float> out (2, 7000), a (2, 7000), b (2, 7000);
    double ppq = 0;
    int64_t elapsed = 0;
    std::vector<int> activeAfterWrap;
    for (int blk = 0; blk < 12; ++blk)
    {
        out.clear(); a.clear(); b.clear();
        juce::MidiBuffer midi;
        HostPosition h { true, ppq, 120 };
        h.looping = true; h.loopStart = 0.0; h.loopEnd = 1.0;
        r.seq.process (h, midi, r.snap, out, a, b);
        ppq += 7000 * 2.0 / 48000;
        if (ppq >= 1.0) ppq -= 1.0;
        elapsed += 7000;
    }
    auto log = r.seq.takeLog();
    // 84000 samples / 6000 = 14 steps, cycling 0,1,2,3.
    REQUIRE (log.size() == 14);
    for (size_t i = 0; i < log.size(); ++i)
    {
        REQUIRE (log[i].step == (int) (i % 4));
        REQUIRE (std::abs (log[i].sampleTime - (int64_t) i * 6000) <= 1);
    }
}
