#include "Flows/Libraries/LFlowTextLibrary.h"

/** Puts what Text says at Value when it says a ValueType */
template <typename ValueType>
static void Put(void* Value, FStringView Text)
{
    ValueType& Kept = *static_cast<ValueType*>(Value);
    Kept = LFlowTextLibrary::Read<ValueType>(Text).Get(Kept);
}

void LFlowTextLibrary::ReadInto(const FPropertyInfo& Property, void* Value, FStringView Text)
{
    switch (Property.Type)
    {
    case EPropertyType::Bool:    Put<bool>(Value, Text); break;
    case EPropertyType::Int32:   Put<int32>(Value, Text); break;
    case EPropertyType::Float:   Put<float>(Value, Text); break;
    case EPropertyType::Vector2: Put<FVector2>(Value, Text); break;
    case EPropertyType::Vector:  Put<FVector>(Value, Text); break;
    default:                     break;
    }
}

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
