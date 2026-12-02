#include <catch2/catch_test_macros.hpp>
#include "core/Shuffler.h"

namespace
{
struct Fixture
{
    std::vector<Slice> slices;
    std::vector<SliceFeatures> features;
    Fixture()
    {
        for (int i = 0; i < 12; ++i)
        {
            slices.push_back ({ i * 1000, (i + 1) * 1000 });
            SliceFeatures f;
            const bool kick = (i % 3 == 0);
            f.rms = kick ? 0.8f : 0.2f;
            f.lowRatio = kick ? 0.9f : 0.05f;
            f.centroidHz = kick ? 200.0f : 6000.0f;
            f.lengthSec = kick ? 0.4f : 0.1f;
            f.mapX = kick ? 0.0f : 1.0f; f.mapY = f.lowRatio; f.mapSize = kick ? 1.0f : 0.0f;
            features.push_back (f);
        }
    }
};
}

TEST_CASE("locked steps never change and unlocked edits reset")
{
    Fixture fx;
    Pattern p;
    p.at (5).pos = 3000; p.at (5).locked = true; p.at (5).edit.pitch = 7;
    p.at (6).edit.ratchet = 4;
    Shuffler sh;
    for (uint32_t seed = 1; seed <= 200; ++seed)
    {
        sh.shuffle (p, fx.slices, fx.features, seed);
        REQUIRE (p.at (5).pos == 3000);
        REQUIRE (p.at (5).edit.pitch == 7);
        REQUIRE (p.at (6).edit == StepEdit {});
    }
}

TEST_CASE("shuffle produces a musical pattern")
{
    Fixture fx;
    Shuffler sh;
    int rests = 0, total = 0;
    double downLow = 0, offLow = 0; int downN = 0, offN = 0;
    for (uint32_t seed = 1; seed <= 200; ++seed)
    {
        Pattern p;
        sh.shuffle (p, fx.slices, fx.features, seed);
        REQUIRE (p.at (0).pos == 0);
        int run = 1;
        for (int i = 0; i < p.length(); ++i)
        {
            const auto& s = p.at (i);
            ++total;
            if (s.isRest()) { ++rests; run = 0; continue; }
            REQUIRE (Pattern::sliceIndexFor (s.pos, fx.slices) >= 0);
            REQUIRE (s.pos == fx.slices[(size_t) Pattern::sliceIndexFor (s.pos, fx.slices)].start);
            if (i > 0 && p.at (i - 1).pos == s.pos) ++run; else run = 1;
            REQUIRE (run <= 3);
            const float low = fx.features[(size_t) Pattern::sliceIndexFor (s.pos, fx.slices)].lowRatio;
            if (i % 4 == 0) { downLow += low; ++downN; } else { offLow += low; ++offN; }
        }
    }
    const double restFrac = (double) rests / total;
    REQUIRE (restFrac >= 0.10);
    REQUIRE (restFrac <= 0.20);
    REQUIRE (downLow / downN > offLow / offN);
}

TEST_CASE("different seeds give different patterns")
{
    Fixture fx;
    Shuffler sh;
    Pattern a, b;
    sh.shuffle (a, fx.slices, fx.features, 1);
    sh.shuffle (b, fx.slices, fx.features, 2);
    REQUIRE_FALSE (a.steps == b.steps);
}

TEST_CASE("undo restores the previous pattern once")
{
    Fixture fx;
    Shuffler sh;
    Pattern p;
    sh.shuffle (p, fx.slices, fx.features, 1);
    auto before = p.steps;
    sh.shuffle (p, fx.slices, fx.features, 2);
    REQUIRE (sh.undo (p));
    REQUIRE (p.steps == before);
    REQUIRE_FALSE (sh.undo (p));
}

TEST_CASE("shuffle with no slices leaves the pattern alone")
{
    Shuffler sh;
    Pattern p;
    sh.shuffle (p, {}, {}, 3);
    for (auto& s : p.steps) REQUIRE (s.isRest());
}

TEST_CASE("a step-0 lock is respected")
{
    Fixture fx;
    Shuffler sh;
    Pattern p;
    p.at (0).pos = 5000; p.at (0).locked = true;
    sh.shuffle (p, fx.slices, fx.features, 9);
    REQUIRE (p.at (0).pos == 5000);
}
