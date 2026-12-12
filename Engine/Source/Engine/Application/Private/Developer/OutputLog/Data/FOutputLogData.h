#pragma once

#include "CoreMinimal.h"
#include "Logging/Library/FLog.h"

// The Output Log's state: the newest log lines and the filters. Only the FOutputLog library
// writes it
struct FOutputLogData final
{
    /** The most lines kept; the oldest go first */
    static constexpr int32 MaxLines = 2000;

    /** The kept lines, oldest first */
    TArray<FLogLine> Lines;

    /** The text filter */
    FString Filter;

    /** The level filter: 0 all, 1 warnings and errors, 2 errors */
    int32 LevelFilter = 0;
};
