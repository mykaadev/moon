#include "Application/OutputLog/Libraries/LOutputLogLibrary.h"

#include "Core/Strings/Libraries/LTextSearchLibrary.h"

void LOutputLogLibrary::AddLine(FOutputLogData& Data, const FLogLine& Line)
{
    if (Data.Lines.Num() >= FOutputLogData::MaxLines)
    {
        ForgetOld(Data);
    }
    Data.Lines.Add(Line);
    AddShown(Data, Data.Lines.Num() - 1);
}

FOutputLogView LOutputLogLibrary::GetLog(const FOutputLogData& Data, int32 First, int32 Count)
{
    FOutputLogView View;
    View.Shown = Data.Shown.Num();
    const int32 Start = LMathLibrary::Min(First, View.Shown);
    const int32 End = LMathLibrary::Min(Start + Count, View.Shown);
    for (const FOutputLogTallRow& Tall : Data.Tall)
    {
        if (Tall.Row < Start && Tall.Last >= Start)
        {
            View.Rows.Add(Tall.Row);
        }
    }
    for (int32 Row = Start; Row < End; ++Row)
    {
        View.Rows.Add(Row);
    }
    for (const FOutputLogTallRow& Tall : Data.Tall)
    {
        if (Tall.Row >= End && Tall.Last >= View.Shown)
        {
            View.Rows.Add(Tall.Row);
        }
    }
    for (const int32 Row : View.Rows)
    {
        View.Lines.Add(Data.Lines[Data.Shown[Row]]);
    }
    return View;
}

TArray<FLogLine> LOutputLogLibrary::FindLines(const FOutputLogData& Data, uint64 Since, ELogLevel Least)
{
    TArray<FLogLine> Found;
    for (const FLogLine& Line : Data.Lines)
    {
        if (Line.Number > Since && Line.Level >= Least)
        {
            Found.Add(Line);
        }
    }
    return Found;
}

FString LOutputLogLibrary::GetCountText(const FOutputLogData& Data)
{
    return FString::Format("{} of {} lines", Data.Shown.Num(), Data.Lines.Num());
}

void LOutputLogLibrary::SetFilter(FOutputLogData& Data, FStringView Filter)
{
    Data.Filter = FString(Filter);
    FindShown(Data);
}

void LOutputLogLibrary::SetLevel(FOutputLogData& Data, int32 Level)
{
    Data.LevelFilter = LMathLibrary::Clamp(Level, 0, 2);
    FindShown(Data);
}

void LOutputLogLibrary::Clear(FOutputLogData& Data)
{
    Data.Lines.Clear();
    FindShown(Data);
}

void LOutputLogLibrary::ForgetOld(FOutputLogData& Data)
{
    int32 Left = FOutputLogData::MaxLines / 4;
    const auto Forget = [&Data, &Left](ELogLevel Highest)
    {
        Data.Lines.RemoveAll([&Left, Highest](const FLogLine& Line)
        {
            if (Left == 0 || Line.Level > Highest)
            {
                return false;
            }
            --Left;
            return true;
        });
    };
    Forget(ELogLevel::Info);
    Forget(ELogLevel::Error);
    FindShown(Data);
}

void LOutputLogLibrary::FindShown(FOutputLogData& Data)
{
    Data.Shown.Clear();
    Data.Tall.Clear();
    for (int32 Place = 0; Place < Data.Lines.Num(); ++Place)
    {
        AddShown(Data, Place);
    }
}

void LOutputLogLibrary::AddShown(FOutputLogData& Data, int32 Place)
{
    const FLogLine& Line = Data.Lines[Place];
    const bool bLevelShown = Data.LevelFilter == 0 || (Data.LevelFilter == 1 && Line.Level >= ELogLevel::Warning) || Line.Level == ELogLevel::Error;
    if (!bLevelShown || !LTextSearchLibrary::Matches(Data.Filter, {Line.Category, Line.Message}))
    {
        return;
    }

    // The text's lines are lower than the rows, so each line break reaches one row further at most
    FOutputLogTallRow Tall;
    Tall.Row = Data.Shown.Num();
    Tall.Last = Tall.Row;
    for (const char Character : Line.Message)
    {
        Tall.Last += Character == '\n' ? 1 : 0;
    }
    if (Tall.Last > Tall.Row)
    {
        Data.Tall.Add(Tall);
    }
    Data.Shown.Add(Place);
}
