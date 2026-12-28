#pragma once

#include "Core/CoreMinimal.h"

// A cloud layer in a Sky, moving along the entity's forward arrow; a scene has one
struct MSTRUCT(DisplayName("Clouds"), Tooltip("A layer of clouds in a Sky. They move along the entity's forward arrow while the game runs. Their height is counted from the entity's")) CCloudsComponent final
{
    /** How much of the sky they cover, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much of the sky they cover: 0 is clear, 1 is closed"))
    float Coverage = 0.4f;

    /** How high their flat bottoms are above the entity, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How high their flat bottoms are above the entity"))
    float Height = 150000.0f;

    /** How high the tallest get above their bottoms, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(10000.0f), Units("cm"), Tooltip("How high the tallest clouds get above their bottoms"))
    float Thickness = 150000.0f;

    /** How thick they are, as times the usual */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How much light they take: less than 1 is a thin veil, more is a dark storm"))
    float Density = 1.0f;

    /** How large each one is, as times the usual */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.1f), ClampMax(10.0f), Tooltip("How large each cloud is, as times the usual"))
    float Size = 1.0f;

    /** How fast they move along the entity's forward arrow, in centimeters per second */
    MPROPERTY(EditAnywhere, Units("cm/s"), Tooltip("How fast they move along the entity's forward arrow while the game runs. They stand still in the editor"))
    float Wind = 1000.0f;

    /** True to throw soft shadows on the level */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("Throws the soft shadows of the clouds on the level and into the fog"))
    bool bCastShadows = true;
};
