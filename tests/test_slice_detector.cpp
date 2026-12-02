#include <catch2/catch_test_macros.hpp>
#include "core/SliceDetector.h"
#include "TestSignals.h"

namespace
{
constexpr double sr = 44100;
void requireContiguous (const std::vector<Slice>& s, int64_t len)
{
    REQUIRE (! s.empty());
    REQUIRE (s.front().start == 0);
    REQUIRE (s.back().end == len);
    for (size_t i = 0; i < s.size(); ++i)
    {
        REQUIRE (s[i].length() >= (int64_t) (0.01 * sr));
        if (i > 0) REQUIRE (s[i].start == s[i - 1].end);
    }
}
std::vector<int64_t> eightClicks() { std::vector<int64_t> v; for (int i = 0; i < 8; ++i) v.push_back (i * 11025 + (i % 2 ? 700 : 0)); return v; }
}

TEST_CASE("transient mode finds each click")
{
    auto clicks = eightClicks();
    auto audio = test::clickTrain (88200, sr, clicks);
    auto s = detectSlices (audio, sr, { SliceMode::Transient, 0.5f, GridDiv::Sixteenth, 8, 1 });
    requireContiguous (s, 88200);
    REQUIRE (s.size() == 8);
    for (size_t i = 0; i < 8; ++i)
        REQUIRE (std::abs (s[i].start - clicks[i]) <= (int64_t) (0.005 * sr));
}

TEST_CASE("transient sensitivity changes how many slices are found")
{
    juce::Random r (7);
    std::vector<int64_t> at;
    for (int i = 0; i < 24; ++i) at.push_back (i * 7350);
    auto audio = test::clickTrain (176400, sr, at);
    for (int i = 0; i < 24; ++i) audio.applyGain (i * 7350, 2600, 0.05f + 0.95f * (float) (i % 4 == 0)); // quiet ghost notes
    auto lo = detectSlices (audio, sr, { SliceMode::Transient, 0.0f, GridDiv::Sixteenth, 8, 1 });
    auto hi = detectSlices (audio, sr, { SliceMode::Transient, 1.0f, GridDiv::Sixteenth, 8, 1 });
    requireContiguous (lo, 176400);
    requireContiguous (hi, 176400);
    REQUIRE (lo.size() < hi.size());
}

TEST_CASE("grid mode slices by note value")
{
    auto audio = test::sine (2, 88200, sr, 100);
    auto s = detectSlices (audio, sr, { SliceMode::Grid, 0.5f, GridDiv::Sixteenth, 8, 1 });
    requireContiguous (s, 88200);
    REQUIRE (s.size() == 16);
    REQUIRE (std::abs (s[5].start - 5 * 88200 / 16) <= 1);
}

TEST_CASE("grid mode coarsens to stay within 64 slices")
{
    auto audio = test::sine (2, 8 * 88200, sr, 100);
    auto s = detectSlices (audio, sr, { SliceMode::Grid, 0.5f, GridDiv::ThirtySecond, 8, 8 });
    requireContiguous (s, 8 * 88200);
    REQUIRE (s.size() == 64);
}

TEST_CASE("fixed mode makes N equal slices")
{
    auto audio = test::sine (2, 88200, sr, 100);
    auto s = detectSlices (audio, sr, { SliceMode::Fixed, 0.5f, GridDiv::Sixteenth, 8, 1 });
    requireContiguous (s, 88200);
    REQUIRE (s.size() == 8);
}

TEST_CASE("silence gives one slice")
{
    auto audio = test::silence (2, 44100);
    auto s = detectSlices (audio, sr, { SliceMode::Transient, 0.5f, GridDiv::Sixteenth, 8, 1 });
    REQUIRE (s.size() == 1);
    requireContiguous (s, 44100);
}

TEST_CASE("very short audio gives one slice")
{
    auto audio = test::clickTrain (2000, sr, { 0 });
    auto s = detectSlices (audio, sr, { SliceMode::Grid, 0.5f, GridDiv::ThirtySecond, 8, 1 });
    REQUIRE (s.size() >= 1);
    REQUIRE (s.front().start == 0);
    REQUIRE (s.back().end == 2000);
}

TEST_CASE("splitSlice splits at the midpoint or a chosen point")
{
    std::vector<Slice> s { { 0, 1000 }, { 1000, 3000 }, { 3000, 4000 } };
    auto m = splitSlice (s, 1, -1);
    REQUIRE (m.size() == 4);
    REQUIRE (m[1] == Slice { 1000, 2000 });
    REQUIRE (m[2] == Slice { 2000, 3000 });
    auto p = splitSlice (s, 1, 2500);
    REQUIRE (p[1].end == 2500);
    REQUIRE (splitSlice (s, 1, 999).size() == 3);  // outside the slice: unchanged
    REQUIRE (splitSlice (s, 7, -1).size() == 3);   // bad index: unchanged
}

TEST_CASE("splitSlice refuses beyond 64 slices")
{
    std::vector<Slice> s;
    for (int i = 0; i < kMaxSlices; ++i) s.push_back ({ i * 1000, (i + 1) * 1000 });
    REQUIRE (splitSlice (s, 3, -1).size() == (size_t) kMaxSlices);
}
