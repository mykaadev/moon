#pragma once

#include "Physics2D/Libraries/LBox2DLibrary.h"
#include "World/Solids/Interfaces/ICapsuleSpace.h"

// What a standing capsule meets on the plane of a 2D scene. Seen from above it is a circle
class MCapsuleSpace2D final : public ICapsuleSpace
{
public: // Functions
    /** Constructor. IgnoredBody is the capsule's own body, as a stored id; 0 for none */
    MCapsuleSpace2D(const class SPhysics2DSubsystem& InPhysics, b2WorldId InWorld, const FScenePlane& InPlane, uint64 InIgnoredBody,
        const struct FCharacterMove& Move);

    //~ Begin ICapsuleSpace
    void GatherPlanes(const FVector& Place, TArray<FCapsulePlane>& Out) const override;
    [[nodiscard]] float CastCapsule(const FVector& Place, const FVector& Delta) const override;
    [[nodiscard]] TOptional<FCapsuleHit> CastBall(const FVector& From, const FVector& Delta, float Radius) const override;
    //~ End ICapsuleSpace

private: // Variables
    /** The physics, which knows whose a shape is */
    const class SPhysics2DSubsystem& Physics;

    /** The physics world */
    b2WorldId World;

    /** The scene's plane */
    FScenePlane Plane;

    /** The capsule's own body, as a stored id; 0 for none */
    uint64 IgnoredBody = 0;

    /** True when the capsule goes through what is one way, from above too */
    bool bDropsThrough = false;

    /** The capsule around its middle, in meters */
    b2Capsule Capsule = b2Capsule();
};
