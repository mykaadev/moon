#include "Core/Math/Types/FCurve.h"

FCurve FCurve::MakeLine(float FromTime, float FromValue, float ToTime, float ToValue)
{
    FCurve Curve;
    const float Slope = ToTime != FromTime ? (ToValue - FromValue) / (ToTime - FromTime) : 0.0f;
    FCurveKey From;
    From.Time = FromTime;
    From.Value = FromValue;
    From.ArriveTangent = Slope;
    From.LeaveTangent = Slope;
    From.Mode = ECurveMode::Linear;
    Curve.Keys.Add(From);
    FCurveKey To;
    To.Time = ToTime;
    To.Value = ToValue;
    To.ArriveTangent = Slope;
    To.LeaveTangent = Slope;
    To.Mode = ECurveMode::Linear;
    Curve.Keys.Add(To);
    return Curve;
}

float FCurve::Evaluate(float Time) const
{
    if (Keys.IsEmpty())
    {
        return 0.0f;
    }
    if (Time <= Keys[0].Time)
    {
        return Keys[0].Value;
    }
    if (Time >= Keys.Last().Time)
    {
        return Keys.Last().Value;
    }

    // The segment that holds Time
    int32 Next = 1;
    while (Next < Keys.Num() - 1 && Keys[Next].Time < Time)
    {
        ++Next;
    }
    const FCurveKey& From = Keys[Next - 1];
    const FCurveKey& To = Keys[Next];
    const float Span = To.Time - From.Time;
    if (Span <= 0.0f || From.Mode == ECurveMode::Constant)
    {
        return From.Value;
    }
    const float Alpha = (Time - From.Time) / Span;
    if (From.Mode == ECurveMode::Linear)
    {
        return LMathLibrary::Lerp(From.Value, To.Value, Alpha);
    }

    // Cubic Hermite: the two values, and the slopes scaled to the segment's length
    const float Alpha2 = Alpha * Alpha;
    const float Alpha3 = Alpha2 * Alpha;
    return (2.0f * Alpha3 - 3.0f * Alpha2 + 1.0f) * From.Value + (Alpha3 - 2.0f * Alpha2 + Alpha) * Span * From.LeaveTangent + (-2.0f * Alpha3 + 3.0f * Alpha2) * To.Value + (Alpha3 - Alpha2) * Span * To.ArriveTangent;
}

int32 FCurve::AddKey(float Time, float Value, ECurveMode Mode)
{
    int32 Index = 0;
    while (Index < Keys.Num() && Keys[Index].Time <= Time)
    {
        ++Index;
    }
    FCurveKey Key;
    Key.Time = Time;
    Key.Value = Value;
    Key.Mode = Mode;
    Keys.Insert(Key, Index);
    SmoothKey(Index);
    return Index;
}

int32 FCurve::MoveKey(int32 Index, float Time, float Value)
{
    if (!Keys.IsValidIndex(Index))
    {
        return Index;
    }
    FCurveKey Key = Keys[Index];
    Key.Time = Time;
    Key.Value = Value;
    Keys.RemoveAt(Index);
    int32 NewIndex = 0;
    while (NewIndex < Keys.Num() && Keys[NewIndex].Time <= Time)
    {
        ++NewIndex;
    }
    Keys.Insert(Key, NewIndex);
    return NewIndex;
}

void FCurve::RemoveKey(int32 Index)
{
    if (Keys.IsValidIndex(Index))
    {
        Keys.RemoveAt(Index);
    }
}

void FCurve::SmoothKey(int32 Index)
{
    if (!Keys.IsValidIndex(Index))
    {
        return;
    }
    float Slope = 0.0f;
    if (Index > 0 && Index < Keys.Num() - 1)
    {
        const FCurveKey& Before = Keys[Index - 1];
        const FCurveKey& After = Keys[Index + 1];
        Slope = After.Time != Before.Time ? (After.Value - Before.Value) / (After.Time - Before.Time) : 0.0f;
    }
    Keys[Index].ArriveTangent = Slope;
    Keys[Index].LeaveTangent = Slope;
}

void FCurve::GetRange(float& OutMinTime, float& OutMaxTime, float& OutMinValue, float& OutMaxValue) const
{
    if (Keys.IsEmpty())
    {
        OutMinTime = 0.0f;
        OutMaxTime = 1.0f;
        OutMinValue = 0.0f;
        OutMaxValue = 1.0f;
        return;
    }
    OutMinTime = Keys[0].Time;
    OutMaxTime = Keys.Last().Time;
    OutMinValue = Keys[0].Value;
    OutMaxValue = Keys[0].Value;
    for (const FCurveKey& Key : Keys)
    {
        OutMinValue = LMathLibrary::Min(OutMinValue, Key.Value);
        OutMaxValue = LMathLibrary::Max(OutMaxValue, Key.Value);
    }
}

FString FCurve::ToText() const
{
    TArray<FString> Parts;
    for (const FCurveKey& Key : Keys)
    {
        Parts.Add(FString::Format("{} {} {} {} {}", Key.Time, Key.Value, Key.ArriveTangent, Key.LeaveTangent, GetModeName(Key.Mode)));
    }
    return FString::Join(Parts, "; ");
}

TOptional<FCurve> FCurve::FromText(FStringView Text)
{
    FCurve Curve;
    for (const FString& Part : FString(Text).Split(";", true))
    {
        // Four numbers and a mode, separated by spaces
        const TArray<FString> Words = Part.Split(" ", true);
        if (Words.Num() != 5)
        {
            return {};
        }
        float Numbers[4] = {};
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const TOptional<double> Number = Words[Index].ToDouble();
            if (!Number.IsSet())
            {
                return {};
            }
            Numbers[Index] = static_cast<float>(Number.GetValue());
        }
        TOptional<ECurveMode> Mode;
        for (const ECurveMode Candidate : {ECurveMode::Constant, ECurveMode::Linear, ECurveMode::Cubic})
        {
            Mode = Words[4].Equals(GetModeName(Candidate), ECaseSensitivity::Insensitive) ? TOptional<ECurveMode>(Candidate) : Mode;
        }
        if (!Mode.IsSet() || (!Curve.Keys.IsEmpty() && Numbers[0] < Curve.Keys.Last().Time))
        {
            return {};
        }
        FCurveKey Key;
        Key.Time = Numbers[0];
        Key.Value = Numbers[1];
        Key.ArriveTangent = Numbers[2];
        Key.LeaveTangent = Numbers[3];
        Key.Mode = Mode.GetValue();
        Curve.Keys.Add(Key);
    }
    return Curve;
}

FStringView FCurve::GetModeName(ECurveMode Mode)
{
    switch (Mode)
    {
    case ECurveMode::Constant: return "constant";
    case ECurveMode::Linear:   return "linear";
    case ECurveMode::Cubic:    return "cubic";
    }
    return "cubic";
}
