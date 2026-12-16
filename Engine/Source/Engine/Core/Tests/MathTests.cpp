#include "Math/Library/FMath.h"

#include <doctest/doctest.h>

#include <cmath>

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

TEST_CASE("FMath bit helpers and float checks")
{
    CHECK(FMath::CountBits(0b1011u) == 3);
    CHECK(FMath::CountTrailingZeros(0b1000u) == 3);
    CHECK(FMath::CountTrailingZeros(0u) == 32);
    CHECK(FMath::RotateLeft(0x80000001u, 1) == 0x00000003u);
    CHECK(FMath::BitCast<uint32>(1.0f) == 0x3F800000u);
    CHECK(FMath::IsFinite(1.0f));
    CHECK_FALSE(FMath::IsFinite(FMath::Log(0.0f)));
    CHECK(FMath::IsNaN(FMath::BitCast<float>(0x7FC00000u)));
    CHECK(FMath::RoundToInt(-2.5f) == -3);
    CHECK(FMath::Remainder(350.0f, 360.0f) == doctest::Approx(-10.0f));
    CHECK(FMath::Pow(2.0f, 10.0f) == doctest::Approx(1024.0f));
}

TEST_CASE("FMath powers of two: exact powers stay, others go down or up to the next one")
{
    CHECK(FMath::FloorToPowerOfTwo(8.0f) == 8.0f);
    CHECK(FMath::CeilToPowerOfTwo(8.0f) == 8.0f);
    CHECK(FMath::FloorToPowerOfTwo(100.0f) == 64.0f);
    CHECK(FMath::CeilToPowerOfTwo(100.0f) == 128.0f);
    CHECK(FMath::FloorToPowerOfTwo(0.75f) == 0.5f);
    CHECK(FMath::CeilToPowerOfTwo(0.75f) == 1.0f);
    CHECK(FMath::FloorToPowerOfTwo(1.5f) == 1.0f);
    CHECK(FMath::CeilToPowerOfTwo(1.5f) == 2.0f);
}

TEST_CASE("FMath cube root: close to the exact root, which the C library does not always round exactly")
{
    CHECK(FMath::Cbrt(27.0) == doctest::Approx(3.0));
    CHECK(FMath::Cbrt(-8.0) == doctest::Approx(-2.0));
}

// One number made from the exact bits of every function of FMath at many places
static uint64 HashMath()
{
    uint64 Hash = 14695981039346656037u;
    const auto Add = [&Hash](auto Value)
    {
        const double Wide = Value;
        Hash = (Hash ^ (FMath::IsNaN(static_cast<float>(Value)) ? 1u : FMath::BitCast<uint64>(Wide))) * 1099511628211u;
    };
    for (int32 Index = -5000; Index <= 5000; ++Index)
    {
        const float Value = static_cast<float>(Index) * 0.0123f;
        const float Share = static_cast<float>(Index) / 5000.0f;
        const float Above = FMath::Abs(Value) + 0.001f;
        Add(FMath::Sin(Value));
        Add(FMath::Cos(Value * 1000.0f));
        Add(FMath::Tan(Value));
        Add(FMath::Asin(Share));
        Add(FMath::Acos(Share));
        Add(FMath::Atan2(Value, 2.0f - Share * 7.0f));
        Add(FMath::Exp(Value));
        Add(FMath::Exp2(Value));
        Add(FMath::Log(Above));
        Add(FMath::Log2(Above));
        Add(FMath::Pow(Above, Share * 5.0f));
        Add(FMath::Cbrt(static_cast<double>(Value)));
        Add(FMath::Log10(static_cast<double>(Above)));
        Add(FMath::Pow(static_cast<double>(Above), static_cast<double>(Share)));
    }
    return Hash;
}

TEST_CASE("FMath gives the same bits on every computer")
{
    // A replay made on one system must play the same on another. A change here changes every recorded run
    CHECK(HashMath() == 0x5485C7A09086F3Du);
}

TEST_CASE("FMath angles, powers and logarithms: within a hair of the C library's, at their edges too")
{
    for (int32 Index = -2000; Index <= 2000; ++Index)
    {
        const float Value = static_cast<float>(Index) * 0.01f;
        const float Share = static_cast<float>(Index) / 2000.0f;
        CAPTURE(Value);
        CHECK(FMath::IsNearlyEqual(FMath::Sin(Value), std::sin(Value), 1.0e-6f));
        CHECK(FMath::IsNearlyEqual(FMath::Cos(Value), std::cos(Value), 1.0e-6f));
        CHECK(FMath::IsNearlyEqual(FMath::Asin(Share), std::asin(Share), 1.0e-6f));
        CHECK(FMath::IsNearlyEqual(FMath::Acos(Share), std::acos(Share), 1.0e-6f));
        CHECK(FMath::IsNearlyEqual(FMath::Atan2(Value, Share), std::atan2(Value, Share), 1.0e-6f));
        CHECK(FMath::Exp(Value) == doctest::Approx(std::exp(Value)));
        CHECK(FMath::Exp2(Value) == doctest::Approx(std::exp2(Value)));
    }
    CHECK(FMath::Atan2(0.0f, 0.0f) == 0.0f);
    CHECK(FMath::Atan2(0.0f, -1.0f) == doctest::Approx(FMath::Pi));
    CHECK(FMath::Atan2(-1.0f, 0.0f) == doctest::Approx(-FMath::Pi / 2.0f));
    CHECK(FMath::IsNaN(FMath::Asin(2.0f)));
    CHECK(FMath::Pow(-2.0f, 3.0f) == -8.0f);
    CHECK(FMath::Pow(0.0f, 2.0f) == 0.0f);
    CHECK(FMath::Pow(0.0f, 0.0f) == 1.0f);
    CHECK(FMath::IsNaN(FMath::Pow(-2.0f, 0.5f)));
    CHECK(FMath::Exp(-1000.0f) == 0.0f);
    CHECK_FALSE(FMath::IsFinite(FMath::Exp(1000.0f)));
    CHECK(FMath::Log2(8.0f) == 3.0f);
    CHECK(FMath::IsNaN(FMath::Log(-1.0f)));
}