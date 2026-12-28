#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Types/Physics2DTypes.h"

// The shape a 2D body touches with; alone it is a static body, a sensor only notices
struct MSTRUCT(DisplayName("Collider 2D")) CCollider2DComponent final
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
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f))
    float Density = 1.0f;

    /** How much the shape grips what it slides on: 0 is ice */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f))
    float Friction = 0.6f;

    /** How much speed a bounce keeps: 0 stops dead, 1 keeps it all. Of two shapes, the bouncier wins */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), ClampMax(1.0f))
    float Restitution = 0.0f;

    /** True for a sensor, which touches nothing and only notices the bodies inside it */
    MPROPERTY(EditAnywhere, Tooltip("Touches nothing; it only notices the bodies inside it"))
    bool bSensor = false;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const CCollider2DComponent& Other) const = default;
};
