#pragma once

#include "CoreMinimal.h"
#include "Logging/Library/FLog.h"

// The Output Log panel's lines, through its filters
struct FLogView final
{
    /** The lines that pass the filters, oldest first */
    TArray<FLogLine> Shown;

    /** How many lines are kept in all */
    int32 Total = 0;
};

// The Output Log's filters. Only the FOutputLog library writes it
struct FOutputLogData final
{
    /** The text filter */
    FString Filter;

    /** The level filter: 0 all, 1 warnings and errors, 2 errors */
    int32 LevelFilter = 0;
};
