#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/ComponentsTypes.h"

// Light from one point in all directions, as from a bare bulb
struct CPointLightComponent final
{
    /** How bright it is, in candela: about 70 for a 60 W bulb, 2000 for a street lamp */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cd"))
    float Intensity = 100.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** How far it reaches, in centimeters; 0 to end where it falls to 1 lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("Where its light ends. 0 ends it where it falls to 1 lux: 10 m for 100 cd. A shorter range costs less to draw"))
    float Range = 0.0f;

    /** How it shines in a 2D scene */
    MPROPERTY(EditAnywhere, DisplayName("In 2D Scenes"))
    FFlatLightSettings Flat;
};
