#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/ComponentsTypes.h"

// Cone light from one point, as from a flashlight
struct CSpotLightComponent final
{
    /** How bright it is along its axis, in candela */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cd"))
    float Intensity = 100.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** How far it reaches, in centimeters; 0 to end where it falls to 1 lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("Where its light ends. 0 ends it where it falls to 1 lux: 10 m for 100 cd. A shorter range costs less to draw"))
    float Range = 0.0f;

    /** The angle from its axis inside which it shines fully, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(89.0f), Units("\xC2\xB0"))
    float InnerConeAngle = 20.0f;

    /** The angle from its axis where its light ends, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(89.0f), Units("\xC2\xB0"))
    float OuterConeAngle = 30.0f;

    /** How it shines in a 2D scene */
    MPROPERTY(EditAnywhere, DisplayName("In 2D Scenes"))
    FFlatLightSettings Flat;
};
