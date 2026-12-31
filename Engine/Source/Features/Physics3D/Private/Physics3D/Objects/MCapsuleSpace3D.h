#pragma once

#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "World/Solids/Interfaces/ICapsuleSpace.h"

// What a standing capsule meets in the 3D physics
class MCapsuleSpace3D final : public ICapsuleSpace
{
public: // Functions
    /** Constructor. IgnoredBody is the capsule's own body, as a stored id; 0 for none */
    MCapsuleSpace3D(const class SPhysics3DSubsystem& InPhysics, b3WorldId InWorld, const FDoubleVector& InOrigin, uint64 InIgnoredBody,
        const struct FCharacterMove& Move);

    //~ Begin ICapsuleSpace
    void GatherPlanes(const FVector& Place, TArray<FCapsulePlane>& Out) const override;
    [[nodiscard]] float CastCapsule(const FVector& Place, const FVector& Delta) const override;
    [[nodiscard]] TOptional<FCapsuleHit> CastBall(const FVector& From, const FVector& Delta, float Radius) const override;
    //~ End ICapsuleSpace

private: // Variables
    /** The physics, which knows whose a shape is */
    const class SPhysics3DSubsystem& Physics;

    /** The physics world */
    b3WorldId World;

    /** Where the engine's origin is in the physics world, in meters */
    FDoubleVector Origin;

    /** The capsule's own body, as a stored id; 0 for none */
    uint64 IgnoredBody = 0;

    /** The capsule around its middle, in meters */
    b3Capsule Capsule = b3Capsule();

    /** The shapes on the layers that stop it */
    b3QueryFilter Filter = b3QueryFilter();
};
