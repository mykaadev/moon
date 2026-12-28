#pragma once

#include "Core/Math/Types/FRotator.h"
#include "Core/Math/Types/FVector.h"

// A unit-quaternion rotation for runtime code; people author rotations as FRotator
struct FQuat final
{
public: // Functions
    /** No rotation */
    [[nodiscard]] static constexpr FQuat Identity() { return FQuat(0.0f, 0.0f, 0.0f, 1.0f); }

    /** A rotation of Radians about unit Axis; about Up, positive turns Forward toward Right */
    [[nodiscard]] static FQuat FromAxisAngle(const FVector& Axis, float Radians);

    /** The rotation that turns the X, Y and Z axes onto the unit axes */
    [[nodiscard]] static FQuat FromAxes(const FVector& X, const FVector& Y, const FVector& Z);

    /** The shortest rotation from unit From to unit To; opposite vectors give half a turn */
    [[nodiscard]] static FQuat FromTo(const FVector& From, const FVector& To);

    /** The rotation that applies Other first, then this one */
    [[nodiscard]] FQuat operator*(const FQuat& Other) const;

    /** Vector rotated by this rotation */
    [[nodiscard]] FVector RotateVector(const FVector& Vector) const;

    /** The rotation that undoes this one */
    [[nodiscard]] constexpr FQuat Inverse() const { return FQuat(-X, -Y, -Z, W); }

    /** A copy with length 1, or Identity() when this has no length */
    [[nodiscard]] FQuat GetNormalized() const;

    /** The rotation as angles */
    [[nodiscard]] FRotator ToRotator() const;

    /** Only the turn about Up of this rotation, with no pitch or roll */
    [[nodiscard]] FQuat GetYawOnly() const;

    /** The rotation Alpha of the way from A to B, along the shorter arc */
    [[nodiscard]] static FQuat Slerp(const FQuat& A, const FQuat& B, float Alpha);

    /** True when this and Other turn things the same way, within Tolerance */
    [[nodiscard]] bool Equals(const FQuat& Other, float Tolerance = LMathLibrary::Tolerance) const;

    /** Exact comparison of the four numbers. Use Equals to compare rotations */
    [[nodiscard]] constexpr bool operator==(const FQuat& Other) const = default;

public: // Variables
    /** The axis part, X */
    float X = 0.0f;

    /** The axis part, Y */
    float Y = 0.0f;

    /** The axis part, Z */
    float Z = 0.0f;

    /** The angle part */
    float W = 1.0f;
};

// Here, as they run for each entity, bone and corner
inline FQuat FQuat::operator*(const FQuat& Other) const
{
    return FQuat(
        W * Other.X + X * Other.W + Y * Other.Z - Z * Other.Y,
        W * Other.Y - X * Other.Z + Y * Other.W + Z * Other.X,
        W * Other.Z + X * Other.Y - Y * Other.X + Z * Other.W,
        W * Other.W - X * Other.X - Y * Other.Y - Z * Other.Z);
}

inline FVector FQuat::RotateVector(const FVector& Vector) const
{
    // V' = V + 2W(Q x V) + Q x (2(Q x V)), with Q the axis part
    const FVector Axis = FVector(X, Y, Z);
    const FVector Twice = FVector::CrossProduct(Axis, Vector) * 2.0f;
    return Vector + Twice * W + FVector::CrossProduct(Axis, Twice);
}

inline FQuat FQuat::GetNormalized() const
{
    const float SquaredLength = X * X + Y * Y + Z * Z + W * W;
    if (SquaredLength <= LMathLibrary::SmallNumber)
    {
        return Identity();
    }
    const float Scale = 1.0f / LMathLibrary::Sqrt(SquaredLength);
    return FQuat(X * Scale, Y * Scale, Z * Scale, W * Scale);
}
