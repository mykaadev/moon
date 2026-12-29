#pragma once

#include "Core/CoreMinimal.h"

// The 3D physics' settings for one scene
struct MSTRUCT(DisplayName("Physics 3D")) FPhysics3DSettings final
{
    /** The fastest any body moves, in centimeters per second. A low limit keeps piles and joints calm */
    MPROPERTY(EditAnywhere, Advanced, Units("cm/s"), ClampMin(1.0f), Tooltip("The fastest any body moves, in cm/s. Raise it for a rocket"))
    float MaxSpeed = 40000.0f;
};
