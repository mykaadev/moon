#include "Math/MRandomStream.h"
#include "TestHelpers.h"

// Reference values of the published SplitMix64 sequence for seed 0. They protect the
// promise that a seed gives the same run on every compiler and platform
TEST_CASE("MRandomStream follows the SplitMix64 reference sequence")
{
    MRandomStream Random(0);
    CHECK(Random.NextUInt64() == 0xe220a8397b1dcdafull);
    CHECK(Random.NextUInt64() == 0x6e789e6aa1b965f4ull);
    CHECK(Random.NextUInt64() == 0x06c45d188009454full);
}

TEST_CASE("MRandomStream::Reset replays the sequence from the seed")
{
    MRandomStream Random(1234);
    const uint64 First = Random.NextUInt64();
    const uint64 Second = Random.NextUInt64();
    Random.Reset();
    CHECK(Random.NextUInt64() == First);
    CHECK(Random.NextUInt64() == Second);
}

TEST_CASE("MRandomStream ranges include their bounds and nothing outside them")
{
    MRandomStream Random(42);
    bool bSawMin = false;
    bool bSawMax = false;
    for (int32 Draw = 0; Draw < 10000; ++Draw)
    {
        const int32 Value = Random.IntInRange(-3, 3);
        REQUIRE(Value >= -3);
        REQUIRE(Value <= 3);
        bSawMin = bSawMin || Value == -3;
        bSawMax = bSawMax || Value == 3;

        const float Fraction = Random.FloatInRange(2.0f, 5.0f);
        REQUIRE(Fraction >= 2.0f);
        REQUIRE(Fraction < 5.0f);
    }
    CHECK(bSawMin);
    CHECK(bSawMax);
    CHECK(Random.IntInRange(7, 7) == 7);
}
