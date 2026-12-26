#include "Flows/Libraries/LFlowTextLibrary.h"

TArray<float> LFlowTextLibrary::ReadNumbers(FStringView Text)
{
    FString Inside(Text.TrimStartAndEnd());
    if (Inside.StartsWith("[") && Inside.EndsWith("]"))
    {
        Inside = FString(Inside.View().Mid(1, Inside.Len() - 2));
    }
    TArray<float> Numbers;
    for (const FString& Part : Inside.Split(","))
    {
        const TOptional<float> Number = FString(Part.View().TrimStartAndEnd()).ToFloat();
        if (!Number.IsSet())
        {
            return {};
        }
        Numbers.Add(*Number);
    }
    return Numbers;
}
