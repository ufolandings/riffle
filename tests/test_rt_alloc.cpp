// Counts heap allocations on the calling thread so tests can prove the audio path doesn't allocate.
#include <catch2/catch_test_macros.hpp>
#include "core/Engine.h"
#include "TestSignals.h"
#include <atomic>
#include <cstdlib>
#include <new>

namespace rtcount { thread_local bool counting = false; thread_local long count = 0; }

void* operator new (std::size_t n)
{
    if (rtcount::counting) ++rtcount::count;
    if (void* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

TEST_CASE("the audio path doesn't allocate, even with MIDI and auditions", "[engine][review]")
{
    Engine e;
    e.prepare (48000, 128);
    std::vector<int64_t> at;
    for (int i = 0; i < 16; ++i) at.push_back (i * 6000);
    auto loop = test::clickTrain (96000, 48000, at);
    e.loadLoop (loop, 48000, "a");
    juce::AudioBuffer<float> out (2, 512);
    juce::MidiBuffer midi;
    midi.ensureSize (1024);
    FxParams fx;
    double ppq = 0;
    // Warm up (first block may lazily initialise statics).
    juce::MidiBuffer empty;
    e.process ({ true, ppq, 120 }, empty, out, fx, 0.0f);
    long total = 0;
    for (int blk = 0; blk < 50; ++blk)
    {
        midi.clear();
        midi.addEvent (juce::MidiMessage::noteOn (1, 60 + blk % 8, (juce::uint8) 100), (blk * 37) % 512);
        if (blk % 5 == 0) e.audition (blk % 16);
        ppq += 512 * 2.0 / 48000;
        rtcount::count = 0;
        rtcount::counting = true;
        e.process ({ true, ppq, 120 }, midi, out, fx, 0.0f);
        rtcount::counting = false;
        total += rtcount::count;
    }
    REQUIRE (total == 0);
}
