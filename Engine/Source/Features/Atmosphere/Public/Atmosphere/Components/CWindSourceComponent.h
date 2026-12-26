#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"

// Moving air at one place, such as a fan, a blast or the blades of a helicopter
struct MSTRUCT(DisplayName("Wind Source"), Tooltip("Moves the air around it, on top of the wind over the level. Use it for a fan, a blast or a helicopter")) CWindSourceComponent final
{
    /** The most that it moves the air, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10000.0f), Units("cm/s"),
        Tooltip("How fast the air moves in the middle: 500 is a breeze, 1500 is strong, 3000 is a storm"))
    float Speed = 1500.0f;

    /** How far it reaches, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How far it reaches. The air moves less the farther from the middle"))
    float Radius = 500.0f;

    /** Which way the air moves */
    MPROPERTY(EditAnywhere, Tooltip("Along the forward arrow, as from a fan. Outward from the middle, as from a blast. Around the up arrow, as in a whirl"))
    EWindFlow Flow = EWindFlow::Along;
};
