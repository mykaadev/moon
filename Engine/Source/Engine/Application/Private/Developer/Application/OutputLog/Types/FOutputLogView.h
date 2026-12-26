#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Logging/Libraries/LLogLibrary.h"

// The rows of the Output Log to draw, and how many there are
struct FOutputLogView final
{
    /** The lines to draw, oldest first */
    TArray<FLogLine> Lines;

    /** The row of each of Lines among those that pass the filters */
    TArray<int32> Rows;

    /** How many lines pass the filters */
    int32 Shown = 0;
};
