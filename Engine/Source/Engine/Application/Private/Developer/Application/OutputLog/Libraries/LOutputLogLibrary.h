#pragma once

#include "Application/OutputLog/Types/FOutputLogData.h"
#include "Application/OutputLog/Types/FOutputLogView.h"
#include "Core/CoreMinimal.h"

// The Output Log's work: keeping the newest lines, filtering them and clearing them
class LOutputLogLibrary final
{
public: // Functions
    LOutputLogLibrary() = delete;

    /** Keeps Line in Data, forgetting old lines when Data is full: warnings and errors only when there is little else */
    static void AddLine(FOutputLogData& Data, const FLogLine& Line);

    /** Of the lines of Data that pass its filters, Count from the row First on, and the taller ones that reach these or the end */
    [[nodiscard]] static FOutputLogView GetLog(const FOutputLogData& Data, int32 First, int32 Count);

    /** The kept lines of Data after the line number Since that are at least Least, whatever the filters */
    [[nodiscard]] static TArray<FLogLine> FindLines(const FOutputLogData& Data, uint64 Since, ELogLevel Least);

    /** How many lines of Data pass its filters, and how many there are */
    [[nodiscard]] static FString GetCountText(const FOutputLogData& Data);

    /** Sets the text filter */
    static void SetFilter(FOutputLogData& Data, FStringView Filter);

    /** Sets the level filter, clamped to 0 all, 1 warnings and errors, 2 errors */
    static void SetLevel(FOutputLogData& Data, int32 Level);

    /** Forgets the kept lines */
    static void Clear(FOutputLogData& Data);

private: // Functions
    /** Forgets a quarter of the most lines kept */
    static void ForgetOld(FOutputLogData& Data);

    /** Finds the rows of Data again */
    static void FindShown(FOutputLogData& Data);

    /** Adds the line at Place to the rows of Data when it passes the filters */
    static void AddShown(FOutputLogData& Data, int32 Place);
};
