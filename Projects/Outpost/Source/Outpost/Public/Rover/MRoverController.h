#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Rover/RoverTypes.h"
#include "World/MBehavior.h"

// Drives a rover on the Wheel 3D entities under it: the motors push, the brakes and the
// handbrake hold the wheels, and the front and rear pairs steer opposite ways so the rover turns
// tightly. It reads the player's actions, or controls that it is given
//
//     MRoverController* const Rover = RoverEntity.FindBehavior<MRoverController>();
//     Rover->SetControls({.Throttle = 1.0f, .Steer = -0.3f});
class MRoverController final : public MBehavior
{
public: // Functions
    /** Finds the wheels, the physics and the player's actions */
    void OnSetup() override;

    /** Reads the controls, then sets each wheel's motor and steering */
    void OnFixedUpdate(float FixedDeltaTime) override;

    /** Drives with Controls from the next step on, instead of the player's actions */
    void SetControls(const FRoverControls& InControls);

    /** Lets the player's actions drive the rover, or stops them */
    void SetReadsInput(bool bInReadsInput) { bReadsInput = bInReadsInput; }

    /** Puts the rover back on its wheels at the next step, a little above where it is, facing where it faces */
    void RequestReset() { bResetRequested = true; }

    /** The controls of the last step */
    [[nodiscard]] const FRoverControls& GetControls() const { return Controls; }

    /** Speed along the rover's forward axis, in centimeters per second; below 0 while it reverses */
    [[nodiscard]] float GetForwardSpeed() const;

    /** The fastest the motors drive forward, in centimeters per second */
    [[nodiscard]] float GetTopSpeed() const { return TopSpeed; }

    /** The wheels that the rover drives */
    [[nodiscard]] int32 GetWheelCount() const { return Wheels.Num(); }

private: // Types
    /** A wheel, and how it sits on the rover */
    struct FWheel
    {
        /** The wheel's entity */
        MEntity Entity;

        /** Its transform under the rover when the rover was set up */
        FTransform Rest;

        /** The wheel's speed in degrees per second for each centimeter per second of the rover */
        float DegreesPerCentimeter = 0.0f;

        /** 1 for a front wheel that steers, -1 for a rear one, which steers the other way, 0 for none */
        float SteeringSign = 0.0f;
    };

private:
    /** Sets each wheel's motor speed, motor torque and steering from the controls */
    void Drive(float FixedDeltaTime);

    /** Turns the steering toward the controls' over FixedDeltaTime, less far the faster the rover goes at Speed */
    void UpdateSteering(float Speed, float FixedDeltaTime);

    /** Sets each wheel's motor to the speed of its own arc in the turn, as the rover's middle runs at WheelSpeed, with
     *  Torque, and its steering */
    void SetWheels(float WheelSpeed, float Torque);

    /** Stands the rover upright, lifted, with its wheels where they were placed, and stops it */
    void ResetUpright();

    /** Stops the body of Entity, when it has one, moving and turning */
    static void StopBody(MEntity Entity);

private: // Variables
    /** The fastest the motors drive forward, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Drive"), ClampMin(1.0f))
    float TopSpeed = 500.0f;

    /** The fastest the motors drive backward, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Drive"), ClampMin(1.0f))
    float ReverseSpeed = 200.0f;

    /** How hard each motor pushes toward its speed, in newton meters */
    MPROPERTY(EditAnywhere, Category("Drive"), ClampMin(0.0f))
    float DriveTorque = 60.0f;

    /** How hard each wheel brakes at full brake, in newton meters */
    MPROPERTY(EditAnywhere, Category("Drive"), ClampMin(0.0f))
    float BrakeTorque = 90.0f;

    /** How hard each wheel holds with the handbrake on, in newton meters */
    MPROPERTY(EditAnywhere, Category("Drive"), ClampMin(0.0f))
    float HandbrakeTorque = 250.0f;

    /** How hard each wheel slows by itself without throttle, in newton meters */
    MPROPERTY(EditAnywhere, Category("Drive"), ClampMin(0.0f))
    float RollingTorque = 3.0f;

    /** Forward speed above which pulling back brakes instead of reversing, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Drive"), ClampMin(0.0f))
    float ReverseBelowSpeed = 60.0f;

    /** The furthest the wheels steer when the rover stands still, in degrees */
    MPROPERTY(EditAnywhere, Category("Steering"), ClampMin(0.0f), ClampMax(45.0f))
    float MaxSteeringAngle = 28.0f;

    /** The share of the steering that is left at top speed, from 0 to 1 */
    MPROPERTY(EditAnywhere, Category("Steering"), ClampMin(0.0f), ClampMax(1.0f))
    float SteeringAtTopSpeed = 0.35f;

    /** How fast the wheels turn to where they are steered, in degrees per second */
    MPROPERTY(EditAnywhere, Category("Steering"), ClampMin(1.0f))
    float SteeringRate = 90.0f;

    /** How far a reset lifts the rover before it drops back onto its wheels, in centimeters */
    MPROPERTY(EditAnywhere, Category("Reset"), ClampMin(0.0f))
    float ResetLift = 80.0f;

    /** What the rover is asked to do in the next step */
    MPROPERTY(VisibleAnywhere)
    FRoverControls Controls{};

    /** The wheels, in the order they hang under the rover */
    TArray<FWheel> Wheels;

    /** The player's input, or null in a world without it */
    class MInput* Input = nullptr;

    /** The player's action that drives forward and backward */
    FInputActionId ThrottleAction;

    /** The player's action that steers */
    FInputActionId SteerAction;

    /** The player's action that holds the handbrake */
    FInputActionId HandbrakeAction;

    /** Where the wheels are steered now, in degrees; positive turns the front right */
    float SteeringAngle = 0.0f;

    /** How far the steering axles are from the middle of the rover, in centimeters: the farthest steering wheel's */
    float SteeringReach = 0.0f;

    /** True while the player's actions drive the rover */
    bool bReadsInput = true;

    /** True when a reset waits for the next step */
    bool bResetRequested = false;
};
