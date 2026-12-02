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
    // The type prefix (F, M, S, T, E or I) and the word Component say what kind of code it is, not what it is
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
    // A word starts at a capital after a small letter or a digit, at a capital that starts a
    // small-letter run after capitals ("HTTPServer" is "HTTP Server"), and at a digit after a letter
    FString Result;
    for (int32 Index = 0; Index < Name.Len(); ++Index)
    {
        const char Character = Name[Index];
        if (Index > 0)
        {
            const char Before = Name[Index - 1];
            const bool bAfterSmall = FChar::IsUpper(Character) && (FChar::IsLower(Before) || FChar::IsDigit(Before));
            const bool bEndsCapitals = FChar::IsUpper(Character) && FChar::IsUpper(Before) && Index + 1 < Name.Len() && FChar::IsLower(Name[Index + 1]);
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

void FReflection::Copy(const FPropertyInfo& Property, void* To, const void* From)
{
    void* const ValueTo = Property.GetAddress(To);
    void* const ValueFrom = Property.GetAddress(const_cast<void*>(From));
    if (Property.Kind != EPropertyKind::Struct)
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
    if (Property.Kind != EPropertyKind::Struct)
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
