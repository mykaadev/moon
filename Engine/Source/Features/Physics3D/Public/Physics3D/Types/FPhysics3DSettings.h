#pragma once

#include "Core/CoreMinimal.h"

// The 3D physics' settings for one scene
struct MSTRUCT(DisplayName("Physics 3D")) FPhysics3DSettings final
{
    /** What pulls every dynamic Body 3D, in centimeters per second squared */
    MPROPERTY(EditAnywhere, Units("cm/s\xC2\xB2"),
        Tooltip("Pulls every dynamic body, in cm/s\xC2\xB2: (0, 0, -980) on Earth, (0, 0, -162) on the Moon, zero in "
                "space"))
    FVector Gravity = FVector(0.0f, 0.0f, -980.0f);

    /** The fastest any body moves, in centimeters per second. A low limit keeps piles and joints calm */
    MPROPERTY(EditAnywhere, Advanced, Units("cm/s"), ClampMin(1.0f), Tooltip("The fastest any body moves, in cm/s. Raise it for a rocket"))
    float MaxSpeed = 40000.0f;
};
