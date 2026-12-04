#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// A free camera for taking pictures: while it is switched on, it flies where the player's photo
// actions steer it, from where the camera was, and turns to look around. Switched off, it leaves
// the camera alone
class MPhotoMode final : public MBehavior
{
public: // Functions
    /** Constructor */
    MPhotoMode();

    /** Finds the player's photo actions */
    void OnSetup() override;

    /** Takes the camera's heading and pitch, to fly on from where it is */
    void OnEnable() override;

    /** Flies and turns the camera from the photo actions */
    void OnFixedUpdate(float FixedDeltaTime) override;

private: // Variables
    /** Flying speed, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float FlySpeed = 900.0f;

    /** How many times faster it flies while Fast is held */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float FastMultiplier = 5.0f;

    /** How fast it turns at full look, in degrees per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float TurnRate = 80.0f;

    /** The player's input, or null in a world without it */
    class MInput* Input = nullptr;

    /** The photo actions */
    FInputActionId MoveAction;
    FInputActionId LiftAction;
    FInputActionId LookAction;
    FInputActionId FastAction;

    /** Where the camera looks, in degrees: up and down, and about up */
    float Pitch = 0.0f;
    float Yaw = 0.0f;
};
