#include <catch2/catch_test_macros.hpp>
#include "core/Pattern.h"
#include "core/SliceDetector.h"

TEST_CASE("sliceIndexFor finds the slice containing a position")
{
    std::vector<Slice> s { { 0, 100 }, { 100, 250 }, { 250, 400 } };
    REQUIRE (Pattern::sliceIndexFor (0, s) == 0);
    REQUIRE (Pattern::sliceIndexFor (120, s) == 1);
    REQUIRE (Pattern::sliceIndexFor (399, s) == 2);
    REQUIRE (Pattern::sliceIndexFor (-1, s) == -1);
    REQUIRE (Pattern::sliceIndexFor (400, s) == 2); // past the end clamps to the last slice
}

TEST_CASE("re-slicing keeps locks and edits, and steps point at the containing slice")
{
    Pattern p;
    p.setLength (16);
    p.at (3).pos = 1000;
    p.at (3).locked = true;
    p.at (3).edit.ratchet = 3;
    std::vector<Slice> coarse { { 0, 2000 }, { 2000, 4000 } };
    std::vector<Slice> fine = splitSlice (splitSlice (coarse, 0, 500), 1, 1500); // {0,500},{500,1500},{1500,2000},...
    REQUIRE (Pattern::sliceIndexFor (p.at (3).pos, coarse) == 0);
    REQUIRE (Pattern::sliceIndexFor (p.at (3).pos, fine) == 1);
    REQUIRE (p.at (3).locked);
    REQUIRE (p.at (3).edit.ratchet == 3);
}

TEST_CASE("swap exchanges whole steps")
{
    Pattern p;
    p.setLength (16);
    p.at (1).pos = 10; p.at (1).locked = true; p.at (1).edit.pitch = 5;
    p.at (2).pos = 20;
    p.swap (1, 2);
    REQUIRE (p.at (1).pos == 20);
    REQUIRE_FALSE (p.at (1).locked);
    REQUIRE (p.at (2).pos == 10);
    REQUIRE (p.at (2).locked);
    REQUIRE (p.at (2).edit.pitch == 5);
}

TEST_CASE("place, clear and toggleLock")
{
    Pattern p;
    p.setLength (8);
    p.at (4).edit.gain = 0.5f;
    p.toggleLock (4);
    p.place (4, 777);
    REQUIRE (p.at (4).pos == 777);
    REQUIRE (p.at (4).locked);
    REQUIRE (p.at (4).edit.gain == 0.5f);
    p.clear (4);
    REQUIRE (p.at (4).isRest());
    p.toggleLock (4);
    REQUIRE_FALSE (p.at (4).locked);
}

TEST_CASE("setLength keeps existing steps")
{
    Pattern p;
    p.setLength (8);
    p.at (7).pos = 99;
    p.setLength (16);
    REQUIRE (p.length() == 16);
    REQUIRE (p.at (7).pos == 99);
    REQUIRE (p.at (12).isRest());
    p.setLength (8);
    p.setLength (32);
    REQUIRE (p.at (7).pos == 99);
}

TEST_CASE("out-of-range step indices are ignored")
{
    Pattern p;
    p.setLength (8);
    p.swap (0, 40);
    p.place (-1, 5);
    p.clear (99);
    p.toggleLock (8);
    REQUIRE (p.length() == 8);
}

TEST_CASE("resetAll clears everything")
{
    Pattern p;
    p.setLength (8);
    p.at (2).pos = 5; p.at (2).locked = true; p.at (2).edit.reverse = true;
    p.resetAll();
    REQUIRE (p.at (2) == Step {});
}
