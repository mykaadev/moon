#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// How the assets load, the settings assets.*. The loader reads them once, as it starts
struct FAssetSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "assets";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Assets";

    /** The full name of bReadCooked's setting, for the command line */
    static constexpr FStringView ReadCookedName = "assets.ReadCooked";

    /** True to read models from their cooked data when it is there; false reads their sources only */
    MPROPERTY(Setting, ReadAtStart, Tooltip("Read models from their cooked data when it is there; false reads their source files"))
    bool bReadCooked = true;
};
