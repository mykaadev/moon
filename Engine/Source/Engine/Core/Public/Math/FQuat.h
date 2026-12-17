#pragma once

#include "Math/FRotator.h"
#include "Math/FVector.h"

// A rotation as a unit quaternion, for runtime code: it composes, rotates vectors and
// blends without the gimbal problems of angles. People author rotations as FRotator
struct FQuat final
{
public: // Functions
    /** No rotation */
    [[nodiscard]] static constexpr FQuat Identity() { return FQuat(0.0f, 0.0f, 0.0f, 1.0f); }

    /** A rotation of Radians about Axis, which must have length 1. About Up, a positive angle turns Forward toward Right */
    [[nodiscard]] static FQuat FromAxisAngle(const FVector& Axis, float Radians);

    /** The rotation that turns the X, Y and Z axes onto the unit axes X, Y and Z, which are square to each other */
    [[nodiscard]] static FQuat FromAxes(const FVector& X, const FVector& Y, const FVector& Z);

    /** The shortest rotation that turns From onto To; both have length 1. Opposite vectors give half a turn about an axis across From */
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
    [[nodiscard]] bool Equals(const FQuat& Other, float Tolerance = FMath::Tolerance) const;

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
