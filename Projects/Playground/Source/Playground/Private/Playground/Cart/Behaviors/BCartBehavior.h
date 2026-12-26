#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"

// A cart the player can drive; needs a Seat, a Body 3D, a Collider 3D and wheel children
class BCartBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End BBehavior

    /** Drives until the next call: InThrottle from -1 to 1 and InSteer from -1 to 1 */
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
    class SInputSubsystem* Input = nullptr;

    /** Lets the driver in and out; null when the entity has none */
    class BSeatBehavior* Seat = nullptr;

    /** Drives */
    FInputActionId MoveAction;

    /** How much it drives, from -1, back, to 1, forward */
    float Throttle = 0.0f;

    /** How much it steers, from -1, left, to 1, right */
    float Steer = 0.0f;
};
