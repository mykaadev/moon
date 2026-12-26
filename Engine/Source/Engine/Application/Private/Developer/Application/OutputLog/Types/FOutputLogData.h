#pragma once

#include "Application/OutputLog/Types/FOutputLogTallRow.h"
#include "Core/CoreMinimal.h"
#include "Core/Logging/Libraries/LLogLibrary.h"

// The Output Log's state: the newest log lines, the filters, and what passes them; only LOutputLogLibrary writes it
struct FOutputLogData final
{
    /** The most lines kept. Then a quarter of them goes at once, so that a line costs little: the oldest below a warning first */
    static constexpr int32 MaxLines = 20000;

    /** The kept lines, oldest first */
    TArray<FLogLine> Lines;

    /** The text filter */
    FString Filter;

    /** The level filter: 0 all, 1 warnings and errors, 2 errors */
    int32 LevelFilter = 0;

    /** The places in Lines of those that pass the filters: the rows of the panel, found again when lines go or a filter changes */
    TArray<int32> Shown;

    /** Those of Shown with a line break */
    TArray<FOutputLogTallRow> Tall;
};
