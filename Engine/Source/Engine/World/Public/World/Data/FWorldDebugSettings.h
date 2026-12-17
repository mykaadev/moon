#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// The debug drawing settings, such as debug.Show. The session's debug drawing reads them as it
// starts and after each change
struct FWorldDebugSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "debug";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Debug";

    /** The full name of Show's setting, for the console */
    static constexpr FStringView ShowName = "debug.Show";

    /** The debug drawing categories that are on, separated by commas */
    MPROPERTY(Setting, Tooltip("The debug drawing that is on, such as colliders,contacts; the console's show switches it"))
    FString Show;
};
