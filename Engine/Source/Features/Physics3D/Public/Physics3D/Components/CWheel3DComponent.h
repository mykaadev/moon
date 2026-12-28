#pragma once

#include "Core/CoreMinimal.h"

// Makes a dynamic Body 3D the wheel of its parent's body, such as a rover's
struct MSTRUCT(DisplayName("Wheel 3D")) CWheel3DComponent final
{
    /** How fast the motor turns the wheel, in degrees per second; a positive speed rolls it forward */
    MPROPERTY(
        EditAnywhere, Units("\xC2\xB0/s"), Tooltip("In degrees per second; positive rolls the wheel forward. Gameplay sets it to drive"))
    float MotorSpeed = 0.0f;

    /** The most the motor can push to reach its speed, in newton meters; 0 turns freely */
    MPROPERTY(EditAnywhere, Units("N m"), ClampMin(0.0f),
        Tooltip("In newton meters; 0 lets the wheel turn freely. With a motor speed of 0, it brakes. Gameplay may "
                "change it every step"))
    float MaxMotorTorque = 0.0f;

    /** True for a wheel that steers */
    MPROPERTY(EditAnywhere)
    bool bSteering = false;

    /** Where the wheel steers to, in degrees about the parent's up axis; positive turns it right */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"), EditCondition("bSteering"), Tooltip("In degrees; positive turns it right. Gameplay sets it to steer"))
    float SteeringAngle = 0.0f;

    /** The furthest the wheel steers either way, in degrees */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"), EditCondition("bSteering"), ClampMin(0.0f), ClampMax(90.0f))
    float MaxSteeringAngle = 35.0f;

    /** How quickly the wheel turns to its steering angle, in times per second */
    MPROPERTY(EditAnywhere, Advanced, Units("Hz"), EditCondition("bSteering"), ClampMin(0.1f))
    float SteeringFrequency = 5.0f;

    /** The most the steering can push, in newton meters */
    MPROPERTY(EditAnywhere, Advanced, Units("N m"), EditCondition("bSteering"), ClampMin(0.0f))
    float MaxSteeringTorque = 500.0f;

    /** How fast the suspension springs back, in times per second; 0 holds the wheel rigidly */
    MPROPERTY(EditAnywhere, Units("Hz"), ClampMin(0.0f))
    float SuspensionFrequency = 4.0f;

    /** How quickly the suspension stops bouncing: 0 bounces on, 1 settles without a bounce */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f))
    float SuspensionDamping = 0.7f;

    /** How far the wheel can move up or down from where it is placed, in centimeters */
    MPROPERTY(EditAnywhere, Units("cm"), ClampMin(0.0f))
    float SuspensionTravel = 20.0f;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const CWheel3DComponent& Other) const = default;
};
