#pragma once

#include "CoreTypes.h"

#include <bit>
#include <cmath>
#include <concepts>

// Stateless math helpers
class FMath final
{
public: // Functions
    FMath() = delete;

    /** Value limited to the range Min to Max. All three arguments have the same type: FMath::Clamp(Value, 0.0f, 1.0f) */
    template <typename NumberType>
    [[nodiscard]] static constexpr NumberType Clamp(NumberType Value, NumberType Min, NumberType Max)
    {
        return Value < Min ? Min : (Value > Max ? Max : Value);
    }

    /** The smaller of A and B */
    template <typename NumberType>
    [[nodiscard]] static constexpr NumberType Min(NumberType A, NumberType B)
    {
        return A < B ? A : B;
    }

    /** The larger of A and B */
    template <typename NumberType>
    [[nodiscard]] static constexpr NumberType Max(NumberType A, NumberType B)
    {
        return A > B ? A : B;
    }

    /** Value without its sign */
    template <typename NumberType>
    [[nodiscard]] static constexpr NumberType Abs(NumberType Value)
    {
        return Value < NumberType{} ? -Value : Value;
    }

    /** The value between A and B at Alpha: 0 gives A, 1 gives B */
    [[nodiscard]] static constexpr float Lerp(float A, float B, float Alpha)
    {
        return A + (B - A) * Alpha;
    }

    /** True when A and B differ by at most InTolerance */
    [[nodiscard]] static constexpr bool IsNearlyEqual(float A, float B, float InTolerance = Tolerance)
    {
        return Abs(A - B) <= InTolerance;
    }

    /** True when Value is at most InTolerance from zero */
    [[nodiscard]] static constexpr bool IsNearlyZero(float Value, float InTolerance = Tolerance)
    {
        return Abs(Value) <= InTolerance;
    }

    /** Degrees converted to radians */
    [[nodiscard]] static constexpr float DegreesToRadians(float Degrees)
    {
        return Degrees * (Pi / 180.0f);
    }

    /** Radians converted to degrees */
    [[nodiscard]] static constexpr float RadiansToDegrees(float Radians)
    {
        return Radians * (180.0f / Pi);
    }

    /** The square root of Value */
    [[nodiscard]] static float Sqrt(float Value)
    {
        return std::sqrt(Value);
    }

    /** The square root of Value, in double precision */
    [[nodiscard]] static double Sqrt(double Value)
    {
        return std::sqrt(Value);
    }

    /** The sine of an angle in radians */
    [[nodiscard]] static float Sin(float Radians)
    {
        return std::sin(Radians);
    }

    /** The cosine of an angle in radians */
    [[nodiscard]] static float Cos(float Radians)
    {
        return std::cos(Radians);
    }

    /** The angle in radians whose sine is Value, from -Pi / 2 to Pi / 2; Value is from -1 to 1 */
    [[nodiscard]] static float Asin(float Value)
    {
        return std::asin(Value);
    }

    /** The angle in radians whose cosine is Value, from 0 to Pi; Value is from -1 to 1 */
    [[nodiscard]] static float Acos(float Value)
    {
        return std::acos(Value);
    }

    /** The tangent of an angle in radians */
    [[nodiscard]] static float Tan(float Radians)
    {
        return std::tan(Radians);
    }

    /** The angle of the point (X, Y) in radians, from -Pi to Pi */
    [[nodiscard]] static float Atan2(float Y, float X)
    {
        return std::atan2(Y, X);
    }

    /** e raised to the power Value */
    [[nodiscard]] static float Exp(float Value)
    {
        return std::exp(Value);
    }

    /** Base raised to the power Exponent */
    [[nodiscard]] static float Pow(float Base, float Exponent)
    {
        return std::pow(Base, Exponent);
    }

    /** Base raised to the power Exponent, in double precision */
    [[nodiscard]] static double Pow(double Base, double Exponent)
    {
        return std::pow(Base, Exponent);
    }

    /** The cube root of Value, in double precision */
    [[nodiscard]] static double Cbrt(double Value)
    {
        return std::cbrt(Value);
    }

    /** Two raised to the power Value */
    [[nodiscard]] static float Exp2(float Value)
    {
        return std::exp2(Value);
    }

    /** The natural logarithm of Value */
    [[nodiscard]] static float Log(float Value)
    {
        return std::log(Value);
    }

    /** The base-2 logarithm of Value */
    [[nodiscard]] static float Log2(float Value)
    {
        return std::log2(Value);
    }

    /** The base-10 logarithm of Value, in double precision */
    [[nodiscard]] static double Log10(double Value)
    {
        return std::log10(Value);
    }

    /** The largest whole number not above Value */
    [[nodiscard]] static float Floor(float Value)
    {
        return std::floor(Value);
    }

    /** The largest whole number not above Value, in double precision */
    [[nodiscard]] static double Floor(double Value)
    {
        return std::floor(Value);
    }

    /** The smallest whole number not below Value */
    [[nodiscard]] static float Ceil(float Value)
    {
        return std::ceil(Value);
    }

    /** The nearest whole number, halves away from zero */
    [[nodiscard]] static float Round(float Value)
    {
        return std::round(Value);
    }

    /** The smallest whole number not below Value */
    [[nodiscard]] static double Ceil(double Value)
    {
        return std::ceil(Value);
    }

    /** The nearest whole number, halves away from zero */
    [[nodiscard]] static double Round(double Value)
    {
        return std::round(Value);
    }

    /** The nearest whole number as an integer, halves away from zero */
    [[nodiscard]] static int32 RoundToInt(float Value)
    {
        return static_cast<int32>(std::lround(Value));
    }

    /** What is left of Value after taking the nearest whole multiple of Divisor, from -Divisor / 2 to Divisor / 2 */
    [[nodiscard]] static float Remainder(float Value, float Divisor)
    {
        return std::remainder(Value, Divisor);
    }

    /** True when Value is a number and not infinite */
    [[nodiscard]] static bool IsFinite(float Value)
    {
        return std::isfinite(Value);
    }

    /** True when Value is not a number */
    [[nodiscard]] static bool IsNaN(float Value)
    {
        return std::isnan(Value);
    }

    /** The largest power of two at or below Value; Value is above 0. Exact, as it only reads and sets the exponent */
    [[nodiscard]] static float FloorToPowerOfTwo(float Value)
    {
        int32 Exponent = 0;
        return std::frexp(Value, &Exponent) == 0.5f ? Value : std::ldexp(1.0f, Exponent - 1);
    }

    /** The smallest power of two at or above Value; Value is above 0. Exact, as it only reads and sets the exponent */
    [[nodiscard]] static float CeilToPowerOfTwo(float Value)
    {
        int32 Exponent = 0;
        return std::frexp(Value, &Exponent) == 0.5f ? Value : std::ldexp(1.0f, Exponent);
    }

    /** The number of bits set in Value */
    template <std::unsigned_integral BitsType>
    [[nodiscard]] static constexpr int32 CountBits(BitsType Value)
    {
        return std::popcount(Value);
    }

    /** The number of zero bits below the lowest set bit of Value; the bit width for 0 */
    template <std::unsigned_integral BitsType>
    [[nodiscard]] static constexpr int32 CountTrailingZeros(BitsType Value)
    {
        return std::countr_zero(Value);
    }

    /** Value with its bits rotated Count places toward the high end; the bits leaving the top come in at the bottom */
    template <std::unsigned_integral BitsType>
    [[nodiscard]] static constexpr BitsType RotateLeft(BitsType Value, int32 Count)
    {
        return std::rotl(Value, Count);
    }

    /** The bits of Value read as a ToType of the same size */
    template <typename ToType, typename FromType>
        requires(sizeof(ToType) == sizeof(FromType))
    [[nodiscard]] static constexpr ToType BitCast(const FromType& Value)
    {
        return std::bit_cast<ToType>(Value);
    }

public: // Variables
    /** The ratio of a circle's circumference to its diameter */
    static constexpr float Pi = 3.14159265358979323846f;

    /** A squared length below this counts as zero */
    static constexpr float SmallNumber = 1.0e-8f;

    /** The default tolerance for "nearly equal" comparisons of game values */
    static constexpr float Tolerance = 1.0e-4f;

    /** The largest finite float, a start for a smallest-value search */
    static constexpr float MaxFloat = 3.402823466e+38f;
};
