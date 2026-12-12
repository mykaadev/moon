#pragma once

#include "CoreMinimal.h"
#include "Developer/OutputLog/Data/FOutputLogData.h"

// The Output Log's work: filtering the kept lines and clearing them
class FOutputLog final
{
public: // Functions
    FOutputLog() = delete;

    /** The lines of History that pass the filters of Data */
    [[nodiscard]] static FLogView GetLog(const FOutputLogData& Data, const class MLogHistory& History);

    /** Sets the text filter */
    static void SetFilter(FOutputLogData& Data, FStringView Filter);

    /** Sets the level filter, clamped to 0 all, 1 warnings and errors, 2 errors */
    static void SetLevel(FOutputLogData& Data, int32 Level);

    /** Forgets the kept lines */
    static void Clear(class MLogHistory& History);
};
