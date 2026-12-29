#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FColor.h"

// Fog over a level, even below the entity's height and thinner above it; a scene has one. In a 2D scene it lies before what is behind the plane
struct MSTRUCT(DisplayName("Fog"), Tooltip("Fog over the whole level, lit by its sun and its sky. It is evenly thick below the entity's height and thins out above it. In a 2D scene, the farther a sprite is behind the plane, the more fog lies before it")) CFogComponent final
{
    /** How far you can see in it, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(100.0f), Units("cm"),
        Tooltip("How far you can see where the fog is thickest: 1000000 is haze, 100000 is mist, 10000 is thick fog"))
    float Visibility = 100000.0f;

    /** How fast it thins out above the entity, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(10.0f), Units("cm"),
        Tooltip("How fast the fog thins out above the entity: at this height a third is left, at three times it almost nothing"))
    float Height = 1000.0f;

    /** The color of the light it sends on */
    MPROPERTY(EditAnywhere, Tooltip("The color of the light that the fog sends on: white for water, gray for smoke, brown for dust. Alpha is ignored"))
    FColor Color = FColor::White();

    /** True to let the sun's shadows cut beams out of it, and the lights of a 2D scene glow in it */
    MPROPERTY(EditAnywhere, Tooltip("Lets the shadows of the sun cut beams out of the fog, as far as the shadow Distance of the Directional Light. Without it the fog in front of near objects is lit evenly. In a 2D scene, lets its lights glow in the fog, and their shadows"))
    bool bLightShafts = true;
};
