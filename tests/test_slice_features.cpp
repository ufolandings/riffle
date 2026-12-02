#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "core/SliceFeatures.h"
#include "TestSignals.h"

TEST_CASE("low and high slices separate on the map")
{
    const double sr = 44100;
    auto low = test::sine (2, 22050, sr, 60, 0.8f);
    auto high = test::sine (2, 22050, sr, 5000, 0.2f);
    juce::AudioBuffer<float> both (2, 44100);
    both.copyFrom (0, 0, low, 0, 0, 22050); both.copyFrom (1, 0, low, 1, 0, 22050);
    both.copyFrom (0, 22050, high, 0, 0, 22050); both.copyFrom (1, 22050, high, 1, 0, 22050);
    auto f = analyseSlices (both, sr, { { 0, 22050 }, { 22050, 44100 } });
    REQUIRE (f.size() == 2);
    REQUIRE (f[0].lowRatio > f[1].lowRatio);
    REQUIRE (f[0].centroidHz < f[1].centroidHz);
    REQUIRE (f[1].centroidHz == Catch::Approx (5000).epsilon (0.15));
    REQUIRE (f[0].mapX == Catch::Approx (0.0f));
    REQUIRE (f[1].mapX == Catch::Approx (1.0f));
    REQUIRE (f[0].mapY == Catch::Approx (1.0f));
    REQUIRE (f[0].mapSize == Catch::Approx (1.0f));
    REQUIRE (f[1].mapSize == Catch::Approx (0.0f));
    REQUIRE (f[0].lengthSec == Catch::Approx (0.5));
    REQUIRE (f[0].rms > f[1].rms);
}

TEST_CASE("a single slice sits in the middle of the map")
{
    auto a = test::sine (2, 4410, 44100, 440);
    auto f = analyseSlices (a, 44100, { { 0, 4410 } });
    REQUIRE (f[0].mapX == 0.5f);
    REQUIRE (f[0].mapY == 0.5f);
    REQUIRE (f[0].mapSize == 0.5f);
}

TEST_CASE("silent slices don't produce NaNs")
{
    auto a = test::silence (2, 8820);
    auto f = analyseSlices (a, 44100, { { 0, 4410 }, { 4410, 8820 } });
    for (auto& x : f) { REQUIRE (std::isfinite (x.mapX)); REQUIRE (std::isfinite (x.mapY)); REQUIRE (std::isfinite (x.centroidHz)); }
}

TEST_CASE("map positions spread out even when one slice is an outlier")
{
    const double sr = 44100;
    juce::AudioBuffer<float> a (2, 4 * 11025);
    a.clear();
    auto put = [&] (int slot, double hz, float amp) {
        auto s = test::sine (2, 11025, sr, hz, amp);
        for (int c = 0; c < 2; ++c) a.copyFrom (c, slot * 11025, s, c, 0, 11025);
    };
    put (0, 50, 0.9f);    // huge bass outlier
    put (1, 3000, 0.3f);
    put (2, 4000, 0.3f);
    put (3, 5000, 0.3f);
    std::vector<Slice> sl;
    for (int i = 0; i < 4; ++i) sl.push_back ({ i * 11025, (i + 1) * 11025 });
    auto f = analyseSlices (a, sr, sl);
    REQUIRE (f[1].mapX < f[2].mapX);
    REQUIRE (f[2].mapX < f[3].mapX);
    REQUIRE (f[3].mapX - f[1].mapX > 0.5f);   // the three highs aren't squashed together
}
