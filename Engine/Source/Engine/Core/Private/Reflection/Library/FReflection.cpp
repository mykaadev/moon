#include "Reflection/Library/FReflection.h"

#include "Strings/Library/FChar.h"

FString FReflection::MakePropertyDisplayName(FStringView Name, bool bIsBool)
{
    // A bool's b prefix is a naming rule, not part of the name
    if (bIsBool && Name.Len() > 1 && Name[0] == 'b' && FChar::IsUpper(Name[1]))
    {
        return SpaceWords(Name.RightChop(1));
    }
    return SpaceWords(Name);
}

FString FReflection::MakeTypeDisplayName(FStringView Name)
{
    // The type prefix (F, M, S, T, E or I) and the word Component say what type of code it is, not what it is
    FStringView Words = Name;
    if (Words.Len() > 1 && FStringView("FMSTEI").Contains(Words.Left(1)) && FChar::IsUpper(Words[1]))
    {
        Words = Words.RightChop(1);
    }
    if (Words.EndsWith("Component") && Words.Len() > 9)
    {
        Words = Words.LeftChop(9);
    }
    return SpaceWords(Words);
}

FString FReflection::SpaceWords(FStringView Name)
{
    // A word starts at a capital after a small letter, at a capital that starts a small-letter run after
    // capitals or a digit ("HTTPServer" is "HTTP Server"), and at a digit after a letter ("Axis2D" is "Axis 2D")
    FString Result;
    for (int32 Index = 0; Index < Name.Len(); ++Index)
    {
        const char Character = Name[Index];
        if (Index > 0)
        {
            const char Before = Name[Index - 1];
            const bool bAfterSmall = FChar::IsUpper(Character) && FChar::IsLower(Before);
            const bool bEndsCapitals = FChar::IsUpper(Character) && (FChar::IsUpper(Before) || FChar::IsDigit(Before)) && Index + 1 < Name.Len() && FChar::IsLower(Name[Index + 1]);
            const bool bNumber = FChar::IsDigit(Character) && FChar::IsAlpha(Before);
            if (bAfterSmall || bEndsCapitals || bNumber)
            {
                Result.AppendChar(' ');
            }
        }
        Result.AppendChar(Character);
    }
    return Result;
}

const FPropertyInfo* FReflection::FindProperty(const FStructInfo& Struct, FStringView Name)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (Property.Name == Name)
        {
            return &Property;
        }
    }
    return nullptr;
}

void FReflection::Copy(const FPropertyInfo& Property, void* To, const void* From)
{
    void* const ValueTo = Property.GetAddress(To);
    void* const ValueFrom = Property.GetAddress(const_cast<void*>(From));
    if (Property.Type != EPropertyType::Struct)
    {
        Property.CopyValue(ValueTo, ValueFrom);
        return;
    }
    for (const FPropertyInfo& Inner : Property.Struct->Properties)
    {
        Copy(Inner, ValueTo, ValueFrom);
    }
}

bool FReflection::IsEqual(const FPropertyInfo& Property, const void* A, const void* B)
{
    void* const ValueA = Property.GetAddress(const_cast<void*>(A));
    void* const ValueB = Property.GetAddress(const_cast<void*>(B));
    if (Property.Type != EPropertyType::Struct)
    {
        return Property.AreValuesEqual(ValueA, ValueB);
    }
    for (const FPropertyInfo& Inner : Property.Struct->Properties)
    {
        if (!IsEqual(Inner, ValueA, ValueB))
        {
            return false;
        }
    }
    return true;
}

void FReflection::ResolveConditions(FStructInfo& Struct, const TArray<FString>& Conditions)
{
    for (int32 PropertyIndex = 0; PropertyIndex < Struct.Properties.Num(); ++PropertyIndex)
    {
        FPropertyInfo& Property = Struct.Properties[PropertyIndex];
        const FString& Written = Conditions[PropertyIndex];
        if (Written.IsEmpty())
        {
            continue;
        }

        // "bX" and "!bX" read a bool; "Shape == Box | Sphere" reads an enum
        const FStringView Condition = Written.View().TrimStartAndEnd();
        const int32 Equals = Condition.Find("==");
        const bool bNegated = Equals == IndexNone && Condition.StartsWith("!");
        const FStringView SiblingName = Equals != IndexNone ? Condition.Left(Equals).TrimStartAndEnd() : Condition.RightChop(bNegated ? 1 : 0).TrimStartAndEnd();
        for (int32 Index = 0; Index < Struct.Properties.Num(); ++Index)
        {
            if (Struct.Properties[Index].Name == SiblingName)
            {
                Property.ConditionProperty = Index;
            }
        }
        ENGINE_CHECKF(Property.ConditionProperty != IndexNone, "The edit condition '{}' of {}.{} names '{}', which {} does not have.", Written, Struct.Name, Property.Name, SiblingName, Struct.Name);
        if (Property.ConditionProperty == IndexNone)
        {
            continue;
        }
        const FPropertyInfo& Sibling = Struct.Properties[Property.ConditionProperty];
        if (Equals == IndexNone)
        {
            ENGINE_CHECKF(Sibling.Type == EPropertyType::Bool, "The edit condition '{}' of {}.{} reads '{}', which is not a bool. Write 'Name == Value' for an enum.", Written, Struct.Name, Property.Name, SiblingName);
            Property.ConditionValues.Add(bNegated ? 0 : 1);
            continue;
        }
        ENGINE_CHECKF(Sibling.Type == EPropertyType::Enum, "The edit condition '{}' of {}.{} compares '{}', which is not an enum.", Written, Struct.Name, Property.Name, SiblingName);
        if (Sibling.Type != EPropertyType::Enum)
        {
            continue;
        }
        for (const FString& ValueName : FString(Condition.RightChop(Equals + 2)).Split("|", true))
        {
            const FStringView Trimmed = ValueName.View().TrimStartAndEnd();
            const int32 Found = Sibling.Enum->FindName(Trimmed);
            ENGINE_CHECKF(Found != IndexNone, "The edit condition '{}' of {}.{} names '{}', which {} does not have.", Written, Struct.Name, Property.Name, Trimmed, Sibling.Enum->Name);
            if (Found != IndexNone)
            {
                Property.ConditionValues.Add(Sibling.Enum->Values[Found]);
            }
        }
    }
}

bool FReflection::IsConditionMet(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object)
{
    if (Property.ConditionProperty == IndexNone)
    {
        return true;
    }
    const FPropertyInfo& Sibling = Struct.Properties[Property.ConditionProperty];
    const void* const Value = Sibling.GetAddress(const_cast<void*>(Object));
    const int64 Number = Sibling.Type == EPropertyType::Bool ? (*static_cast<const bool*>(Value) ? 1 : 0) : Sibling.Enum->GetValue(Value);
    return Property.ConditionValues.Contains(Number);
}
