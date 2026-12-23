#pragma once

#include "CoreMinimal.h"

// A transaction as the History panel shows it
struct FHistoryRowView final
{
    /** When it was made, which also names it */
    double Time = 0.0;

    /** Its title */
    FString Title;

    /** Who made it */
    FStringView Source;

    /** True when the console made it */
    bool bConsole = false;

    /** How many commands it ran, and when */
    FString Detail;

    /** True when it was undone, so it is faded and struck through */
    bool bUndone = false;

    /** True when it shows its command lines */
    bool bExpanded = false;

    /** Its command lines, which the transaction holds */
    TArrayView<const FString> Commands;

    /** True when the line that marks where the world is now goes under it */
    bool bHereBelow = false;
};
