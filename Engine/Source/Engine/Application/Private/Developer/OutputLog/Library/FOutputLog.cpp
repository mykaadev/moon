#include "Developer/OutputLog/Library/FOutputLog.h"

void FOutputLog::AddLine(FOutputLogData& Data, const FLogLine& Line)
{
    if (Data.Lines.Num() >= FOutputLogData::MaxLines)
    {
        Data.Lines.RemoveAt(0);
    }
    Data.Lines.Add(Line);
}

FOutputLogView FOutputLog::GetLog(const FOutputLogData& Data)
{
    FOutputLogView View;
    View.Total = Data.Lines.Num();
    for (const FLogLine& Line : Data.Lines)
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

void FOutputLog::Clear(FOutputLogData& Data)
{
    Data.Lines.Clear();
}
