#include "Conditions/Types/FNamedValue.h"

FString FNamedValue::ToText() const
{
    switch (Kind)
    {
    case EValueKind::Flag:      return IsOn() ? "true" : "false";
    case EValueKind::Trigger:   return IsOn() ? "true" : "false";
    case EValueKind::Number:    return FString::Format("{}", Number.X);
    case EValueKind::Text:      return Text;
    case EValueKind::Direction: return FString::Format("{}, {}", Number.X, Number.Y);
    case EValueKind::Place:     return FString::Format("{}, {}, {}", Place.X, Place.Y, Place.Z);
    }
    return FString();
}

TResult<void> FNamedValue::Read(FStringView NewText)
{
    const FString Trimmed(NewText.TrimStartAndEnd());
    switch (Kind)
    {
    case EValueKind::Flag:
    case EValueKind::Trigger:
        if (Trimmed != "true" && Trimmed != "false")
        {
            return MakeError("{} is true or false, not '{}'.", Name, Trimmed);
        }
        Number.X = Trimmed == "true" ? 1.0f : 0.0f;
        break;
    case EValueKind::Number:
    {
        const TOptional<float> Read = Trimmed.ToFloat();
        if (!Read.IsSet())
        {
            return MakeError("{} is a number, not '{}'.", Name, Trimmed);
        }
        Number.X = *Read;
        break;
    }
    case EValueKind::Text:
        Text = Trimmed;
        break;
    case EValueKind::Direction:
    {
        const TArray<FString> Parts = Trimmed.Split(",");
        const TOptional<float> X = Parts.Num() == 2 ? FString(Parts[0].TrimStartAndEnd()).ToFloat() : TOptional<float>();
        const TOptional<float> Y = Parts.Num() == 2 ? FString(Parts[1].TrimStartAndEnd()).ToFloat() : TOptional<float>();
        if (!X.IsSet() || !Y.IsSet())
        {
            return MakeError("{} is a direction such as '1, 0', not '{}'.", Name, Trimmed);
        }
        Number = FVector2(*X, *Y);
        break;
    }
    case EValueKind::Place:
    {
        FVector Read;
        const TArray<FString> Parts = Trimmed.Split(",");
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const TOptional<float> Part = Parts.Num() == 3 ? FString(Parts[Axis].TrimStartAndEnd()).ToFloat() : TOptional<float>();
            if (!Part.IsSet())
            {
                return MakeError("{} is a place such as '100, 0, 50', not '{}'.", Name, Trimmed);
            }
            Read[Axis] = *Part;
        }
        Place = Read;
        break;
    }
    }
    return {};
}
