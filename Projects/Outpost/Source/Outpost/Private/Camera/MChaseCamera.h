#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// A camera that follows a vehicle from behind and above: it swings round to the vehicle's heading
// with a lag, keeps its eye out of the ground and walls by casting a ball from the vehicle to it,
// and looks at a point above the vehicle. It moves in the fixed step, after the physics, so the
// picture blends between steps as smoothly as the vehicle does
class MChaseCamera final : public MBehavior
{
public: // Functions
    /** Constructor */
    MChaseCamera();

    /** Finds the physics, for the collision casts */
    void OnSetup() override;

    /** Jumps to its place behind the target when it starts following again */
    void OnEnable() override;

    /** Moves the eye toward its place behind the target, out of what is in the way, and looks at the target */
    void OnFixedUpdate(float FixedDeltaTime) override;

    /** Follows Target from the next step, jumping straight to its place behind it */
    void Follow(MEntity InTarget);

    /** The entity it follows */
    [[nodiscard]] MEntity GetTarget() const { return Target; }

private:
    /** The point above the target that the camera looks at, in centimeters */
    [[nodiscard]] FVector GetLookPoint(const FTransform& TargetTransform) const;

    /** Moves the camera to Eye, looking at LookPoint */
    void Place(const FVector& Eye, const FVector& LookPoint);

private: // Variables
    /** How far behind the target the eye stays, in centimeters */
    MPROPERTY(EditAnywhere, Category("Framing"), ClampMin(100.0f))
    float Distance = 950.0f;

    /** How high above the target the eye stays, in centimeters */
    MPROPERTY(EditAnywhere, Category("Framing"), ClampMin(0.0f))
    float Height = 380.0f;

    /** How high above the target's origin the camera looks, in centimeters */
    MPROPERTY(EditAnywhere, Category("Framing"), ClampMin(0.0f))
    float LookHeight = 160.0f;

    /** How fast the eye catches up with its place, per second: higher is stiffer */
    MPROPERTY(EditAnywhere, Category("Lag"), ClampMin(0.1f))
    float FollowRate = 5.0f;

    /** How fast the eye swings round to the target's heading, per second */
    MPROPERTY(EditAnywhere, Category("Lag"), ClampMin(0.1f))
    float SwingRate = 2.5f;

    /** The radius of the ball cast from the target to the eye, which keeps the eye off walls and the ground, in centimeters */
    MPROPERTY(EditAnywhere, Category("Collision"), ClampMin(1.0f))
    float CollisionRadius = 35.0f;

    /** How high above the target's origin the collision cast starts, above its own wheels, in centimeters */
    MPROPERTY(EditAnywhere, Category("Collision"), ClampMin(0.0f))
    float CastStartHeight = 280.0f;

    /** The vehicle it follows */
    MEntity Target{};

    /** The 3D physics, or null in a world without it */
    const class MPhysics3D* Physics = nullptr;

    /** Where the eye would be with nothing in the way, in centimeters */
    FVector FreeEye{};

    /** The heading the eye swings toward, in degrees about up */
    float Yaw = 0.0f;

    /** True when the next step jumps to the place instead of moving toward it */
    bool bJump = true;
};
