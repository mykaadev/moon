#include "ProceduralContent/Picking/Libraries/LParameterPickLibrary.h"

float LParameterPickLibrary::GetDistance(const FParameterChoice& Choice, TArrayView<const float> Values)
{
    float Squared = Choice.Offset * Choice.Offset;
    const int32 Count = LMathLibrary::Min(Choice.Ranges.Num(), Values.Num());
    for (int32 Parameter = 0; Parameter < Count; ++Parameter)
    {
        const FParameterRange& Range = Choice.Ranges[Parameter];
        const float Low = LMathLibrary::Min(Range.Min, Range.Max);
        const float High = LMathLibrary::Max(Range.Min, Range.Max);
        const float Value = Values[Parameter];
        const float Gap = Value < Low ? Low - Value : (Value > High ? Value - High : 0.0f);
        Squared += Gap * Gap;
    }
    return LMathLibrary::Sqrt(Squared);
}

int32 LParameterPickLibrary::Pick(TArrayView<const FParameterChoice> Choices, TArrayView<const float> Values)
{
    int32 Best = IndexNone;
    float BestDistance = 0.0f;
    for (int32 Index = 0; Index < Choices.Num(); ++Index)
    {
        const float Distance = GetDistance(Choices[Index], Values);
        if (Best == IndexNone || Distance < BestDistance)
        {
            Best = Index;
            BestDistance = Distance;
        }
    }
    return Best;
}

TArray<FPickWeight> LParameterPickLibrary::Blend(TArrayView<const FParameterChoice> Choices, TArrayView<const float> Values, float Softness)
{
    TArray<FPickWeight> Weights;
    const int32 Nearest = Pick(Choices, Values);
    if (Nearest == IndexNone)
    {
        return Weights;
    }
    if (Softness <= 0.0f)
    {
        FPickWeight Only;
        Only.Index = Nearest;
        Only.Weight = 1.0f;
        Weights.Add(Only);
        return Weights;
    }

    // A choice's share falls from 1 at the nearest's distance to 0 at Softness further, so it changes smoothly
    const float NearestDistance = GetDistance(Choices[Nearest], Values);
    float Total = 0.0f;
    for (int32 Index = 0; Index < Choices.Num(); ++Index)
    {
        const float Behind = GetDistance(Choices[Index], Values) - NearestDistance;
        if (Behind < Softness)
        {
            FPickWeight Near;
            Near.Index = Index;
            Near.Weight = 1.0f - Behind / Softness;
            Total += Near.Weight;
            Weights.Add(Near);
        }
    }
    for (FPickWeight& Each : Weights)
    {
        Each.Weight /= Total;
    }
    Weights.StableSort([](const FPickWeight& A, const FPickWeight& B) { return A.Weight > B.Weight; });
    return Weights;
}
