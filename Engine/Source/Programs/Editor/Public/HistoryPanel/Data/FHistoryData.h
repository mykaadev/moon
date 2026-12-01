#pragma once

#include "CoreMinimal.h"

// A transaction as the History panel shows it
struct FHistoryRowView final
{
    /** When it was made, which also names it */
    double Time = 0.0;

    /** Its title, who made it, and how many commands it ran and when */
    FString Title{};
    FStringView Source{};
    bool bConsole = false;
    FString Detail{};

    /** True when it was undone, so it is faded and struck through */
    bool bUndone = false;

    /** True when it shows its command lines, which are these */
    bool bExpanded = false;
    TArray<FString> Commands{};

    /** True when the line that marks where the world is now goes under it */
    bool bHereBelow = false;
};

// The History panel's state: the one source of truth for the tool, which only its library reads and writes
struct FHistoryData final
{
    /** The transactions that show their commands, by when they were made */
    TArray<double> Expanded{};
};
