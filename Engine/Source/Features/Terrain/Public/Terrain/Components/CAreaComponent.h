#pragma once

#include "Core/CoreMinimal.h"

// A flat area under a terrain that cuts away ground inside it
struct MSTRUCT(DisplayName("Area")) CAreaComponent final
{
    /** The radius of the circle, or half the strip's width, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 1000.0f;

    /** How far the strip goes along the entity's forward axis, in centimeters; 0 for a circle */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Length = 0.0f;
};
