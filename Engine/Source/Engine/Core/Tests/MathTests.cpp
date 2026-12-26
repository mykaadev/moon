#include "Core/Math/Libraries/LMathLibrary.h"

#include <doctest/doctest.h>

#include <cmath>

// Most LMathLibrary functions are constexpr, so these checks also run at compile time
static_assert(LMathLibrary::Clamp(5, 0, 10) == 5);
static_assert(LMathLibrary::Clamp(-3, 0, 10) == 0);
static_assert(LMathLibrary::Clamp(42, 0, 10) == 10);
static_assert(LMathLibrary::Lerp(0.0f, 10.0f, 0.5f) == 5.0f);

TEST_CASE("LMathLibrary::Clamp keeps values inside the range")
{
    CHECK(LMathLibrary::Clamp(0.5f, 0.0f, 1.0f) == doctest::Approx(0.5f));
    CHECK(LMathLibrary::Clamp(-0.5f, 0.0f, 1.0f) == doctest::Approx(0.0f));
    CHECK(LMathLibrary::Clamp(1.5f, 0.0f, 1.0f) == doctest::Approx(1.0f));
}

TEST_CASE("LMathLibrary::Lerp blends between two values")
{
    CHECK(LMathLibrary::Lerp(2.0f, 4.0f, 0.0f) == doctest::Approx(2.0f));
    CHECK(LMathLibrary::Lerp(2.0f, 4.0f, 1.0f) == doctest::Approx(4.0f));
    CHECK(LMathLibrary::Lerp(2.0f, 4.0f, 0.25f) == doctest::Approx(2.5f));
}

TEST_CASE("LMathLibrary angle conversion round-trips")
{
    CHECK(LMathLibrary::DegreesToRadians(180.0f) == doctest::Approx(LMathLibrary::Pi));
    CHECK(LMathLibrary::RadiansToDegrees(LMathLibrary::Pi / 2.0f) == doctest::Approx(90.0f));
    CHECK(LMathLibrary::RadiansToDegrees(LMathLibrary::DegreesToRadians(37.0f)) == doctest::Approx(37.0f));
}

TEST_CASE("LMathLibrary::IsNearlyEqual uses a tolerance")
{
    CHECK(LMathLibrary::IsNearlyEqual(1.0f, 1.00001f));
    CHECK_FALSE(LMathLibrary::IsNearlyEqual(1.0f, 1.1f));
    CHECK(LMathLibrary::IsNearlyEqual(1.0f, 1.1f, 0.2f));
}

TEST_CASE("LMathLibrary bit helpers and float checks")
{
    CHECK(LMathLibrary::CountBits(0b1011u) == 3);
    CHECK(LMathLibrary::CountTrailingZeros(0b1000u) == 3);
    CHECK(LMathLibrary::CountTrailingZeros(0u) == 32);
    CHECK(LMathLibrary::RotateLeft(0x80000001u, 1) == 0x00000003u);
    CHECK(LMathLibrary::BitCast<uint32>(1.0f) == 0x3F800000u);
    CHECK(LMathLibrary::IsFinite(1.0f));
    CHECK_FALSE(LMathLibrary::IsFinite(LMathLibrary::Log(0.0f)));
    CHECK(LMathLibrary::IsNaN(LMathLibrary::BitCast<float>(0x7FC00000u)));
    CHECK(LMathLibrary::RoundToInt(-2.5f) == -3);
    CHECK(LMathLibrary::Remainder(350.0f, 360.0f) == doctest::Approx(-10.0f));
    CHECK(LMathLibrary::Pow(2.0f, 10.0f) == doctest::Approx(1024.0f));
}

TEST_CASE("LMathLibrary powers of two: exact powers stay, others go down or up to the next one")
{
    CHECK(LMathLibrary::FloorToPowerOfTwo(8.0f) == 8.0f);
    CHECK(LMathLibrary::CeilToPowerOfTwo(8.0f) == 8.0f);
    CHECK(LMathLibrary::FloorToPowerOfTwo(100.0f) == 64.0f);
    CHECK(LMathLibrary::CeilToPowerOfTwo(100.0f) == 128.0f);
    CHECK(LMathLibrary::FloorToPowerOfTwo(0.75f) == 0.5f);
    CHECK(LMathLibrary::CeilToPowerOfTwo(0.75f) == 1.0f);
    CHECK(LMathLibrary::FloorToPowerOfTwo(1.5f) == 1.0f);
    CHECK(LMathLibrary::CeilToPowerOfTwo(1.5f) == 2.0f);
}

TEST_CASE("LMathLibrary cube root: close to the exact root, which the C library does not always round exactly")
{
    CHECK(LMathLibrary::Cbrt(27.0) == doctest::Approx(3.0));
    CHECK(LMathLibrary::Cbrt(-8.0) == doctest::Approx(-2.0));
}

// One number made from the exact bits of every function of LMathLibrary at many places
static uint64 HashMath()
{
    uint64 Hash = 14695981039346656037u;
    const auto Add = [&Hash](auto Value)
    {
        const double Wide = Value;
        Hash = (Hash ^ (LMathLibrary::IsNaN(static_cast<float>(Value)) ? 1u : LMathLibrary::BitCast<uint64>(Wide))) * 1099511628211u;
    };
    for (int32 Index = -5000; Index <= 5000; ++Index)
    {
        const float Value = static_cast<float>(Index) * 0.0123f;
        const float Share = static_cast<float>(Index) / 5000.0f;
        const float Above = LMathLibrary::Abs(Value) + 0.001f;
        Add(LMathLibrary::Sin(Value));
        Add(LMathLibrary::Cos(Value * 1000.0f));
        Add(LMathLibrary::Tan(Value));
        Add(LMathLibrary::Asin(Share));
        Add(LMathLibrary::Acos(Share));
        Add(LMathLibrary::Atan2(Value, 2.0f - Share * 7.0f));
        Add(LMathLibrary::Exp(Value));
        Add(LMathLibrary::Exp2(Value));
        Add(LMathLibrary::Log(Above));
        Add(LMathLibrary::Log2(Above));
        Add(LMathLibrary::Pow(Above, Share * 5.0f));
        Add(LMathLibrary::Cbrt(static_cast<double>(Value)));
        Add(LMathLibrary::Log10(static_cast<double>(Above)));
        Add(LMathLibrary::Pow(static_cast<double>(Above), static_cast<double>(Share)));
    }
    return Hash;
}

TEST_CASE("LMathLibrary gives the same bits on every computer")
{
    // A replay made on one system must play the same on another
    CHECK(HashMath() == 0x5485C7A09086F3Du);
}

TEST_CASE("LMathLibrary angles, powers and logarithms: within a hair of the C library's, at their edges too")
{
    for (int32 Index = -2000; Index <= 2000; ++Index)
    {
        const float Value = static_cast<float>(Index) * 0.01f;
        const float Share = static_cast<float>(Index) / 2000.0f;
        CAPTURE(Value);
        CHECK(LMathLibrary::IsNearlyEqual(LMathLibrary::Sin(Value), std::sin(Value), 1.0e-6f));
        CHECK(LMathLibrary::IsNearlyEqual(LMathLibrary::Cos(Value), std::cos(Value), 1.0e-6f));
        CHECK(LMathLibrary::IsNearlyEqual(LMathLibrary::Asin(Share), std::asin(Share), 1.0e-6f));
        CHECK(LMathLibrary::IsNearlyEqual(LMathLibrary::Acos(Share), std::acos(Share), 1.0e-6f));
        CHECK(LMathLibrary::IsNearlyEqual(LMathLibrary::Atan2(Value, Share), std::atan2(Value, Share), 1.0e-6f));
        CHECK(LMathLibrary::Exp(Value) == doctest::Approx(std::exp(Value)));
        CHECK(LMathLibrary::Exp2(Value) == doctest::Approx(std::exp2(Value)));
    }
    CHECK(LMathLibrary::Atan2(0.0f, 0.0f) == 0.0f);
    CHECK(LMathLibrary::Atan2(0.0f, -1.0f) == doctest::Approx(LMathLibrary::Pi));
    CHECK(LMathLibrary::Atan2(-1.0f, 0.0f) == doctest::Approx(-LMathLibrary::Pi / 2.0f));
    CHECK(LMathLibrary::IsNaN(LMathLibrary::Asin(2.0f)));
    CHECK(LMathLibrary::Pow(-2.0f, 3.0f) == -8.0f);
    CHECK(LMathLibrary::Pow(0.0f, 2.0f) == 0.0f);
    CHECK(LMathLibrary::Pow(0.0f, 0.0f) == 1.0f);
    CHECK(LMathLibrary::IsNaN(LMathLibrary::Pow(-2.0f, 0.5f)));
    CHECK(LMathLibrary::Exp(-1000.0f) == 0.0f);
    CHECK_FALSE(LMathLibrary::IsFinite(LMathLibrary::Exp(1000.0f)));
    CHECK(LMathLibrary::Log2(8.0f) == 3.0f);
    CHECK(LMathLibrary::IsNaN(LMathLibrary::Log(-1.0f)));
}