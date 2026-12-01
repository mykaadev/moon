#pragma once

#include "CoreMinimal.h"

// The top-down 2D setup: a scene on the world's XY plane, seen from above. A 2D position
// (x to the screen's right, y to its top) is the world point X = y, Y = x, and a 2D angle,
// counterclockwise from the screen's right, is the yaw 90 degrees minus that angle
class FTopDownPlane final
{
public: // Functions
    FTopDownPlane() = delete;

    /** The 2D position of a world location */
    [[nodiscard]] static constexpr FVector2 ToPlane(const FVector& Location) { return {Location.Y, Location.X}; }

    /** The world location of a 2D position, at height Z */
    [[nodiscard]] static constexpr FVector FromPlane(FVector2 Position, float Z = 0.0f) { return {Position.Y, Position.X, Z}; }

    /** The 2D angle, in radians counterclockwise from the screen's right, that a rotation faces */
    [[nodiscard]] static float ToPlaneAngle(const FQuat& Rotation)
    {
        const FVector Forward = Rotation.RotateVector(FVector::Forward());
        return FMath::Atan2(Forward.X, Forward.Y);
    }

    /** The rotation that faces the 2D angle Radians, counterclockwise from the screen's right */
    [[nodiscard]] static FQuat FromPlaneAngle(float Radians) { return FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f - Radians); }
};
