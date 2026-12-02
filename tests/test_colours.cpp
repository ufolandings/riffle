#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "core/Colours.h"

namespace
{
float hueOf (uint32_t argb)
{
    const float r = ((argb >> 16) & 255) / 255.0f, g = ((argb >> 8) & 255) / 255.0f, b = (argb & 255) / 255.0f;
    const float mx = std::max ({ r, g, b }), mn = std::min ({ r, g, b }), d = mx - mn;
    float h = 0;
    if (d < 1e-6f) return 0;
    if (mx == r) h = std::fmod ((g - b) / d, 6.0f);
    else if (mx == g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    h *= 60;
    return h < 0 ? h + 360 : h;
}
}

TEST_CASE("slice colours sweep from pink to teal")
{
    REQUIRE (hueOf (sliceColourARGB (0, 12)) == Catch::Approx (330).margin (3));
    REQUIRE (hueOf (sliceColourARGB (11, 12)) == Catch::Approx (160).margin (3));
    REQUIRE ((sliceColourARGB (0, 1) >> 24) == 255u);
    REQUIRE (hueOf (sliceColourARGB (5, 1)) == Catch::Approx (330).margin (3)); // single slice / out of range: safe
}
