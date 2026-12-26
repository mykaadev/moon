#pragma once

#include "Core/Math/Libraries/LMathLibrary.h"

#include <format>

// A 2D vector of floats: screen positions and sizes in pixels, and general 2D math
struct FVector2 final
{
    /** Horizontal component */
    float X = 0.0f;

    /** Vertical component */
    float Y = 0.0f;

    /** (0, 0) */
    [[nodiscard]] static constexpr FVector2 Zero() { return FVector2(0.0f, 0.0f); }

    /** (1, 1) */
    [[nodiscard]] static constexpr FVector2 One() { return FVector2(1.0f, 1.0f); }

    /** Component-wise sum */
    [[nodiscard]] constexpr FVector2 operator+(FVector2 Other) const { return FVector2(X + Other.X, Y + Other.Y); }

    /** Component-wise difference */
    [[nodiscard]] constexpr FVector2 operator-(FVector2 Other) const { return FVector2(X - Other.X, Y - Other.Y); }

    /** The vector pointing the opposite way */
    [[nodiscard]] constexpr FVector2 operator-() const { return FVector2(-X, -Y); }

    /** Both components multiplied by Scale */
    [[nodiscard]] constexpr FVector2 operator*(float Scale) const { return FVector2(X * Scale, Y * Scale); }

    /** Component-wise product */
    [[nodiscard]] constexpr FVector2 operator*(FVector2 Other) const { return FVector2(X * Other.X, Y * Other.Y); }

    /** Both components divided by Divisor */
    [[nodiscard]] constexpr FVector2 operator/(float Divisor) const { return FVector2(X / Divisor, Y / Divisor); }

    /** Adds Other */
    constexpr FVector2& operator+=(FVector2 Other)
    {
        X += Other.X;
        Y += Other.Y;
        return *this;
    }

    /** Subtracts Other */
    constexpr FVector2& operator-=(FVector2 Other)
    {
        X -= Other.X;
        Y -= Other.Y;
        return *this;
    }

    /** Multiplies both components by Scale */
    constexpr FVector2& operator*=(float Scale)
    {
        X *= Scale;
        Y *= Scale;
        return *this;
    }

    /** Exact comparison. Use Equals to allow for floating-point error */
    [[nodiscard]] constexpr bool operator==(const FVector2& Other) const = default;

    /** The dot product of A and B */
    [[nodiscard]] static constexpr float DotProduct(FVector2 A, FVector2 B)
    {
        return A.X * B.X + A.Y * B.Y;
    }

    /** The squared distance between A and B, cheaper than Distance */
    [[nodiscard]] static constexpr float DistanceSquared(FVector2 A, FVector2 B)
    {
        return (B - A).LengthSquared();
    }

    /** The distance between A and B */
    [[nodiscard]] static float Distance(FVector2 A, FVector2 B)
    {
        return (B - A).Length();
    }

    /** The unit vector at Radians, counterclockwise from +X when Y points up */
    [[nodiscard]] static FVector2 FromAngle(float Radians)
    {
        return FVector2(LMathLibrary::Cos(Radians), LMathLibrary::Sin(Radians));
    }

    /** The angle of the vector in radians, counterclockwise from +X when Y points up, from -Pi to Pi */
    [[nodiscard]] float GetAngle() const { return LMathLibrary::Atan2(Y, X); }

    /** A copy turned by Radians, counterclockwise when Y points up */
    [[nodiscard]] FVector2 Rotated(float Radians) const
    {
        const float Cos = LMathLibrary::Cos(Radians);
        const float Sin = LMathLibrary::Sin(Radians);
        return FVector2(X * Cos - Y * Sin, X * Sin + Y * Cos);
    }

    /** The squared length, cheaper than Length */
    [[nodiscard]] constexpr float LengthSquared() const { return X * X + Y * Y; }

    /** The length */
    [[nodiscard]] float Length() const { return LMathLibrary::Sqrt(LengthSquared()); }

    /** A copy with length 1, or Zero() when the vector is too short to have a direction */
    [[nodiscard]] FVector2 GetSafeNormal(float Tolerance = LMathLibrary::SmallNumber) const
    {
        const float SquaredLength = LengthSquared();
        if (SquaredLength <= Tolerance)
        {
            return Zero();
        }
        return *this / LMathLibrary::Sqrt(SquaredLength);
    }

    /** True when both components are at most Tolerance from zero */
    [[nodiscard]] constexpr bool IsNearlyZero(float Tolerance = LMathLibrary::Tolerance) const
    {
        return LMathLibrary::IsNearlyZero(X, Tolerance) && LMathLibrary::IsNearlyZero(Y, Tolerance);
    }

    /** True when each component differs from Other by at most Tolerance */
    [[nodiscard]] constexpr bool Equals(FVector2 Other, float Tolerance = LMathLibrary::Tolerance) const
    {
        return LMathLibrary::IsNearlyEqual(X, Other.X, Tolerance) && LMathLibrary::IsNearlyEqual(Y, Other.Y, Tolerance);
    }
};

/** Both components of Vector multiplied by Scale */
[[nodiscard]] constexpr FVector2 operator*(float Scale, FVector2 Vector)
{
    return Vector * Scale;
}

// Lets FVector2 values appear in format strings, as "(X, Y)"
template <>
struct std::formatter<FVector2>
{
    /** Accepts no format options */
    constexpr std::format_parse_context::iterator parse(std::format_parse_context& Context) { return Context.begin(); }

    /** Writes "(X, Y)" */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(FVector2 Value, FormatContextType& Context) const
    {
        return std::format_to(Context.out(), "({}, {})", Value.X, Value.Y);
    }
};
