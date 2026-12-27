#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"
#include "World/Types/FScenePlane.h"

// Where an effect is, and which way its forward, right and up point. In a 2D scene right and up lie on its plane
struct FParticlePlace final
{
public: // Functions
    /** The place of Transform in a 3D scene */
    [[nodiscard]] static FParticlePlace Make(const FTransform& Transform);

    /** The place of Transform on the plane of a 2D scene: what goes up goes the way the entity faces */
    [[nodiscard]] static FParticlePlace MakeFlat(const FTransform& Transform, const FScenePlane& Plane);

    /** The point Local of the effect, in the world */
    [[nodiscard]] FVector ToWorld(const FVector& Local) const { return Location + DirectionToWorld(Local); }

    /** The way Local of the effect, in the world, as much longer as the effect is larger */
    [[nodiscard]] FVector DirectionToWorld(const FVector& Local) const { return Forward * Local.X + Right * Local.Y + Up * Local.Z; }

    /** The way World, as the effect sees it */
    [[nodiscard]] FVector DirectionToLocal(const FVector& World) const;

    /** The way that something which lies flat faces, of length 1: up, and in a 2D scene toward the camera, as there is no ground */
    [[nodiscard]] FVector GetFlatFacing() const { return (bFlat ? Forward * -1.0f : Up).GetSafeNormal(); }

    /** How much larger than usual the effect is */
    [[nodiscard]] float GetScale() const { return Scale; }

    [[nodiscard]] bool operator==(const FParticlePlace& Other) const = default;

public: // Variables
    /** Where it is */
    FVector Location;

    /** Its axes in the world, each as long as the effect is large along it */
    FVector Forward = FVector::Forward();
    FVector Right = FVector::Right();
    FVector Up = FVector::Up();

    /** The mean of its scales */
    float Scale = 1.0f;

    /** True in a 2D scene, where nothing goes along Forward */
    bool bFlat = false;
};
