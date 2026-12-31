#pragma once

#include "Core/CoreMinimal.h"

// The suns and skies that a world holds, of which only the brightest light the scene
struct FFoundLights final
{
    /** True when the world has an active sun, sky light or sky, whose light falls alike on all sprites of a 2D scene */
    bool bAny = false;

    /** The suns that shine */
    int32 SunCount = 0;

    /** The active sky lights */
    int32 SkyCount = 0;
};
