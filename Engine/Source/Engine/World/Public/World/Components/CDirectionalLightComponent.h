#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/ComponentsTypes.h"

// Far-away light from one direction, as sunlight does
struct CDirectionalLightComponent final
{
    /** How much light falls on a surface facing it, in lux */
    MPROPERTY(EditAnywhere, Units("lx"), ClampMin(0.0f))
    float Illuminance = 100000.0f;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** True to cast shadows */
    MPROPERTY(EditAnywhere, Category("Shadows"))
    bool bCastShadows = true;

    /** How its shadows are drawn */
    MPROPERTY(EditAnywhere, EditCondition("bCastShadows"), Category("Shadows"))
    FShadowSettings Shadows;
};
