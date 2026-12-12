#pragma once

#include "CoreMinimal.h"
#include "Developer/OutputLog/Data/FOutputLogData.h"
#include "Developer/OutputLog/Data/FOutputLogView.h"

// The Output Log's work: keeping the newest lines, filtering them and clearing them
class FOutputLog final
{
public: // Functions
    FOutputLog() = delete;

    /** Keeps Line in Data, forgetting the oldest line when Data is full */
    static void AddLine(FOutputLogData& Data, const FLogLine& Line);

    /** The lines of Data that pass its filters */
    [[nodiscard]] static FOutputLogView GetLog(const FOutputLogData& Data);

    /** Sets the text filter */
    static void SetFilter(FOutputLogData& Data, FStringView Filter);

    /** Sets the level filter, clamped to 0 all, 1 warnings and errors, 2 errors */
    static void SetLevel(FOutputLogData& Data, int32 Level);

    /** Forgets the kept lines */
    static void Clear(FOutputLogData& Data);
};
