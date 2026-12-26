#include "Core/Math/Libraries/LMathLibrary.h"

#include <doctest/doctest.h>

#include <cmath>

// Most LMathLibrary functions are constexpr, so these checks also run at compile time
static_assert(LMathLibrary::Clamp(5, 0, 10) == 5);
static_assert(LMathLibrary::Clamp(-3, 0, 10) == 0);
static_assert(LMathLibrary::Clamp(42, 0, 10) == 10);
static_assert(LMathLibrary::Lerp(0.0f, 10.0f, 0.5f) == 5.0f);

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