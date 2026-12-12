#include "Developer/OutputLog/Library/FOutputLog.h"

#include "Developer/OutputLog/MLogHistory.h"

FLogView FOutputLog::GetLog(const FOutputLogData& Data, const MLogHistory& History)
{
    FLogView View;
    const TArray<FLogLine> Lines = History.GetLines();
    View.Total = Lines.Num();
    for (const FLogLine& Line : Lines)
    {
        const bool bLevelShown = Data.LevelFilter == 0 || (Data.LevelFilter == 1 && Line.Level >= ELogLevel::Warning) || Line.Level == ELogLevel::Error;
        if (bLevelShown && (Data.Filter.IsEmpty() || Line.Category.Contains(Data.Filter, ECaseSensitivity::Insensitive) || Line.Message.Contains(Data.Filter, ECaseSensitivity::Insensitive)))
        {
            View.Shown.Add(Line);
        }
    }
    return View;
}

void FOutputLog::SetFilter(FOutputLogData& Data, FStringView Filter)
{
    Data.Filter = FString(Filter);
}

void FOutputLog::SetLevel(FOutputLogData& Data, int32 Level)
{
    Data.LevelFilter = FMath::Clamp(Level, 0, 2);
}

void FOutputLog::Clear(MLogHistory& History)
{
    History.Clear();
}
