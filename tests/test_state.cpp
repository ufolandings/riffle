#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "core/State.h"
#include "TestSignals.h"

namespace
{
RiffleState sample()
{
    RiffleState s;
    s.loop = std::make_shared<juce::AudioBuffer<float>> (test::sine (2, 22050, 44100, 330, 0.7f));
    s.loopRate = 44100;
    s.loopName = "amen break";
    s.slice = { SliceMode::Grid, 0.3f, GridDiv::Eighth, 8, 2 };
    s.barsAuto = false;
    s.slices = { { 0, 1000 }, { 1000, 22050 } };
    s.pattern.setLength (32);
    s.pattern.at (3).pos = 1000; s.pattern.at (3).locked = true;
    s.pattern.at (3).edit = { 5, 3, 0.1f, 0.2f, true, 0.7f, 0.4f, 0.6f };
    s.div = StepDiv::ThirtySecond;
    s.pitchMode = PitchMode::Classic;
    s.seqOn = false;
    s.params = juce::ValueTree ("PARAMS");
    s.params.setProperty ("chance", 0.42, nullptr);
    return s;
}
}

TEST_CASE("state round-trips everything including the audio")
{
    auto s = sample();
    auto mb = writeState (s);
    juce::String err;
    auto r = readState (mb.getData(), mb.getSize(), err);
    REQUIRE (r.has_value());
    REQUIRE (r->loop != nullptr);
    REQUIRE (r->loop->getNumSamples() == 22050);
    float maxDiff = 0;
    for (int c = 0; c < 2; ++c) for (int i = 0; i < 22050; ++i) maxDiff = juce::jmax (maxDiff, std::abs (r->loop->getSample (c, i) - s.loop->getSample (c, i)));
    REQUIRE (maxDiff < 1e-4f);
    REQUIRE (r->loopRate == 44100);
    REQUIRE (r->loopName == "amen break");
    REQUIRE (r->slice == s.slice);
    REQUIRE_FALSE (r->barsAuto);
    REQUIRE (r->slices == s.slices);
    REQUIRE (r->pattern.steps == s.pattern.steps);
    REQUIRE (r->div == StepDiv::ThirtySecond);
    REQUIRE (r->pitchMode == PitchMode::Classic);
    REQUIRE_FALSE (r->seqOn);
    REQUIRE ((double) r->params.getProperty ("chance") == Catch::Approx (0.42));
}

TEST_CASE("empty state round-trips")
{
    RiffleState s;
    auto mb = writeState (s);
    juce::String err;
    auto r = readState (mb.getData(), mb.getSize(), err);
    REQUIRE (r.has_value());
    REQUIRE (r->loop == nullptr);
    REQUIRE (r->pattern.length() == 16);
}

TEST_CASE("corrupt or truncated state is rejected without crashing")
{
    auto mb = writeState (sample());
    juce::String err;
    REQUIRE_FALSE (readState (mb.getData(), mb.getSize() / 2, err).has_value());
    REQUIRE (err.isNotEmpty());
    REQUIRE_FALSE (readState ("garbage", 7, err).has_value());
    REQUIRE_FALSE (readState (nullptr, 0, err).has_value());
}

TEST_CASE("state from a newer version is refused politely")
{
    auto s = sample();
    auto mb = writeState (s, 99);
    juce::String err;
    REQUIRE_FALSE (readState (mb.getData(), mb.getSize(), err).has_value());
    REQUIRE (err.contains ("newer"));
}

TEST_CASE("riffle files round-trip")
{
    auto f = juce::File::createTempFile (".riffle");
    REQUIRE (saveRiffleFile (sample(), f));
    juce::String err;
    auto r = loadRiffleFile (f, err);
    REQUIRE (r.has_value());
    REQUIRE (r->loopName == "amen break");
    f.deleteFile();
    REQUIRE_FALSE (loadRiffleFile (f, err).has_value());
}

TEST_CASE("out-of-range values are clamped on load")
{
    auto s = sample();
    s.pattern.at (0).edit.ratchet = 40;
    s.slices.push_back ({ 22050, 99999 });
    auto mb = writeState (s);
    juce::String err;
    auto r = readState (mb.getData(), mb.getSize(), err);
    REQUIRE (r.has_value());
    REQUIRE (r->pattern.at (0).edit.ratchet == 4);
    for (auto& sl : r->slices) REQUIRE (sl.end <= 22050);
}

TEST_CASE("state with over-long audio is refused", "[review]")
{
    RiffleState s;
    s.loop = std::make_shared<juce::AudioBuffer<float>> (test::silence (2, 61 * 8000));
    s.loopRate = 8000;
    auto mb = writeState (s);
    juce::String err;
    REQUIRE_FALSE (readState (mb.getData(), mb.getSize(), err).has_value());
}
