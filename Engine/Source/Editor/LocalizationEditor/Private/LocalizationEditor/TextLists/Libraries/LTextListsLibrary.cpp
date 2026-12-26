#include "LocalizationEditor/TextLists/Libraries/LTextListsLibrary.h"

#include "Core/Strings/Libraries/LPluralRulesLibrary.h"
#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"

// The plural groups in the order that people write them
static constexpr FStringView Groups[] = {"zero", "one", "two", "few", "many", "other"};

// Whole numbers up to this one are of each plural group of a language, but for the one of millions
static constexpr int32 HighestExample = 30;

bool LTextListsLibrary::Update(FTextList& List, const FTextQuery& Query, const MTranslations& Translations, const FString& Keep)
{
    const FTranslationFile* const File = Translations.Find(Query.Language);
    const bool bUnused = Query.Filter == ETextFilter::Unused;
    const uint64 EditCount = bUnused && File != nullptr ? File->EditCount : 0;
    const bool bNewQuery = List.Query != Query;
    if (!bNewQuery && List.JoinCount == Translations.GetJoinCount() && List.EditCount == EditCount)
    {
        return false;
    }
    const bool bKeep = !bNewQuery && List.Ids.Contains(Keep);
    List.Query = Query;
    List.JoinCount = Translations.GetJoinCount();
    List.EditCount = EditCount;
    List.Ids.Clear();
    List.RemovableCount = 0;
    if (File == nullptr)
    {
        return true;
    }
    if (bUnused)
    {
        for (const TArray<FLanguageText>* const Entries : {&File->Status.Unused, &File->Status.Unsure})
        {
            for (const FLanguageText& Entry : *Entries)
            {
                if (LTextSearchLibrary::Matches(Query.Search, {Entry.Id, Entry.Source, Entry.Text}))
                {
                    List.Ids.Add(Entry.Id);
                    List.RemovableCount += Entries == &File->Status.Unused ? 1 : 0;
                }
            }
        }
        return true;
    }
    const TArray<FProjectText>& Texts = Translations.GetTexts().Texts;
    for (int32 Index = 0; Index < Texts.Num() && File->Status.Texts.IsValidIndex(Index); ++Index)
    {
        if (Fits(Query, Texts[Index], File->Status.Texts[Index]) || (bKeep && Texts[Index].Id == Keep))
        {
            List.Ids.Add(Texts[Index].Id);
        }
    }
    return true;
}

bool LTextListsLibrary::Fits(const FTextQuery& Query, const FProjectText& Text, const FTextStatus& Status)
{
    const bool bState = Query.Filter == ETextFilter::All || (Query.Filter == ETextFilter::Missing && Status.State == ETextState::Missing)
        || (Query.Filter == ETextFilter::Changed && Status.State == ETextState::Changed) || (Query.Filter == ETextFilter::Wrong && Status.State == ETextState::Wrong);
    return bState && FProjectTexts::IsCategoryInside(Text.Category, Query.Category) && LTextSearchLibrary::Matches(Query.Search, {Text.Source, Status.Words, Text.Key, Text.Category});
}

FString LTextListsLibrary::FindBeside(const FTextList& List, const FString& Id, int32 Step)
{
    if (List.Ids.IsEmpty())
    {
        return FString();
    }
    const int32 Index = List.Ids.Find(Id);
    return List.Ids[Index == IndexNone ? 0 : LMathLibrary::Clamp(Index + Step, 0, List.Ids.Num() - 1)];
}

FString LTextListsLibrary::FindNextLeft(const FTextList& List, const FString& Id, const MTranslations& Translations)
{
    const FTranslationFile* const File = Translations.Find(List.Query.Language);
    const int32 Start = List.Ids.Find(Id);
    for (int32 Offset = 1; File != nullptr && Offset <= List.Ids.Num(); ++Offset)
    {
        const FString& Next = List.Ids[(Start + Offset) % List.Ids.Num()];
        const int32* const Index = Translations.GetTexts().Indices.Find(Next);
        if (Index != nullptr && Next != Id && File->Status.Texts[*Index].State != ETextState::Translated)
        {
            return Next;
        }
    }
    return FString();
}

TArray<FString> LTextListsLibrary::GetParts(FStringView Source, FStringView Language)
{
    TArray<FString> Parts;
    TArray<FString> Choices;
    for (const FTextPiece& Piece : LTextFormatLibrary::Split(Source))
    {
        if (!Piece.bPlaceholder)
        {
            continue;
        }
        Parts.AddUnique(FString::Format("{{{}}}", Piece.Name));
        TArray<FString> Names = GetOptionNames(Piece.Options);
        if (!Names.ContainsByPredicate([](const FString& Name)
            {
                return !IsForNumbers(Name);
            }))
        {
            const TMap<FString, int32> Known = FindGroups(Language);
            Names.Clear();
            for (const FStringView Group : Groups)
            {
                if (Known.Contains(FString(Group)))
                {
                    Names.Add(FString(Group));
                }
            }
        }
        if (Names.Num() > 1)
        {
            Choices.AddUnique(FString::Format("{{{}|{}:}}", Piece.Name, FString::Join(Names, ":|")));
        }
    }
    Parts.Append(MoveTemp(Choices));
    return Parts;
}

TArray<FTextExample> LTextListsLibrary::GetExamples(FStringView Source, FStringView Translation, FStringView Language)
{
    // Without a choice by number in either text, nobody knows what a placeholder holds, and it can be a number
    TSet<FString> Numbered;
    TSet<FString> Chosen;
    for (const FStringView Words : {Source, Translation})
    {
        for (const FTextPiece& Piece : LTextFormatLibrary::Split(Words))
        {
            for (const FString& Name : GetOptionNames(Piece.Options))
            {
                Chosen.Add(FString(Piece.Name));
                if (Name != "other" && IsForNumbers(Name))
                {
                    Numbered.Add(FString(Piece.Name));
                }
            }
        }
    }
    TArray<FString> Counts = LTextFormatLibrary::GetPlaceholders(Translation);
    Counts.RemoveAll([&Numbered, &Chosen](const FString& Name)
    {
        return Numbered.IsEmpty() ? Chosen.Contains(Name) : !Numbered.Contains(Name);
    });
    TArray<FTextExample> Examples;
    if (Counts.IsEmpty())
    {
        return Examples;
    }
    TArray<int32> Numbers = {1, 5};
    for (const auto& [Group, Number] : FindGroups(Language))
    {
        const bool bShown = Numbers.ContainsByPredicate([&Group, Language](int32 Each)
        {
            return LPluralRulesLibrary::GetGroup(Language, FString::Format("{}", Each)) == Group;
        });
        if (!bShown && Number > 0)
        {
            Numbers.Add(Number);
        }
    }
    Numbers.Sort();
    for (const int32 Number : Numbers)
    {
        FTextExample& Example = Examples.Emplace();
        Example.Number = FString::Format("{}", Number);
        Example.Words = LTextFormatLibrary::Format(Translation, Language, [&Counts, &Example](FStringView Name)
        {
            FTextValue Value;
            Value.Words = Example.Number;
            return Counts.Contains(FString(Name)) ? TOptional<FTextValue>(Value) : TOptional<FTextValue>();
        });
    }
    return Examples;
}

TArray<FString> LTextListsLibrary::GetOptionNames(FStringView Options)
{
    TArray<FString> Names;
    for (const FString& Option : FString(Options).Split("|", true))
    {
        const int32 Colon = Option.Find(":");
        if (Colon != IndexNone)
        {
            Names.Add(Option.Left(Colon));
        }
    }
    return Names;
}

bool LTextListsLibrary::IsForNumbers(const FString& Name)
{
    return Name.ToInt64().IsSet() || TArrayView<const FStringView>(Groups).Contains(Name);
}

TMap<FString, int32> LTextListsLibrary::FindGroups(FStringView Language)
{
    TMap<FString, int32> Found;
    for (int32 Number = 1; Number <= HighestExample; ++Number)
    {
        const FString Group = FString(LPluralRulesLibrary::GetGroup(Language, FString::Format("{}", Number)));
        if (!Found.Contains(Group))
        {
            Found.Add(Group, Number);
        }
    }
    if (!Found.Contains("other"))
    {
        Found.Add("other", 0);
    }
    return Found;
}
