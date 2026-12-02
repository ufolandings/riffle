#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "core/LoopAnalysis.h"
#include "TestSignals.h"

TEST_CASE("detectBars picks the bar count whose tempo fits")
{
    REQUIRE (detectBars (88200, 44100, 120) == 1);
    REQUIRE (detectBars (176400, 44100, 120) == 2);
    REQUIRE (detectBars (352800, 44100, 120) == 4);
    REQUIRE (detectBars ((int64_t) (2.759 * 44100), 44100, 174) == 2);
    REQUIRE (detectBars (705600, 44100, 120) == 8);
}

TEST_CASE("loadAudio makes mono stereo and resamples to the target rate")
{
    auto mono = test::sine (1, 96000, 96000, 440);
    auto wav = test::toWav (mono, 96000);
    juce::MemoryInputStream in (wav, false);
    juce::String err;
    auto loop = loadAudio (in, 48000, err);
    REQUIRE (loop.has_value());
    REQUIRE (loop->audio.getNumChannels() == 2);
    REQUIRE (std::abs (loop->audio.getNumSamples() - 48000) <= 1);
    REQUIRE (loop->sampleRate == 48000);
    REQUIRE (loop->audio.getMagnitude (1, 1000, 1000) == Catch::Approx (0.5).margin (0.02));
}

TEST_CASE("loadAudio keeps the rate when it already matches")
{
    auto s = test::sine (2, 44100, 44100, 220);
    auto flac = test::toFlac (s, 44100);
    juce::MemoryInputStream in (flac, false);
    juce::String err;
    auto loop = loadAudio (in, 44100, err);
    REQUIRE (loop.has_value());
    REQUIRE (loop->audio.getNumSamples() == 44100);
    REQUIRE (std::abs (loop->audio.getSample (0, 100) - s.getSample (0, 100)) < 1e-4f);
}

TEST_CASE("loadAudio rejects files longer than 60 seconds")
{
    auto s = test::silence (1, 61 * 8000);
    auto wav = test::toWav (s, 8000, 16);
    juce::MemoryInputStream in (wav, false);
    juce::String err;
    REQUIRE_FALSE (loadAudio (in, 8000, err).has_value());
    REQUIRE (err.contains ("60 seconds"));
}

TEST_CASE("loadAudio reports unreadable data")
{
    juce::MemoryBlock junk ("not audio at all", 16);
    juce::MemoryInputStream in (junk, false);
    juce::String err;
    REQUIRE_FALSE (loadAudio (in, 44100, err).has_value());
    REQUIRE (err.isNotEmpty());
}
