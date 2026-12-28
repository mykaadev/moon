#pragma once

#include "Core/CoreMinimal.h"
#include "Physics3D/Types/Physics3DTypes.h"
#include "World/Types/FEntityRef.h"

// Joins the entity's Body 3D to another body where the entity is, fixed or on a hinge
struct MSTRUCT(DisplayName("Joint 3D")) CJoint3DComponent final
{
    /** How the joint holds the two bodies */
    MPROPERTY(EditAnywhere)
    EJoint3DType Type = EJoint3DType::Hinge;

    /** The entity whose body the joint holds on to; empty for the parent's body, or the world */
    MPROPERTY(EditAnywhere, Tooltip("Empty for the parent's body, or the world when the parent has none"))
    FEntityRef Other;

    /** The axis a hinge turns about, through the entity, along its forward, right and up axes */
    MPROPERTY(EditAnywhere, EditCondition("Type == Hinge"),
        Tooltip("Along the entity's forward (X), right (Y) and up (Z) axes"))
    FVector Axis = FVector::Up();

    /** True for a hinge that turns only between LowerAngle and UpperAngle */
    MPROPERTY(EditAnywhere, EditCondition("Type == Hinge"))
    bool bLimited = false;

    /** How far a limited hinge turns back from where it was placed, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(-178.0f), ClampMax(0.0f), Units("\xC2\xB0"), EditCondition("bLimited"))
    float LowerAngle = -45.0f;

    /** How far a limited hinge turns on from where it was placed, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(178.0f), Units("\xC2\xB0"), EditCondition("bLimited"))
    float UpperAngle = 45.0f;

    /** How fast the motor turns the body on the hinge, in degrees per second */
    MPROPERTY(EditAnywhere, Advanced, Units("\xC2\xB0/s"), EditCondition("Type == Hinge"),
        Tooltip("In degrees per second; about an Axis of Up, positive turns forward toward right. Gameplay sets it to "
                "drive the hinge"))
    float MotorSpeed = 0.0f;

    /** The most the motor can push to reach its speed, in newton meters; 0 turns freely */
    MPROPERTY(EditAnywhere, Advanced, Units("N m"), ClampMin(0.0f), EditCondition("Type == Hinge"),
        Tooltip("In newton meters; 0 lets the hinge turn freely. With a motor speed of 0, it holds"))
    float MaxMotorTorque = 0.0f;

    /** True when the two bodies still touch each other */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("The joined bodies touch each other too"))
    bool bCollideConnected = false;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const CJoint3DComponent& Other) const = default;
};
