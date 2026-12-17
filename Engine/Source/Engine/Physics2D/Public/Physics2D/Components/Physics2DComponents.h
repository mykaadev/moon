#pragma once

#include "CoreMinimal.h"
#include "Physics2D/Physics2DTypes.h"
#include "Reflection/PropertyMarkers.h"
#include "World/TBehaviorEvent.h"

// What happens to an entity's body, for behaviors to bind to. Never saved
struct FBody2DEvents final
{
    /** Fires after the physics step in which the body began to touch another, or a body went into it as a sensor, or it went into a sensor */
    TBehaviorEvent<const FTouch2D&> OnTouchBegin;

    /** Fires after the physics step in which the body stopped touching Other, or left it */
    TBehaviorEvent<MEntity> OnTouchEnd;
};

// The 2D physics' settings for one scene
struct MSTRUCT(DisplayName("Physics 2D")) FPhysics2DSettings final
{
    /** What pulls every dynamic Body 2D, in centimeters per second squared on the 2D plane: x to the right, y up */
    MPROPERTY(EditAnywhere,
        Tooltip("Pulls every dynamic body, in cm/s\xC2\xB2 on the 2D plane: x to the right, y up. Zero for a top-down "
                "scene; about (0, -980) for a side view"))
    FVector2 Gravity;
};

// Makes an entity a body of the 2D physics: it moves at its velocity, and with a Collider 2D,
// it touches other bodies. The physics reads where the body is from the entity's transform,
// and writes it back after each step, with the velocity. Gameplay steers a body by setting
// its velocity, and moves it at once by setting its transform. A body under a parent moves
// in the world, and its local transform follows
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

// The shape that a 2D body touches with. On an entity without a Body 2D, the collider is a
// static body of its own, such as a wall. A sensor touches nothing: it only notices what is
// inside it, such as a pickup or a trigger zone
struct MSTRUCT(DisplayName("Collider 2D")) FCollider2DComponent final
{
    /** The shape */
    MPROPERTY(EditAnywhere)
    ECollider2DShape Shape = ECollider2DShape::Circle;

    /** The radius of a circle, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Circle"))
    float Radius = 50.0f;

    /** The size of a box, in centimeters, as a sprite's: X along the entity's facing, Y across it. An entity that is not turned faces up on a top-down scene */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Box"))
    FVector2 Size = FVector2(100.0f, 100.0f);

    /** Where the shape's center is, from the entity, in centimeters: X along the entity's facing, Y to its left; it turns with the entity */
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
