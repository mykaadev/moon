#pragma once

#include "Core/Math/Libraries/LMathLibrary.h"
#include "Core/Types/CoreTypes.h"

#include <format>

// A 3D float vector in world space: left-handed, +X forward, +Y right, +Z up
struct FVector final
{
    /** Forward component, in centimeters */
    float X = 0.0f;

    /** Right component, in centimeters */
    float Y = 0.0f;

    /** Up component, in centimeters */
    float Z = 0.0f;

    /** (0, 0, 0) */
    [[nodiscard]] static constexpr FVector Zero() { return FVector(0.0f, 0.0f, 0.0f); }

    /** (1, 1, 1) */
    [[nodiscard]] static constexpr FVector One() { return FVector(1.0f, 1.0f, 1.0f); }

    /** The unit vector along +X */
    [[nodiscard]] static constexpr FVector Forward() { return FVector(1.0f, 0.0f, 0.0f); }

    /** The unit vector along +Y */
    [[nodiscard]] static constexpr FVector Right() { return FVector(0.0f, 1.0f, 0.0f); }

    /** The unit vector along +Z */
    [[nodiscard]] static constexpr FVector Up() { return FVector(0.0f, 0.0f, 1.0f); }

    /** Component-wise sum */
    [[nodiscard]] constexpr FVector operator+(const FVector& Other) const { return FVector(X + Other.X, Y + Other.Y, Z + Other.Z); }

    /** Component-wise difference */
    [[nodiscard]] constexpr FVector operator-(const FVector& Other) const { return FVector(X - Other.X, Y - Other.Y, Z - Other.Z); }

    /** The vector pointing the opposite way */
    [[nodiscard]] constexpr FVector operator-() const { return FVector(-X, -Y, -Z); }

    /** Every component multiplied by Scale */
    [[nodiscard]] constexpr FVector operator*(float Scale) const { return FVector(X * Scale, Y * Scale, Z * Scale); }

    /** Every component divided by Divisor */
    [[nodiscard]] constexpr FVector operator/(float Divisor) const { return FVector(X / Divisor, Y / Divisor, Z / Divisor); }

    /** Each component multiplied by the same component of Other */
    [[nodiscard]] constexpr FVector operator*(const FVector& Other) const { return FVector(X * Other.X, Y * Other.Y, Z * Other.Z); }

    /** Adds Other */
    constexpr FVector& operator+=(const FVector& Other)
    {
        X += Other.X;
        Y += Other.Y;
        Z += Other.Z;
        return *this;
    }

    /** Subtracts Other */
    constexpr FVector& operator-=(const FVector& Other)
    {
        X -= Other.X;
        Y -= Other.Y;
        Z -= Other.Z;
        return *this;
    }

    /** Multiplies every component by Scale */
    constexpr FVector& operator*=(float Scale)
    {
        X *= Scale;
        Y *= Scale;
        Z *= Scale;
        return *this;
    }

    /** Exact comparison. Use Equals to allow for floating-point error */
    [[nodiscard]] constexpr bool operator==(const FVector& Other) const = default;

    /** The dot product of A and B */
    [[nodiscard]] static constexpr float DotProduct(const FVector& A, const FVector& B)
    {
        return A.X * B.X + A.Y * B.Y + A.Z * B.Z;
    }

    /** The smaller of A and B in each component */
    [[nodiscard]] static constexpr FVector Min(const FVector& A, const FVector& B)
    {
        return FVector(LMathLibrary::Min(A.X, B.X), LMathLibrary::Min(A.Y, B.Y), LMathLibrary::Min(A.Z, B.Z));
    }

    /** The larger of A and B in each component */
    [[nodiscard]] static constexpr FVector Max(const FVector& A, const FVector& B)
    {
        return FVector(LMathLibrary::Max(A.X, B.X), LMathLibrary::Max(A.Y, B.Y), LMathLibrary::Max(A.Z, B.Z));
    }

    /** Every component made positive */
    [[nodiscard]] constexpr FVector GetAbs() const { return FVector(LMathLibrary::Abs(X), LMathLibrary::Abs(Y), LMathLibrary::Abs(Z)); }

    /** The smallest component */
    [[nodiscard]] constexpr float GetMin() const { return LMathLibrary::Min(X, LMathLibrary::Min(Y, Z)); }

    /** The largest component */
    [[nodiscard]] constexpr float GetMax() const { return LMathLibrary::Max(X, LMathLibrary::Max(Y, Z)); }

    /** Corner 0 to 7 of the box from minus this to this: bit 0 picks +X, bit 1 +Y and bit 2 +Z */
    [[nodiscard]] constexpr FVector GetBoxCorner(int32 Corner) const
    {
        return FVector((Corner & 1) != 0 ? X : -X, (Corner & 2) != 0 ? Y : -Y, (Corner & 4) != 0 ? Z : -Z);
    }

    /** The component along Axis: 0 for X, 1 for Y, 2 for Z */
    [[nodiscard]] constexpr float operator[](int32 Axis) const { return Axis == 0 ? X : (Axis == 1 ? Y : Z); }

    /** The component along Axis, to change: 0 for X, 1 for Y, 2 for Z */
    [[nodiscard]] constexpr float& operator[](int32 Axis) { return Axis == 0 ? X : (Axis == 1 ? Y : Z); }

    /** The cross product of A and B. CrossProduct(Forward(), Right()) is Up() */
    [[nodiscard]] static constexpr FVector CrossProduct(const FVector& A, const FVector& B)
    {
        return FVector(
            A.Y * B.Z - A.Z * B.Y,
            A.Z * B.X - A.X * B.Z,
            A.X * B.Y - A.Y * B.X);
    }

    /** The squared length, cheaper than Length */
    [[nodiscard]] constexpr float LengthSquared() const { return X * X + Y * Y + Z * Z; }

    /** The length, in centimeters */
    [[nodiscard]] float Length() const { return LMathLibrary::Sqrt(LengthSquared()); }

    /** A copy with length 1, or Zero() when the vector is too short to have a direction */
    [[nodiscard]] FVector GetSafeNormal(float Tolerance = LMathLibrary::SmallNumber) const
    {
        const float SquaredLength = LengthSquared();
        if (SquaredLength <= Tolerance)
        {
            return Zero();
        }
        return *this / LMathLibrary::Sqrt(SquaredLength);
    }

    /** True when every component is at most Tolerance from zero */
    [[nodiscard]] constexpr bool IsNearlyZero(float Tolerance = LMathLibrary::Tolerance) const
    {
        return LMathLibrary::IsNearlyZero(X, Tolerance) && LMathLibrary::IsNearlyZero(Y, Tolerance) && LMathLibrary::IsNearlyZero(Z, Tolerance);
    }

    /** True when each component differs from Other by at most Tolerance */
    [[nodiscard]] constexpr bool Equals(const FVector& Other, float Tolerance = LMathLibrary::Tolerance) const
    {
        return LMathLibrary::IsNearlyEqual(X, Other.X, Tolerance)
            && LMathLibrary::IsNearlyEqual(Y, Other.Y, Tolerance)
            && LMathLibrary::IsNearlyEqual(Z, Other.Z, Tolerance);
    }
};

/** Every component of Vector multiplied by Scale */
[[nodiscard]] constexpr FVector operator*(float Scale, const FVector& Vector)
{
    return Vector * Scale;
}

// Lets FVector values appear in format strings, as "(X, Y, Z)"
template <>
struct std::formatter<FVector>
{
    /** Accepts no format options */
    constexpr std::format_parse_context::iterator parse(std::format_parse_context& Context) { return Context.begin(); }

    /** Writes "(X, Y, Z)" */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(const FVector& Value, FormatContextType& Context) const
    {
        return std::format_to(Context.out(), "({}, {}, {})", Value.X, Value.Y, Value.Z);
    }
};
