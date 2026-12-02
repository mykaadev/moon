#include "Math/Library/FMath.h"

#include <doctest/doctest.h>

// Most FMath functions are constexpr, so these checks also run at compile time
static_assert(FMath::Clamp(5, 0, 10) == 5);
static_assert(FMath::Clamp(-3, 0, 10) == 0);
static_assert(FMath::Clamp(42, 0, 10) == 10);
static_assert(FMath::Lerp(0.0f, 10.0f, 0.5f) == 5.0f);

TEST_CASE("FMath::Clamp keeps values inside the range")
{
    CHECK(FMath::Clamp(0.5f, 0.0f, 1.0f) == doctest::Approx(0.5f));
    CHECK(FMath::Clamp(-0.5f, 0.0f, 1.0f) == doctest::Approx(0.0f));
    CHECK(FMath::Clamp(1.5f, 0.0f, 1.0f) == doctest::Approx(1.0f));
}

TEST_CASE("FMath::Lerp blends between two values")
{
    CHECK(FMath::Lerp(2.0f, 4.0f, 0.0f) == doctest::Approx(2.0f));
    CHECK(FMath::Lerp(2.0f, 4.0f, 1.0f) == doctest::Approx(4.0f));
    CHECK(FMath::Lerp(2.0f, 4.0f, 0.25f) == doctest::Approx(2.5f));
}

TEST_CASE("FMath angle conversion round-trips")
{
    CHECK(FMath::DegreesToRadians(180.0f) == doctest::Approx(FMath::Pi));
    CHECK(FMath::RadiansToDegrees(FMath::Pi / 2.0f) == doctest::Approx(90.0f));
    CHECK(FMath::RadiansToDegrees(FMath::DegreesToRadians(37.0f)) == doctest::Approx(37.0f));
}

TEST_CASE("FMath::IsNearlyEqual uses a tolerance")
{
    CHECK(FMath::IsNearlyEqual(1.0f, 1.00001f));
    CHECK_FALSE(FMath::IsNearlyEqual(1.0f, 1.1f));
    CHECK(FMath::IsNearlyEqual(1.0f, 1.1f, 0.2f));
}
