#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// The ids of the application's developer panels. Layout files save them, so they never change
struct FApplicationPanels final
{
    /** The Stats panel, the frame's timings and counters */
    static constexpr FName Stats{"Debug.Stats"};

    /** The Output Log, the log's lines */
    static constexpr FName Output{"Debug.Output"};

    /** The Console Variables panel, the settings the console changes */
    static constexpr FName ConsoleVariables{"Debug.ConsoleVariables"};

    /** The Input Monitor, the keys, buttons and actions as they change */
    static constexpr FName Input{"Debug.Input"};

    /** The Insights panel, the recorded frames and their zones */
    static constexpr FName Insights{"Debug.Insights"};
};
