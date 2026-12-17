#pragma once

#include "CoreMinimal.h"
#include "Physics2D/Physics2DTypes.h"
#include "Reflection/PropertyMarkers.h"
#include "World/TBehaviorEvent.h"

// What happens to an entity's body, for behaviors to bind to. Never saved
struct FBody2DEvents final
{
    /** Fires after the physics step in which the body began to touch another or a sensor */
    TBehaviorEvent<const FTouch2D&> OnTouchBegin;

    /** Fires after the physics step in which the body stopped touching Other, or left it */
    TBehaviorEvent<MEntity> OnTouchEnd;
};

// The 2D physics' settings for one scene
struct MSTRUCT(DisplayName("Physics 2D")) FPhysics2DSettings final
{
    /** What pulls every dynamic Body 2D, in centimeters per second squared */
    MPROPERTY(EditAnywhere,
        Tooltip("Pulls every dynamic body, in cm/s\xC2\xB2 on the 2D plane: x to the right, y up. Zero for a top-down "
                "scene; about (0, -980) for a side view"))
    FVector2 Gravity;
};

// Makes an entity a 2D physics body that moves at its velocity
struct MSTRUCT(DisplayName("Body 2D")) FBody2DComponent final
{
    /** How the body moves */
    MPROPERTY(EditAnywhere,
        Tooltip("Static never moves, Kinematic moves at its velocity and pushes others, Dynamic also bounces off what "
                "it touches"))
    EBody2DType Type = EBody2DType::Dynamic;

    /** The velocity, in centimeters per second on the 2D plane: x to the right, y up */
    MPROPERTY(
        EditAnywhere, Tooltip("In cm/s on the 2D plane: x to the right, y up. Gameplay sets it to steer the body"))
    FVector2 Velocity;

    /** How fast the body turns, in degrees per second, counterclockwise */
    MPROPERTY(EditAnywhere, Tooltip("In degrees per second, counterclockwise"))
    float AngularVelocity = 0.0f;

    /** How fast the velocity fades on its own, per second: 0 keeps it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float LinearDamping = 0.0f;

    /** How fast the turning fades on its own, per second: 0 keeps it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float AngularDamping = 0.0f;

    /** How strongly the scene's gravity pulls a dynamic body: 1 fully, 0 not at all */
    MPROPERTY(EditAnywhere)
    float GravityScale = 1.0f;

    /** True for a body that never turns from what it touches; gameplay can still turn it */
    MPROPERTY(EditAnywhere, Tooltip("Touching other bodies never turns it; its angular velocity still does"))
    bool bFixedRotation = false;

    /** True for a small, fast body that must not pass through thin walls; it costs more */
    MPROPERTY(EditAnywhere, Tooltip("For small, fast bodies that must not pass through thin walls; costs more"))
    bool bBullet = false;

    /** True when every setting is the same */
    [[nodiscard]] bool operator==(const FBody2DComponent& Other) const = default;
};

// The shape a 2D body touches with; alone it is a static body, a sensor only notices
struct MSTRUCT(DisplayName("Collider 2D")) FCollider2DComponent final
{
    /** The shape */
    MPROPERTY(EditAnywhere)
    ECollider2DShape Shape = ECollider2DShape::Circle;

    /** The radius of a circle, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Circle"))
    float Radius = 50.0f;

    /** The box size in centimeters: X along the entity's facing, Y across it */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Box"))
    FVector2 Size = FVector2(100.0f, 100.0f);

    /** Where the shape's center is from the entity, in centimeters; it turns with the entity */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector2 Offset;

    /** How heavy the shape is for its size; a dynamic body's mass comes from it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Density = 1.0f;

    /** How much the shape grips what it slides on: 0 is ice */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Friction = 0.6f;

    /** How much speed a bounce keeps: 0 stops dead, 1 keeps it all. Of two shapes, the bouncier wins */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Restitution = 0.0f;

    /** True for a sensor, which touches nothing and only notices the bodies inside it */
    MPROPERTY(EditAnywhere, Tooltip("Touches nothing; it only notices the bodies inside it"))
    bool bSensor = false;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FCollider2DComponent& Other) const = default;
};
