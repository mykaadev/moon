#pragma once

#include "Core/CoreMinimal.h"
#include "Physics3D/Types/Physics3DTypes.h"

// Makes an entity a 3D physics body that moves at its velocity
struct MSTRUCT(DisplayName("Body 3D")) CBody3DComponent final
{
    /** How the body moves */
    MPROPERTY(EditAnywhere,
        Tooltip("Static never moves, Kinematic moves at its velocity and pushes others, Dynamic also falls and bounces "
                "off what it touches"))
    EBody3DType Type = EBody3DType::Dynamic;

    /** The velocity, in centimeters per second */
    MPROPERTY(EditAnywhere, Units("cm/s"), EditCondition("Type == Kinematic | Dynamic"), Tooltip("In cm/s. Gameplay sets it to steer the body"))
    FVector Velocity;

    /** How fast the body turns about the world's X, Y and Z axes, in degrees per second */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0/s"), EditCondition("Type == Kinematic | Dynamic"),
        Tooltip("In degrees per second about the world's X, Y and Z axes. About Z, a positive speed turns forward "
                "toward right"))
    FVector AngularVelocity;

    /** How fast the velocity fades on its own, per second: 0 keeps it */
    MPROPERTY(EditAnywhere, Advanced, EditCondition("Type == Kinematic | Dynamic"), ClampMin(0.0f))
    float LinearDamping = 0.0f;

    /** How fast the turning fades on its own, per second: 0 keeps it */
    MPROPERTY(EditAnywhere, Advanced, EditCondition("Type == Kinematic | Dynamic"), ClampMin(0.0f))
    float AngularDamping = 0.0f;

    /** How strongly the scene's gravity pulls a dynamic body: 1 fully, 0 not at all */
    MPROPERTY(EditAnywhere, EditCondition("Type == Dynamic"))
    float GravityScale = 1.0f;

    /** True for a body that never turns from what it touches; gameplay can still turn it */
    MPROPERTY(EditAnywhere, EditCondition("Type == Dynamic"), Tooltip("Touching other bodies never turns it; its angular velocity still does"))
    bool bFixedRotation = false;

    /** True for a small, fast body that must not pass through other moving bodies; costs more */
    MPROPERTY(EditAnywhere, Advanced, EditCondition("Type == Dynamic"), Tooltip("Also stops at fast moving bodies, not only at static ones; costs more"))
    bool bBullet = false;
};
