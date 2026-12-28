#pragma once

#include "Core/CoreMinimal.h"

// Light from the whole sky above and the ground below; a scene uses one
struct CSkyLightComponent final
{
    /** How bright the sky is, in nits: about 5000 for a clear day, 0.001 for a night with no moon */
    MPROPERTY(EditAnywhere, Units("nits"), ClampMin(0.0f))
    float Luminance = 5000.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::FromHex(0xBBD4FF);

    /** The ground's color: how much of the sun's and the sky's light it sends back up */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("How much light the ground reflects; regolith about 12%, grass 20%, fresh snow 80%. Alpha is ignored"))
    FColor GroundColor = FColor::FromHex(0x6C6C6C);
};
