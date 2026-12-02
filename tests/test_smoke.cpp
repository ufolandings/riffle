#include <catch2/catch_test_macros.hpp>
#include "core/Types.h"

TEST_CASE("core links")
{
    Step s;
    REQUIRE(s.pos == -1);
    REQUIRE(s.edit.ratchet == 1);
}
