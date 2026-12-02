#include <catch2/catch_test_macros.hpp>
#include "core/PitchCache.h"
#include "TestSignals.h"

TEST_CASE("pitch cache serves semitone 0 from the source and renders others on request")
{
    auto src = std::make_shared<juce::AudioBuffer<float>> (test::sine (2, 22050, 44100, 300));
    PitchCache c;
    REQUIRE (c.get (0) == nullptr);
    c.setSource (src, 44100);
    REQUIRE (c.get (0) == src.get());
    REQUIRE (c.get (-5) == nullptr);
    c.request (-5);
    c.request (-5);
    c.request (99); // out of range: ignored
    c.waitIdle();
    REQUIRE (c.get (-5) != nullptr);
    REQUIRE (c.get (-5)->getNumSamples() == 22050);
    REQUIRE (c.get (99) == nullptr);
}

TEST_CASE("changing the source drops old pitched versions")
{
    auto a = std::make_shared<juce::AudioBuffer<float>> (test::sine (2, 22050, 44100, 300));
    auto b = std::make_shared<juce::AudioBuffer<float>> (test::sine (2, 11025, 44100, 300));
    PitchCache c;
    c.setSource (a, 44100);
    c.request (3);
    c.waitIdle();
    c.setSource (b, 44100);
    REQUIRE (c.get (3) == nullptr);
    c.request (3);
    c.waitIdle();
    REQUIRE (c.get (3)->getNumSamples() == 11025);
}
