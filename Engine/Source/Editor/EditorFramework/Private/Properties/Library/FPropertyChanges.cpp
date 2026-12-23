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

void FPropertyChanges::Keep(
    TArray<FPropertyChange>& Changes, FStringView Path, const FPropertyEdit& Edit, const TResult<FPropertyTarget>& Target)
{
    const bool bKnown = Changes.ContainsByPredicate([Path](const FPropertyChange& Known)
    {
        return Known.Path == Path;
    });
    if (bKnown)
    {
        return;
    }
    FPropertyChange Change;
    Change.Path = FString(Path);
    Change.bReset = Edit.bReset;
    Change.EnteredNumber = Edit.EnteredNumber;

    // A reset takes the whole value back, so the whole value goes to the others
    if (!Edit.bReset && Target.IsOk())
    {
        Change.Before = GetNumbers(*Target);
    }
    Changes.Add(MoveTemp(Change));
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
    AddMixed(Paths, {}, Struct, Object, Others);
    return Paths;
}

void FPropertyChanges::AddMixed(
    TArray<FString>& Paths, FStringView Prefix, const FStructInfo& Struct, const void* Object, TArrayView<const void* const> Others)
{
    // Property by property. Most values are the same, and those cost no text
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        const bool bHasInner = Property.Type == EPropertyType::Struct || Property.Type == EPropertyType::AnyOf;
        TArray<const void*> Differing;
        for (int32 Index = 0; Index < Others.Num() && (bHasInner || Differing.IsEmpty()); ++Index)
        {
            if (!FReflection::IsEqual(Property, Object, Others[Index]))
            {
                Differing.Add(Others[Index]);
            }
        }
        if (Differing.IsEmpty())
        {
            continue;
        }
        const FString Path = FString::Format("{}{}", Prefix, Property.Name);
        TArray<const void*> Inner;
        bool bMixed = false;
        for (const void* const Other : Differing)
        {
            // In a struct, and in an object of the same type, only values inside it differ
            if (Property.Type == EPropertyType::Struct)
            {
                Inner.Add(Property.GetAddress(const_cast<void*>(Other)));
            }
            else if (IsMixed(Property, Object, Other))
            {
                bMixed = true;
            }
            else
            {
                Inner.Add(Property.GetValue<FAnyValue>(Other).GetAddress());
            }
        }
        if (bMixed)
        {
            Paths.Add(Path);
        }
        if (Inner.IsEmpty())
        {
            continue;
        }
        const FString InnerPrefix = FString::Format("{}.", Path);
        if (Property.Type == EPropertyType::Struct)
        {
            AddMixed(Paths, InnerPrefix, *Property.Struct, Property.GetAddress(const_cast<void*>(Object)), Inner);
        }
        else
        {
            const FAnyValue& Value = Property.GetValue<FAnyValue>(Object);
            AddMixed(Paths, InnerPrefix, *Value.GetStruct(), Value.GetAddress(), Inner);
        }
    }
}
