#pragma once

#include "Core/CoreMinimal.h"

// What the walls of the entity and its children do to sounds
struct MSTRUCT(DisplayName("Sound Surface"), Tooltip("What the colliders of this entity and its children do to sounds: a curtain swallows them, thin wood lets them through")) CSoundSurfaceComponent final
{
    /** How much of a sound it swallows; the rest comes back */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("How much of a sound it swallows: 0.02 is tiles, 0.15 wood, 0.6 a curtain. The rest bounces back"))
    float Absorbs = 0.12f;

    /** How much gets through */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("How much of a sound goes through 20 cm of it: 0.05 is concrete, 0.4 thin wood, 1 no wall for a sound"))
    float LetsThrough = 0.2f;
};
