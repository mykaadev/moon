#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Types/Physics2DTypes.h"

// Makes an entity a 2D physics body that moves at its velocity
struct MSTRUCT(DisplayName("Body 2D")) CBody2DComponent final
{
    /** How the body moves */
    MPROPERTY(EditAnywhere,
        Tooltip("Static never moves, Kinematic moves at its velocity and pushes others, Dynamic also bounces off what "
                "it touches"))
    EBody2DType Type = EBody2DType::Dynamic;

    /** The velocity, in centimeters per second on the 2D plane: x to the right, y up */
    MPROPERTY(
        EditAnywhere, Units("cm/s"), EditCondition("Type == Kinematic | Dynamic"), Tooltip("In cm/s on the 2D plane: x to the right, y up. Gameplay sets it to steer the body"))
    FVector2 Velocity;

    /** How fast the body turns, in degrees per second, counterclockwise */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0/s"), EditCondition("Type == Kinematic | Dynamic"), Tooltip("In degrees per second, counterclockwise"))
    float AngularVelocity = 0.0f;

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

    /** True for a small, fast body that must not pass through thin walls; it costs more */
    MPROPERTY(EditAnywhere, Advanced, EditCondition("Type == Dynamic"), Tooltip("For small, fast bodies that must not pass through thin walls; costs more"))
    bool bBullet = false;

    /** True when every setting is the same */
    [[nodiscard]] bool operator==(const CBody2DComponent& Other) const = default;
};
