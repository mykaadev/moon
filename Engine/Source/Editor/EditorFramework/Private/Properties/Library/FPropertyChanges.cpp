#include "Properties/Library/FPropertyChanges.h"

#include "Commands/AuthoringCommandsTypes.h"
#include "Reflection/FAnyValue.h"
#include "Reflection/Library/FReflection.h"

TArray<float> FPropertyChanges::GetNumbers(const FPropertyTarget& Target)
{
    const void* const Address = Target.Property->GetAddress(Target.Object);
    switch (Target.Property->Type)
    {
    case EPropertyType::Vector2:
    {
        const FVector2& Value = *static_cast<const FVector2*>(Address);
        return {Value.X, Value.Y};
    }
    case EPropertyType::Vector:
    {
        const FVector& Value = *static_cast<const FVector*>(Address);
        return {Value.X, Value.Y, Value.Z};
    }
    case EPropertyType::Rotation:
    {
        const FRotator Value = static_cast<const FQuat*>(Address)->ToRotator();
        return {Value.Roll, Value.Pitch, Value.Yaw};
    }
    default:
        return {};
    }
}

void FPropertyChanges::SetNumbers(const FPropertyTarget& Target, const TArray<float>& Numbers)
{
    void* const Address = Target.Property->GetAddress(Target.Object);
    switch (Target.Property->Type)
    {
    case EPropertyType::Vector2:
        *static_cast<FVector2*>(Address) = FVector2(Numbers[0], Numbers[1]);
        break;
    case EPropertyType::Vector:
        *static_cast<FVector*>(Address) = FVector(Numbers[0], Numbers[1], Numbers[2]);
        break;
    case EPropertyType::Rotation:
    {
        FRotator Value;
        Value.Roll = Numbers[0];
        Value.Pitch = Numbers[1];
        Value.Yaw = Numbers[2];
        *static_cast<FQuat*>(Address) = Value.ToQuat();
        break;
    }
    default:
        break;
    }
}

void FPropertyChanges::Copy(const FPropertyChange& Change, const FPropertyTarget& From, const FPropertyTarget& To)
{
    if (Change.Before.IsEmpty())
    {
        FReflection::Copy(*From.Property, To.Object, From.Object);
        return;
    }

    // Typing X leaves the Y and Z of the others alone
    const TArray<float> Now = GetNumbers(From);
    TArray<float> Theirs = GetNumbers(To);
    for (int32 Index = 0; Index < Now.Num(); ++Index)
    {
        if (Index == Change.EnteredNumber || !FMath::IsNearlyEqual(Now[Index], Change.Before[Index], NumberTolerance))
        {
            Theirs[Index] = Now[Index];
        }
    }
    SetNumbers(To, Theirs);
}

bool FPropertyChanges::IsMixed(const FPropertyInfo& Property, const void* Object, const void* Other)
{
    if (Property.Type == EPropertyType::AnyOf)
    {
        const FAnyValue& Value = Property.GetValue<FAnyValue>(Object);
        const FAnyValue& Theirs = Property.GetValue<FAnyValue>(Other);
        return Value.GetStruct() != Theirs.GetStruct() || Value.GetKeptText() != Theirs.GetKeptText();
    }
    return !FReflection::IsEqual(Property, Object, Other);
}

TArray<FString> FPropertyChanges::FindMixed(const FStructInfo& Struct, const void* Object, TArrayView<const void* const> Others)
{
    TArray<FString> Paths;
    for (const void* const Other : Others)
    {
        AddMixed(Paths, {}, Struct, Object, Other);
    }
    return Paths;
}

void FPropertyChanges::AddMixed(TArray<FString>& Paths, FStringView Prefix, const FStructInfo& Struct, const void* Object, const void* Other)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        // Most values are the same, and those cost no text
        if (FReflection::IsEqual(Property, Object, Other))
        {
            continue;
        }
        const FString Path = FString::Format("{}{}", Prefix, Property.Name);
        if (Property.Type == EPropertyType::Struct)
        {
            AddMixed(Paths, FString::Format("{}.", Path), *Property.Struct,
                Property.GetAddress(const_cast<void*>(Object)), Property.GetAddress(const_cast<void*>(Other)));
            continue;
        }
        if (Property.Type == EPropertyType::AnyOf && !IsMixed(Property, Object, Other))
        {
            // Both hold one type, so only its properties differ
            const FAnyValue& Value = Property.GetValue<FAnyValue>(Object);
            AddMixed(Paths, FString::Format("{}.", Path), *Value.GetStruct(), Value.GetAddress(), Property.GetValue<FAnyValue>(Other).GetAddress());
            continue;
        }
        Paths.AddUnique(Path);
    }
}
