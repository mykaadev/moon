#include "Core/Strings/Libraries/LTabbedTextLibrary.h"

FString LTabbedTextLibrary::Write(TArrayView<const TArray<FString>> Rows)
{
    FString Text;
    for (const TArray<FString>& Row : Rows)
    {
        for (int32 Index = 0; Index < Row.Num(); ++Index)
        {
            const FString& Cell = Row[Index];
            const bool bQuoted = Cell.Contains("\t") || Cell.Contains("\n") || Cell.Contains("\r") || Cell.Contains("\"");
            Text += Index > 0 ? "\t" : "";
            Text += bQuoted ? FString::Format("\"{}\"", Cell.Replace("\"", "\"\"")) : Cell;
        }
        Text += "\n";
    }
    return Text;
}

TArray<TArray<FString>> LTabbedTextLibrary::Read(FStringView Text)
{
    TArray<TArray<FString>> Rows;
    int32 At = 0;
    while (At < Text.Len())
    {
        TArray<FString> Row;
        bool bLine = true;
        bool bAny = false;
        while (bLine)
        {
            FString Cell;

            // Two quotation marks in a quoted cell are one
            if (At < Text.Len() && Text[At] == '"')
            {
                for (++At; At < Text.Len(); ++At)
                {
                    const bool bTwo = Text[At] == '"' && At + 1 < Text.Len() && Text[At + 1] == '"';
                    if (Text[At] == '"' && !bTwo)
                    {
                        ++At;
                        break;
                    }
                    At += bTwo ? 1 : 0;
                    Cell += Text.Mid(At, 1);
                }
            }
            const int32 Start = At;
            while (At < Text.Len() && Text[At] != '\t' && Text[At] != '\n' && Text[At] != '\r')
            {
                ++At;
            }
            Cell += Text.Mid(Start, At - Start);
            bAny = bAny || !Cell.IsEmpty();
            Row.Add(MoveTemp(Cell));
            bLine = At < Text.Len() && Text[At] == '\t';
            At += bLine ? 1 : 0;
        }
        At += At < Text.Len() && Text[At] == '\r' ? 1 : 0;
        At += At < Text.Len() && Text[At] == '\n' ? 1 : 0;
        if (bAny)
        {
            Rows.Add(MoveTemp(Row));
        }
    }
    return Rows;
}
