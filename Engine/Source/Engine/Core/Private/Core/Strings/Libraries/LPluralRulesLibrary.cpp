#include "Core/Strings/Libraries/LPluralRulesLibrary.h"

// The groups, as texts name them
static constexpr FStringView GroupZero = "zero";
static constexpr FStringView GroupOne = "one";
static constexpr FStringView GroupTwo = "two";
static constexpr FStringView GroupFew = "few";
static constexpr FStringView GroupMany = "many";
static constexpr FStringView GroupOther = "other";

FStringView LPluralRulesLibrary::GetGroup(FStringView Language, FStringView Number)
{
    const FStringView Digits = Number.StartsWith("-") ? Number.RightChop(1) : Number;
    const int32 Point = Digits.FindChar('.');
    const FStringView Fraction = Point == IndexNone ? FStringView() : Digits.RightChop(Point + 1);
    for (const char Character : Digits)
    {
        if (!LCharLibrary::IsDigit(Character) && Character != '.')
        {
            return {};
        }
    }
    if (Point == 0 || Point == Digits.Len() - 1 || Digits.IsEmpty() || Fraction.Contains("."))
    {
        return {};
    }
    const TOptional<int64> Whole = (Point == IndexNone ? Digits : Digits.Left(Point)).ToInt64();
    return Whole.IsSet() ? FindGroup(Language, *Whole, Fraction) : GroupOther;
}

FStringView LPluralRulesLibrary::FindGroup(FStringView Language, int64 Whole, FStringView Fraction)
{
    // In the words of the CLDR, Whole is i, Fraction has v digits, and n is 1 for 1 and 1.0
    const int32 Dash = Language.FindChar('-');
    const FStringView Base = Dash == IndexNone ? Language : Language.Left(Dash);
    const auto Is = [Base](FStringView Code)
    {
        return Base.Equals(Code, ECaseSensitivity::Insensitive);
    };
    const bool bWhole = Fraction.IsEmpty();
    const int64 Decimals = Fraction.ToInt64().Get(0);
    if (Is("ja") || Is("ko") || Is("zh") || Is("th") || Is("vi") || Is("id"))
    {
        return GroupOther;
    }
    if (Is("ru") || Is("uk"))
    {
        return bWhole ? FindEastSlavicGroup(Whole) : GroupOther;
    }
    if (Is("pl"))
    {
        return bWhole ? FindPolishGroup(Whole) : GroupOther;
    }
    if (Is("cs") || Is("sk"))
    {
        return !bWhole ? GroupMany : Whole == 1 ? GroupOne : Whole >= 2 && Whole <= 4 ? GroupFew : GroupOther;
    }
    if (Is("hr") || Is("sr") || Is("bs"))
    {
        return FindSouthSlavicGroup(bWhole ? Whole : Decimals);
    }
    if (Is("sl"))
    {
        return bWhole ? FindSlovenianGroup(Whole) : GroupFew;
    }
    if (Is("lt"))
    {
        return FindLithuanianGroup(Whole, Decimals);
    }
    if (Is("lv"))
    {
        return FindLatvianGroup(Whole, Fraction);
    }
    if (Is("ro"))
    {
        const bool bUpToNineteen = Whole % 100 >= 1 && Whole % 100 <= 19;
        return bWhole && Whole == 1 ? GroupOne : !bWhole || Whole == 0 || bUpToNineteen ? GroupFew : GroupOther;
    }

    // In these, a whole number of millions has a form of its own: "un million de pièces"
    const bool bRomance = Is("fr") || Is("pt") || Is("es") || Is("it");
    if (bRomance && bWhole && Whole != 0 && Whole % 1000000 == 0)
    {
        return GroupMany;
    }
    const bool bEuropean = Language.Equals("pt-PT", ECaseSensitivity::Insensitive);
    if (Is("fr") || (Is("pt") && !bEuropean))
    {
        return Whole <= 1 ? GroupOne : GroupOther;
    }
    if (Is("es") || Is("tr") || Is("hu"))
    {
        return Whole == 1 && Decimals == 0 ? GroupOne : GroupOther;
    }
    return Whole == 1 && bWhole ? GroupOne : GroupOther;
}

FStringView LPluralRulesLibrary::FindEastSlavicGroup(int64 Whole)
{
    if (Whole % 10 == 1 && Whole % 100 != 11)
    {
        return GroupOne;
    }
    return EndsInTwoToFour(Whole) ? GroupFew : GroupMany;
}

FStringView LPluralRulesLibrary::FindPolishGroup(int64 Whole)
{
    if (Whole == 1)
    {
        return GroupOne;
    }
    return EndsInTwoToFour(Whole) ? GroupFew : GroupMany;
}

FStringView LPluralRulesLibrary::FindSouthSlavicGroup(int64 Counted)
{
    if (Counted % 10 == 1 && Counted % 100 != 11)
    {
        return GroupOne;
    }
    return EndsInTwoToFour(Counted) ? GroupFew : GroupOther;
}

FStringView LPluralRulesLibrary::FindSlovenianGroup(int64 Whole)
{
    switch (Whole % 100)
    {
    case 1:  return GroupOne;
    case 2:  return GroupTwo;
    case 3:
    case 4:  return GroupFew;
    default: return GroupOther;
    }
}

FStringView LPluralRulesLibrary::FindLithuanianGroup(int64 Whole, int64 Decimals)
{
    if (Decimals != 0)
    {
        return GroupMany;
    }
    if (Whole % 10 == 0 || EndsInElevenToNineteen(Whole))
    {
        return GroupOther;
    }
    return Whole % 10 == 1 ? GroupOne : GroupFew;
}

FStringView LPluralRulesLibrary::FindLatvianGroup(int64 Whole, FStringView Fraction)
{
    // Digits after the point that are not all 0 decide alone, and 11 to 19 only when there are two of them
    const int64 Decimals = Fraction.ToInt64().Get(0);
    const int64 Counted = Decimals != 0 ? Decimals : Whole;
    const bool bTeens = EndsInElevenToNineteen(Counted) && (Decimals == 0 || Fraction.Len() == 2);
    if (bTeens || (Decimals == 0 && Whole % 10 == 0))
    {
        return GroupZero;
    }
    return Counted % 10 == 1 ? GroupOne : GroupOther;
}

bool LPluralRulesLibrary::EndsInElevenToNineteen(int64 Whole)
{
    return Whole % 100 >= 11 && Whole % 100 <= 19;
}

bool LPluralRulesLibrary::EndsInTwoToFour(int64 Whole)
{
    const int64 Last = Whole % 10;
    const int64 LastTwo = Whole % 100;
    return Last >= 2 && Last <= 4 && (LastTwo < 12 || LastTwo > 14);
}
