#include <catch2/catch_test_macros.hpp>
#include "core/Colours.h"
#include <set>

TEST_CASE("slice colours are distinct, opaque and cycle through the palette")
{
    std::set<uint32_t> seen;
    for (int i = 0; i < kSlicePaletteSize; ++i)
    {
        const auto c = sliceColourARGB (i, 64);
        REQUIRE ((c >> 24) == 255u);
        seen.insert (c);
        if (i > 0) REQUIRE (c != sliceColourARGB (i - 1, 64));
    }
    REQUIRE ((int) seen.size() == kSlicePaletteSize);
    REQUIRE (sliceColourARGB (kSlicePaletteSize, 64) == sliceColourARGB (0, 64));
    REQUIRE (sliceColourARGB (0, 1) == 0xffff4fa3u);  // BassGen pink first
    REQUIRE (sliceColourARGB (-3, 4) == sliceColourARGB (0, 4)); // out of range: safe
}
