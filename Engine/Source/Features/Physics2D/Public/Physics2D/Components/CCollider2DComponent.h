#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Types/Physics2DTypes.h"

// The shape a 2D body touches with; alone it is a static body, a sensor only notices
struct MSTRUCT(DisplayName("Collider 2D")) CCollider2DComponent final
{
    /** The shape */
    MPROPERTY(EditAnywhere)
    ECollider2DShape Shape = ECollider2DShape::Circle;

    /** The radius of a circle, or of the ends of a capsule, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Circle | Capsule"))
    float Radius = 50.0f;

    /** The height of a capsule from end to end, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Capsule"))
    float Height = 180.0f;

    /** The box size in centimeters: X along the entity's facing, Y across it */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Box"))
    FVector2 Size = FVector2(100.0f, 100.0f);

    /** The corners of a polygon in centimeters, one after the other around it. It may bend inward, but not cross itself */
    MPROPERTY(EditAnywhere, Outline, Units("cm"), EditCondition("Shape == Polygon"),
        Tooltip("The corners, one after the other around it, at least three. In the viewport, drag them; Ctrl+click on a side adds one, Delete takes the selected one out"))
    TArray<FVector2> Points;

    /** Where the shape's center is from the entity, in centimeters; it turns with the entity. The points of a polygon say it themselves */
    MPROPERTY(EditAnywhere, Units("cm"), EditCondition("Shape == Circle | Capsule | Box"))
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

    /** True to stop only what comes from above in the picture, such as a platform that a character jumps up through */
    MPROPERTY(EditAnywhere, DisplayName("One Way"), EditCondition("!bSensor"),
        Tooltip("Stops only what comes from above in the picture, such as a platform that a character jumps up through"))
    bool bOneWay = false;

    /** How far the middles of a capsule's ends are from its center, in centimeters; 0 for a circle */
    [[nodiscard]] float GetHalfLine() const { return Shape == ECollider2DShape::Capsule ? LMathLibrary::Max(Height * 0.5f - Radius, 0.0f) : 0.0f; }

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const CCollider2DComponent& Other) const = default;
};
