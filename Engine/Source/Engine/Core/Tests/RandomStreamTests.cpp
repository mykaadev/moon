#include "Core/Math/Types/FRandomStream.h"

#include <doctest/doctest.h>

// Reference values of the published SplitMix64 sequence for seed 0
TEST_CASE("FRandomStream follows the SplitMix64 reference sequence")
{
    FRandomStream Random(0);
    CHECK(Random.NextUInt64() == 0xe220a8397b1dcdafull);
    CHECK(Random.NextUInt64() == 0x6e789e6aa1b965f4ull);
    CHECK(Random.NextUInt64() == 0x06c45d188009454full);
}
