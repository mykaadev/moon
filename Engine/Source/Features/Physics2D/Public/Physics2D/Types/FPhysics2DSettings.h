#pragma once

#include "Core/CoreMinimal.h"

// The 2D physics' settings for one scene
struct MSTRUCT(DisplayName("Physics 2D")) FPhysics2DSettings final
{
    /** What pulls every dynamic Body 2D, in centimeters per second squared */
    MPROPERTY(EditAnywhere, Units("cm/s\xC2\xB2"),
        Tooltip("Pulls every dynamic body, in cm/s\xC2\xB2 on the 2D plane: x to the right, y up. Zero for a top-down "
                "scene; about (0, -980) for a side view"))
    FVector2 Gravity;
};
