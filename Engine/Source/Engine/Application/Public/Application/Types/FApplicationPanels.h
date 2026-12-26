#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// The ids of the application's developer panels. Layout files save them, so they never change
struct FApplicationPanels final
{
    /** The Stats panel, the frame's timings and counters */
    static constexpr FName Stats = FName("Debug.Stats");

    /** The Output Log, the log's lines */
    static constexpr FName Output = FName("Debug.Output");

    /** The Console Variables panel, the settings the console changes */
    static constexpr FName ConsoleVariables = FName("Debug.ConsoleVariables");

    /** The Insights panel, the recorded frames and their zones */
    static constexpr FName Insights = FName("Debug.Insights");
};
