#pragma once

#include "CoreMinimal.h"
#include "Logging/Library/FLog.h"

// The Output Log's kept lines, through its filters
struct FOutputLogView final
{
    /** The lines that pass the filters, oldest first */
    TArray<FLogLine> Shown;

    /** How many lines are kept in all */
    int32 Total = 0;
};
