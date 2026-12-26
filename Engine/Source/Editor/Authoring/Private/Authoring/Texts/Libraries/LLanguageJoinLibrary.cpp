#include "Authoring/Texts/Libraries/LLanguageJoinLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"

// What an old translation shares with a text that has the same words. The sum says how well it fits
static constexpr int32 SamePlace = 1;
static constexpr int32 SameCategory = 2;

// What is after the category: the last part of a key, or the hash of the words, which is then always the same
static constexpr int32 SameName = 4;

TArray<FMovedTranslation> LLanguageJoinLibrary::MoveAlong(const FProjectTexts& Texts, FLanguage& Language)
{
    // An entry without a translation and a note has nothing to give, and nothing to lose
    const TArray<FLanguageText>& From = Language.Texts;
    TSet<FString> Filled;
    FEntries Entries;
    for (int32 Index = 0; Index < From.Num(); ++Index)
    {
        const FLanguageText& Entry = From[Index];
        if (Entry.Text.IsEmpty() && Entry.Note.IsEmpty())
        {
            continue;
        }
        Filled.Add(Entry.Id);
        if (!Entry.Source.IsEmpty())
        {
            Entries.Sources.FindOrAdd(Entry.Source).Add(Index);
            Entries.Places.FindOrAdd(Entry.Place).Add(Index);
        }
    }
    const FUnread Unread = FindUnread(Texts);
    TArray<FMovedTranslation> Moved;
    TArray<FLanguageText> Added;
    TSet<FString> Replaced;
    const auto MoveEach = [&](const auto& FindOld)
    {
        for (const FProjectText& Text : Texts.Texts)
        {
            const int32 Old = Filled.Contains(Text.Id) ? IndexNone : FindOld(Text);
            if (Old == IndexNone)
            {
                continue;
            }

            // What another text still uses, or may use, stays and is copied. An entry knows only one of its places, so any damaged file may use it
            const FLanguageText& Before = From[Old];
            const bool bMayBeUsed = IsUnsure(Texts, Unread, Before) || (!IsKey(Before.Id) && !Unread.Assets.IsEmpty());
            if (Texts.Find(Before.Id) == nullptr && !bMayBeUsed)
            {
                Entries.Taken.Add(Old);
                Replaced.Add(Before.Id);
            }
            Replaced.Add(Text.Id);
            Filled.Add(Text.Id);
            Added.Add(Before);
            Added.Last().Id = Text.Id;
            Moved.Add(FMovedTranslation(Before.Id, Text.Id));
        }
    };

    // The same words first, from the best fit to none. One with the same name and category would have the same id
    for (int32 Fit = SameName + SamePlace; Fit >= 0; --Fit)
    {
        MoveEach([&](const FProjectText& Text)
        {
            return FindSameWords(Texts, Text, From, Entries, Fit, false);
        });
    }

    // Texts that shared one id and have an id each now all had its translation
    MoveEach([&](const FProjectText& Text)
    {
        return FindSameWords(Texts, Text, From, Entries, SameName, true);
    });
    MoveEach([&](const FProjectText& Text)
    {
        return FindSamePlace(Texts, Text, From, Entries);
    });
    Language.Texts.RemoveAll([&Replaced](const FLanguageText& Entry)
    {
        return Replaced.Contains(Entry.Id);
    });
    Language.Texts.Append(MoveTemp(Added));

    // The places that the next change of words is found by
    for (FLanguageText& Entry : Language.Texts)
    {
        const FProjectText* const Text = Texts.Find(Entry.Id);
        const bool bPlaced = Text == nullptr || Text->Places.ContainsByPredicate([&Entry](const FTextPlace& Place)
        {
            return Place.ToText() == Entry.Place;
        });
        if (!bPlaced)
        {
            Entry.Place = Text->Places[0].ToText();
        }
    }
    return Moved;
}

FLanguageStatus LLanguageJoinLibrary::Check(const FProjectTexts& Texts, const FLanguage& Language, const TArray<FLanguage>& Languages, FStringView SourceLanguage)
{
    // The languages that a game looks in, one after the other
    TArray<const FLanguage*> Searched = {&Language};
    FStringView Code = SLocalizationSubsystem::GetParent(Language.Code);
    for (; !Code.IsEmpty() && !Code.Equals(SourceLanguage, ECaseSensitivity::Insensitive); Code = SLocalizationSubsystem::GetParent(Code))
    {
        const FLanguage* const Parent = Languages.FindByPredicate([Code](const FLanguage& Each)
        {
            return Each.Code.Equals(Code, ECaseSensitivity::Insensitive);
        });
        if (Parent != nullptr)
        {
            Searched.Add(Parent);
        }
    }
    TArray<TMap<FString, const FLanguageText*>> Entries;
    for (const FLanguage* const Each : Searched)
    {
        TMap<FString, const FLanguageText*>& Ids = Entries.Emplace();
        for (const FLanguageText& Entry : Each->Texts)
        {
            Ids.Add(Entry.Id, &Entry);
        }
    }
    FLanguageStatus Status;
    for (const FProjectText& Text : Texts.Texts)
    {
        const auto IsSeen = [](const FTextStatus& Each)
        {
            return Each.State == ETextState::Translated || Each.State == ETextState::Wrong;
        };
        FTextStatus& Best = Status.Texts.Emplace(CheckText(Text, Entries[0].FindRef(Text.Id), Language.Code));
        for (int32 Index = 1; Index < Searched.Num() && !IsSeen(Best); ++Index)
        {
            FTextStatus Parent = CheckText(Text, Entries[Index].FindRef(Text.Id), Searched[Index]->Code);
            if (IsSeen(Parent))
            {
                Best = MoveTemp(Parent);
            }
        }

        // The source text is right for a language whose parent it is in
        if (!Code.IsEmpty() && !IsSeen(Best))
        {
            Best = FTextStatus();
            Best.State = ETextState::Translated;
            Best.Words = Text.Source;
            Best.Language = FString(SourceLanguage);
        }
    }
    const FUnread Unread = FindUnread(Texts);
    for (const FLanguageText& Entry : Language.Texts)
    {
        if (Texts.Find(Entry.Id) == nullptr)
        {
            (IsUnsure(Texts, Unread, Entry) ? Status.Unsure : Status.Unused).Add(Entry);
        }
    }
    Status.Coverage = Count(Texts, Status.Texts);
    return Status;
}

FTextStatus LLanguageJoinLibrary::CheckText(const FProjectText& Text, const FLanguageText* Translation, FStringView Code)
{
    FTextStatus Status;
    if (Translation == nullptr || Translation->Text.IsEmpty())
    {
        Status.State = LTextFormatLibrary::HasWords(Text.Source) ? ETextState::Missing : ETextState::Translated;
        return Status;
    }
    Status.Words = Translation->Text;
    Status.Language = FString(Code);
    Status.Mistakes = LTextFormatLibrary::FindTranslationMistakes(Text.Source, Translation->Text, Code);
    if (!Translation->Source.IsEmpty() && Translation->Source != Text.Source)
    {
        Status.State = ETextState::Changed;
        Status.OldSource = Translation->Source;
        return Status;
    }
    Status.State = Status.Mistakes.IsEmpty() ? ETextState::Translated : ETextState::Wrong;
    return Status;
}

int32 LLanguageJoinLibrary::FindSameWords(const FProjectTexts& Texts, const FProjectText& Text, const TArray<FLanguageText>& From, const FEntries& Entries, int32 LeastFit, bool bTaken)
{
    int32 Best = IndexNone;
    int32 BestFit = LeastFit;
    bool bClear = true;
    const TArray<int32>* const Same = Entries.Sources.Find(Text.Source);
    for (const int32 Index : Same != nullptr ? *Same : TArray<int32>())
    {
        const FLanguageText& Old = From[Index];
        const int32 Fit = GetFit(Text, Old);
        if (Fit < BestFit || Texts.Find(Old.Id) != nullptr || (!bTaken && Entries.Taken.Contains(Index)))
        {
            continue;
        }
        if (Best == IndexNone || Fit > BestFit)
        {
            Best = Index;
            BestFit = Fit;
            bClear = true;
        }
        else
        {
            bClear = bClear && Old.Text == From[Best].Text && Old.Note == From[Best].Note;
        }
    }
    return bClear ? Best : IndexNone;
}

int32 LLanguageJoinLibrary::FindSamePlace(const FProjectTexts& Texts, const FProjectText& Text, const TArray<FLanguageText>& From, const FEntries& Entries)
{
    // A key stays when its words change, so other words have another key on purpose
    if (!Text.Key.IsEmpty())
    {
        return IndexNone;
    }
    for (const FTextPlace& Each : Text.Places)
    {
        const FString Place = Each.ToText();
        const TArray<int32>* const Same = Entries.Places.Find(Place);
        for (const int32 Index : Same != nullptr ? *Same : TArray<int32>())
        {
            if (!Entries.Taken.Contains(Index) && !IsInList(Texts, From[Index], Place))
            {
                return Index;
            }
        }
    }
    return IndexNone;
}

int32 LLanguageJoinLibrary::GetFit(const FProjectText& Text, const FLanguageText& Old)
{
    const bool bKey = IsKey(Old.Id);
    const int32 End = bKey ? Old.Id.FindLast(".") : Old.Id.Find("#");
    const bool bName = bKey == IsKey(Text.Id) && Old.Id.RightChop(End) == Text.Id.RightChop(Text.Category.Len());
    const bool bPlace = Text.Places.ContainsByPredicate([&Old](const FTextPlace& Place)
    {
        return Place.ToText() == Old.Place;
    });
    return (bName ? SameName : 0) + (Old.Id.Left(End) == Text.Category ? SameCategory : 0) + (bPlace ? SamePlace : 0);
}

bool LLanguageJoinLibrary::IsInList(const FProjectTexts& Texts, const FLanguageText& Old, const FString& Place)
{
    const FProjectText* const Used = Texts.Find(Old.Id);
    return Used != nullptr && Used->Places.ContainsByPredicate([List = GetList(Place)](const FTextPlace& Other)
    {
        return GetList(Other.ToText()) == List;
    });
}

LLanguageJoinLibrary::FUnread LLanguageJoinLibrary::FindUnread(const FProjectTexts& Texts)
{
    FUnread Unread;
    for (const FTextProblem& Problem : Texts.Problems)
    {
        // An asset whose head is damaged has no id
        const bool bAsset = Problem.Place.Asset.IsValid() || LAssetFileLibrary::IsAssetPath(Problem.Place.File);
        if (Problem.bUnread && bAsset)
        {
            Unread.Assets.Add(Problem.Place.Owner);
        }
        Unread.bCode = Unread.bCode || (Problem.bUnread && !bAsset);
    }
    for (const FUnknownText& Unknown : Texts.Unknown)
    {
        Unread.Words.Add(Unknown.Words);
        Unread.Places.Add(Unknown.Place.ToText());
    }
    return Unread;
}

bool LLanguageJoinLibrary::IsUnsure(const FProjectTexts& Texts, const FUnread& Unread, const FLanguageText& Entry)
{
    // A mark that cannot be read can have any key, and a file any of the texts that were found in it before
    const int32 End = Entry.Place.Find(": ");
    const FString Owner = End != IndexNone ? Entry.Place.Left(End) : Entry.Place;
    const bool bDamaged = IsKey(Entry.Id) ? Unread.bCode : Unread.Assets.Contains(Owner) || (Owner.IsEmpty() && !Unread.Assets.IsEmpty());
    if (bDamaged || Unread.Words.Contains(Entry.Source) || Unread.Places.Contains(Entry.Place))
    {
        return true;
    }

    // A default names its type first
    if (Owner != FTextPlace::DefaultsOwner)
    {
        return false;
    }
    const FString Path = Entry.Place.RightChop(End + 2);
    return !Texts.Types.Contains(Path.Left(LMathLibrary::Max(Path.Find("."), 0)));
}

FString LLanguageJoinLibrary::GetList(FStringView Place)
{
    FString List;
    bool bIndex = false;
    for (const char Character : Place)
    {
        bIndex = bIndex && Character != ']';
        if (!bIndex)
        {
            List += Character;
        }
        bIndex = bIndex || Character == '[';
    }
    return List;
}

TArray<FTextCoverage> LLanguageJoinLibrary::Count(const FProjectTexts& Texts, const TArray<FTextStatus>& Status)
{
    TMap<FString, FTextCoverage> Categories;
    Categories.FindOrAdd(FString());
    for (int32 Index = 0; Index < Status.Num(); ++Index)
    {
        // The category itself, then each one around it, then the project
        FString Category = Texts.Texts[Index].Category;
        while (true)
        {
            FTextCoverage& Coverage = Categories.FindOrAdd(Category);
            const ETextState State = Status[Index].State;
            Coverage.Category = Category;
            ++Coverage.Texts;
            Coverage.Translated += State == ETextState::Translated ? 1 : 0;
            Coverage.Changed += State == ETextState::Changed ? 1 : 0;
            Coverage.Wrong += State == ETextState::Wrong ? 1 : 0;
            Coverage.Missing += State == ETextState::Missing ? 1 : 0;
            if (Category.IsEmpty())
            {
                break;
            }
            Category = Category.Left(LMathLibrary::Max(Category.FindLast("."), 0));
        }
    }
    TArray<FTextCoverage> Sorted;
    for (const auto& [Category, Coverage] : Categories)
    {
        Sorted.Add(Coverage);
    }
    Sorted.Sort([](const FTextCoverage& Left, const FTextCoverage& Right)
    {
        return FProjectTexts::IsCategoryBefore(Left.Category, Right.Category);
    });
    return Sorted;
}
