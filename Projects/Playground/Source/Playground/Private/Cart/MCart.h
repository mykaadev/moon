#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// A cart that the player can drive. Put it on an entity with a Seat, a Body 3D and a Collider 3D, with one child for each
// wheel that has a Body 3D, a Collider 3D and a Wheel 3D. The action Move drives. Without a driver it brakes, so it stays
// where it is
class MCart final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End MBehavior

    /** Drives until the next call: InThrottle from -1, back, to 1, forward, and InSteer from -1, left, to 1, right */
    void Drive(float InThrottle, float InSteer);

private: // Variables
    /** How fast the wheels turn at full throttle, in degrees per second */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("\xC2\xB0/s"))
    float WheelSpeed = 1500.0f;

    /** How hard each wheel drives, in newton meters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("N\xC2\xB7m"))
    float DriveTorque = 150.0f;

    /** How hard each wheel brakes when nobody presses the throttle, in newton meters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("N\xC2\xB7m"))
    float BrakeTorque = 80.0f;

    /** How far the wheels steer, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(45.0f), Units("\xC2\xB0"))
    float SteeringAngle = 28.0f;

    /** The player's input, owned by the session; null in a world without it */
    class MInput* Input = nullptr;

    /** Lets the driver in and out; null when the entity has none */
    class MSeat* Seat = nullptr;

    /** Drives */
    FInputActionId MoveAction;

    /** How much it drives, from -1, back, to 1, forward */
    float Throttle = 0.0f;

    /** How much it steers, from -1, left, to 1, right */
    float Steer = 0.0f;
};
