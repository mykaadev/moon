#pragma once

#include "Core/CoreMinimal.h"

// The wind over a level, along the entity's forward arrow; a scene has one
struct MSTRUCT(DisplayName("Wind"), Tooltip("The wind over the whole level. It blows along the entity's forward arrow, and moves every mesh whose material has a Bend or a Flutter")) CWindComponent final
{
    /** How fast it blows, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10000.0f), Units("cm/s"),
        Tooltip("How fast it blows: 200 moves leaves, 500 is a breeze, 1500 is strong, 3000 is a storm"))
    float Speed = 500.0f;

    /** How much of the speed comes and goes, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f),
        Tooltip("How much the speed comes and goes: 0 blows evenly, 1 goes from still air to twice the speed"))
    float Gusts = 0.5f;

    /** How large one gust is, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(100.0f), Units("cm"),
        Tooltip("How large one gust is on the ground. The gusts travel with the wind, so grass shows them as waves"))
    float GustSize = 2000.0f;
};
