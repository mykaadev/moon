#include "Application/CommandBar/Types/FCommandBarSearch.h"

#include "Application/CommandBar/Objects/MCommandBarSource.h"

FCommandBarSearch::FCommandBarSearch(const FCommandBarData& InData)
    : Data(InData)
    , Sign(GetSign(InData.Query))
    , Text(FString(InData.Query.View().RightChop(Sign.Len()).TrimStartAndEnd()).ToLower())
    , Words(Text.Split(" ", true))
{
}

FStringView FCommandBarSearch::GetSign(FStringView Query)
{
    const FStringView First = Query.Left(1);
    return First == ">" || First == "/" || First == "@" ? First : FStringView();
}

TArray<FCommandBarItem> FCommandBarSearch::Find(TArrayView<MCommandBarSource* const> Sources)
{
    if (Words.IsEmpty() && Sign.IsEmpty())
    {
        for (MCommandBarSource* const Source : Sources)
        {
            Source->FindEmpty(*this);
        }
        return MoveTemp(Items);
    }
    for (MCommandBarSource* const Source : Sources)
    {
        Source->Find(*this);
    }
    Items.StableSort([](const FCommandBarItem& Left, const FCommandBarItem& Right)
    {
        return Left.Rank < Right.Rank;
    });
    if (Items.Num() > MaxItems)
    {
        Items.SetNum(MaxItems);
    }
    for (MCommandBarSource* const Source : Sources)
    {
        Source->FindFirst(*this);
    }
    return MoveTemp(Items);
}

bool FCommandBarSearch::Matches(FStringView Name, int32& OutRank, TArray<int32>& OutLit) const
{
    OutRank = 0;
    if (Words.IsEmpty())
    {
        return true;
    }
    const auto StartsWord = [Name](int32 Index)
    {
        const char Before = Index > 0 ? Name[Index - 1] : ' ';
        return !LCharLibrary::IsAlphaNumeric(Before)
            || ((LCharLibrary::IsUpper(Name[Index]) || LCharLibrary::IsDigit(Name[Index])) && LCharLibrary::IsLower(Before));
    };
    const auto Light = [&OutLit](int32 Start, int32 Count)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            OutLit.Add(Start + Index);
        }
    };

    // The start of a word is best
    int32 Anywhere = IndexNone;
    for (int32 At = Name.Find(Text, ECaseSensitivity::Insensitive); At != IndexNone; At = Name.Find(Text, ECaseSensitivity::Insensitive, At + 1))
    {
        if (StartsWord(At))
        {
            Light(At, Text.Len());
            return true;
        }
        Anywhere = Anywhere == IndexNone ? At : Anywhere;
    }

    // Then the first letters of words, such as "ob" for Output Browser
    if (Text.Len() > 1)
    {
        int32 Found = 0;
        for (int32 Index = 0; Index < Name.Len() && Found < Text.Len(); ++Index)
        {
            if (StartsWord(Index) && LCharLibrary::ToLower(Name[Index]) == Text[Found])
            {
                OutLit.Add(Index);
                ++Found;
            }
        }
        if (Found == Text.Len())
        {
            OutRank = 10;
            return true;
        }
        OutLit.Clear();
    }

    // Then the text anywhere, then each word anywhere
    if (Anywhere != IndexNone)
    {
        Light(Anywhere, Text.Len());
        OutRank = 20;
        return true;
    }
    for (const FString& Word : Words)
    {
        const int32 At = Name.Find(Word, ECaseSensitivity::Insensitive);
        if (At == IndexNone)
        {
            OutLit.Clear();
            return false;
        }
        Light(At, Word.Len());
    }
    OutRank = 30;
    return true;
}

void FCommandBarSearch::Add(FCommandBarItem Item, int32 Bonus, bool bAlso)
{
    int32 Rank = 0;
    if (!Matches(Item.Name, Rank, Item.Lit))
    {
        if (!bAlso)
        {
            return;
        }
        Rank = 40;
    }
    Item.Rank = Rank + Bonus + (Item.Reason.IsEmpty() ? 0 : 100);
    Items.Add(MoveTemp(Item));
}

void FCommandBarSearch::Insert(FCommandBarItem Item, int32 Place)
{
    Items.Insert(MoveTemp(Item), LMathLibrary::Clamp(Place, 0, Items.Num()));
}
