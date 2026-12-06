#pragma once

#include "Components/ComponentsTypes.h"
#include "CoreMinimal.h"

// A scene's 2D plane in the 3D world. Top-down: 2D x is world +Y, 2D y is world +X, depth is Z,
// and a 2D angle is where the entity's forward axis points. Side: 2D x is world +Y, 2D y is
// world +Z, depth is X, and a 2D angle is where the entity's right axis points. Angles are in
// radians, counterclockwise from the screen's right
struct FScenePlane final
{
public: // Functions
    /** The plane of World's scene: its settings' plane, or top-down without settings */
    [[nodiscard]] static FScenePlane Of(class MWorld& World);

    /** The 2D position of a world location */
    [[nodiscard]] constexpr FVector2 ToPlane(const FVector& Location) const
    {
        return Plane == EScenePlane::Side ? FVector2{Location.Y, Location.Z} : FVector2{Location.Y, Location.X};
    }

    /** The world location of a 2D position, at Depth */
    [[nodiscard]] constexpr FVector FromPlane(FVector2 Position, float Depth = 0.0f) const
    {
        return Plane == EScenePlane::Side ? FVector{Depth, Position.X, Position.Y} : FVector{Position.Y, Position.X, Depth};
    }

    /** How far a world location lies off the plane */
    [[nodiscard]] constexpr float GetDepth(const FVector& Location) const { return Plane == EScenePlane::Side ? Location.X : Location.Z; }

    /** The 2D angle that a rotation faces */
    [[nodiscard]] float ToPlaneAngle(const FQuat& Rotation) const
    {
        if (Plane == EScenePlane::Side)
        {
            const FVector Right = Rotation.RotateVector(FVector::Right());
            return FMath::Atan2(Right.Z, Right.Y);
        }
        const FVector Forward = Rotation.RotateVector(FVector::Forward());
        return FMath::Atan2(Forward.X, Forward.Y);
    }

    /** The rotation that faces the 2D angle Radians */
    [[nodiscard]] FQuat FromPlaneAngle(float Radians) const
    {
        return Plane == EScenePlane::Side ? FQuat::FromAxisAngle(FVector::Forward(), Radians) : FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f - Radians);
    }

    [[nodiscard]] constexpr bool operator==(const FScenePlane& Other) const = default;

public: // Variables
    /** Which plane */
    EScenePlane Plane = EScenePlane::TopDown;
};
