#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// The scatter's settings, such as scatter.Density. The scatter reads them each time it places
// its meshes
struct FScatterSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "scatter";

    /** Multiplies the density of every scatter */
    MPROPERTY(Setting, Tooltip("Multiplies every scatter's density, such as 5 for five times as many rocks"))
    float Density = 1.0f;
};
