#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/ComponentsTypes.h"

// A scene's 2D plane in the 3D world, with its axes, depth and angle conventions
struct FScenePlane final
{
public: // Functions
    /** The plane of World's scene: that of its settings, or that of a 3D scene without settings */
    [[nodiscard]] static FScenePlane Of(class MWorld& World);

    /** The 2D position of a world location */
    [[nodiscard]] constexpr FVector2 ToPlane(const FVector& Location) const
    {
        return Plane == EScenePlane::Side ? FVector2(Location.Y, Location.Z) : FVector2(Location.Y, Location.X);
    }

    /** The world location of a 2D position, at Depth */
    [[nodiscard]] constexpr FVector FromPlane(FVector2 Position, float Depth = 0.0f) const
    {
        return Plane == EScenePlane::Side ? FVector(Depth, Position.X, Position.Y) : FVector(Position.Y, Position.X, Depth);
    }

    /** How far a world location lies off the plane */
    [[nodiscard]] constexpr float GetDepth(const FVector& Location) const { return Plane == EScenePlane::Side ? Location.X : Location.Z; }

    /** The 2D angle that a rotation faces */
    [[nodiscard]] float ToPlaneAngle(const FQuat& Rotation) const
    {
        if (Plane == EScenePlane::Side)
        {
            const FVector Right = Rotation.RotateVector(FVector::Right());
            return LMathLibrary::Atan2(Right.Z, Right.Y);
        }
        const FVector Forward = Rotation.RotateVector(FVector::Forward());
        return LMathLibrary::Atan2(Forward.X, Forward.Y);
    }

    /** The rotation that faces the 2D angle Radians */
    [[nodiscard]] FQuat FromPlaneAngle(float Radians) const
    {
        return Plane == EScenePlane::Side ? FQuat::FromAxisAngle(FVector::Forward(), Radians) : FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::Pi * 0.5f - Radians);
    }

    [[nodiscard]] constexpr bool operator==(const FScenePlane& Other) const = default;

public: // Variables
    /** Which plane */
    EScenePlane Plane = EScenePlane::TopDown;

    /** True in a 2D scene, where everything happens on the plane; false in a 3D scene, which only has 2D parts on it */
    bool bFlat = false;
};
