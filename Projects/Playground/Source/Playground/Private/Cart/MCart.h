#pragma once

#include "Audio/AudioTypes.h"
#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// A cart that the player can drive. Put it on an entity with a Body 3D and a Collider 3D, with one child for each
// wheel that has a Body 3D, a Collider 3D and a Wheel 3D. The action Use gets the player in and out, and Move drives.
// Without a driver it brakes, so it stays where it is
class MCart final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnDisable() override;
    //~ End MBehavior

    /** Puts Player in the cart: its entity goes off, and the camera follows the cart */
    void Enter(MEntity Player);

    /** Puts the driver beside the cart again */
    void Leave();

    /** Drives until the next call: InThrottle from -1, back, to 1, forward, and InSteer from -1, left, to 1, right */
    void Drive(float InThrottle, float InSteer);

    /** True while someone drives it */
    [[nodiscard]] bool HasDriver() const { return Driver.IsValid(); }

private: // Functions
    /** The player when it is near enough to get in, or an invalid handle */
    [[nodiscard]] MEntity FindNearPlayer() const;

    /** Shows Text on the screen instead of the last one; empty for none */
    void ShowHint(FStringView Text);

    /** Lets the camera follow Target, or the player when it is invalid */
    void SetCameraTarget(MEntity Target) const;

private: // Variables
    /** How near the player must be to get in, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float EnterDistance = 300.0f;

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

    /** Plays while someone drives */
    MPROPERTY(EditAnywhere)
    FSoundCue EngineSound{};

    /** The player's input, owned by the session; null in a world without it */
    class MInput* Input = nullptr;

    /** Plays the sound of the engine; null in a world without sounds */
    class MSoundPlayer* Sounds = nullptr;

    /** Gets in and out */
    FInputActionId UseAction;

    /** Drives */
    FInputActionId MoveAction;

    /** The player in the cart; invalid for none */
    MEntity Driver;

    /** The hint that it shows now; empty for none */
    FString Hint;

    /** The sound of the engine while it plays */
    FSoundHandle EngineLoop;

    /** How much it drives, from -1, back, to 1, forward */
    float Throttle = 0.0f;

    /** How much it steers, from -1, left, to 1, right */
    float Steer = 0.0f;
};
