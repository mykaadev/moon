#include "LocalizationEditor/Translations/Libraries/LTranslationFilesLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Authoring/Texts/Libraries/LLanguageJoinLibrary.h"
#include "Localization/Libraries/LLanguageFileLibrary.h"

void LTranslationFilesLibrary::Refresh(FTranslationFile& File, FTranslationJoin& Join)
{
    TResult<FString> Data = LAssetFileLibrary::LoadText(File.Path);
    const bool bSame = File.bRead && Data.IsOk() && *Data == File.Data;
    if (!bSame)
    {
        TResult<FLanguage> Parsed = Data.IsOk() ? LLanguageFileLibrary::Parse(*Data, File.Title) : TResult<FLanguage>(Data.GetError());
        File.bRead = Parsed.IsOk();
        File.Problem = Parsed.IsOk() ? FString() : Parsed.GetError().Message;
        if (Parsed.IsOk())
        {
            TakeData(File, Data.StealValue(), Parsed.StealValue(), Join);
            return;
        }
    }
    if (Join.bTextsChanged)
    {
        (void)LLanguageJoinLibrary::MoveAlong(Join.Texts, File.Saved);
        MoveAlong(File, Join);
        CountMoved(File);
    }
}

void LTranslationFilesLibrary::TakeData(FTranslationFile& File, FString Data, FLanguage Parsed, FTranslationJoin& Join)
{
    TArray<FTranslationChange> Edits = File.HasEdits() ? FindEdits(File) : TArray<FTranslationChange>();
    SetSaved(File, MoveTemp(Parsed), MoveTemp(Data));
    File.Language = File.Saved;
    MoveAlong(File, Join);
    File.Saved = File.Language;
    CountMoved(File);
    Follow(Edits, Join.Moves);
    for (const FTranslationChange& Edit : Edits)
    {
        const TOptional<FLanguageText> Theirs = GetEntry(File, Edit.Id);
        if (!IsSame(Theirs, Edit.Before) && !IsSame(Theirs, Edit.After))
        {
            FTranslationChange& Both = Join.Both.Emplace(Edit);
            Both.Before = Theirs;
        }
        PutEntry(File, Edit.Id, Edit.After);
    }
    if (Join.bTextsChanged && !Edits.IsEmpty())
    {
        // Now also the translations that the file does not have yet
        MoveAlong(File, Join);
        Follow(Join.Both, Join.Moves);
    }
}

void LTranslationFilesLibrary::MoveAlong(FTranslationFile& File, FTranslationJoin& Join)
{
    const TArray<FMovedTranslation> Moved = LLanguageJoinLibrary::MoveAlong(Join.Texts, File.Language);
    Index(File);
    TMap<FString, FString>& Moves = Join.Moves.FindOrAdd(File.Asset);
    for (const FMovedTranslation& Each : Moved)
    {
        // One that another text still uses was only copied
        if (!File.Indices.Contains(Each.From) && !Moves.Contains(Each.From))
        {
            Moves.Add(Each.From, Each.To);
        }
    }
}

void LTranslationFilesLibrary::Follow(TArray<FTranslationChange>& Changes, const TMap<FAssetId, TMap<FString, FString>>& Moves)
{
    for (FTranslationChange& Change : Changes)
    {
        const TMap<FString, FString>* const OfFile = Moves.Find(Change.File);
        const FString* const Now = OfFile != nullptr ? OfFile->Find(Change.Id) : nullptr;
        if (Now == nullptr)
        {
            continue;
        }
        Change.Id = *Now;
        for (TOptional<FLanguageText>* const Entry : {&Change.Before, &Change.After})
        {
            if (Entry->IsSet())
            {
                (*Entry)->Id = *Now;
            }
        }
    }
}

void LTranslationFilesLibrary::Check(TArray<FTranslationFile>& Files, const FProjectTexts& Texts, FStringView SourceLanguage)
{
    TArray<FLanguage> Languages;
    for (const FTranslationFile& File : Files)
    {
        if (File.IsLanguage() && !File.Language.Code.Equals(SourceLanguage, ECaseSensitivity::Insensitive))
        {
            Languages.Add(File.Language);
        }
    }
    for (FTranslationFile& File : Files)
    {
        File.Status = File.IsLanguage() ? LLanguageJoinLibrary::Check(Texts, File.Language, Languages, SourceLanguage) : FLanguageStatus();
    }
}

void LTranslationFilesLibrary::CheckText(TArray<FTranslationFile>& Files, const FProjectTexts& Texts, const FString& Id, FStringView SourceLanguage)
{
    const int32* const Index = Texts.Indices.Find(Id);
    if (Index == nullptr)
    {
        return;
    }

    // A project of this text, in languages that have nothing else
    FProjectTexts One;
    One.Texts.Add(Texts.Texts[*Index]);
    One.Indices.Add(Id, 0);
    TArray<FLanguage> Languages;
    for (const FTranslationFile& File : Files)
    {
        FLanguage& Language = Languages.Emplace();
        Language.Code = File.IsLanguage() ? File.Language.Code : FString();
        if (const FLanguageText* const Entry = File.Find(Id))
        {
            Language.Texts.Add(*Entry);
        }
    }
    for (int32 File = 0; File < Files.Num(); ++File)
    {
        FLanguageStatus& Status = Files[File].Status;
        if (Status.Texts.IsValidIndex(*Index))
        {
            Count(Status, One.Texts[0].Category, Status.Texts[*Index].State, -1);
            Status.Texts[*Index] = LLanguageJoinLibrary::Check(One, Languages[File], Languages, SourceLanguage).Texts[0];
            Count(Status, One.Texts[0].Category, Status.Texts[*Index].State, 1);
        }
    }
}

void LTranslationFilesLibrary::SetEntries(FTranslationFile& File, const TArray<FTranslationChange>& Changes, bool bBack, const FProjectTexts& Texts)
{
    TSet<FString> Unused;
    for (const FTranslationChange& Each : Changes)
    {
        PutEntry(File, Each.Id, bBack ? Each.Before : Each.After);
        if (Texts.Find(Each.Id) == nullptr)
        {
            Unused.Add(Each.Id);
        }
    }
    if (Unused.IsEmpty())
    {
        return;
    }
    const auto IsChanged = [&Unused](const FLanguageText& Entry)
    {
        return Unused.Contains(Entry.Id);
    };
    File.Status.Unused.RemoveAll(IsChanged);
    File.Status.Unsure.RemoveAll(IsChanged);
    for (const FTranslationChange& Each : Changes)
    {
        const FLanguageText* const Entry = Unused.Contains(Each.Id) ? File.Find(Each.Id) : nullptr;
        if (Entry != nullptr)
        {
            File.Status.Unused.Add(*Entry);
        }
    }
}

void LTranslationFilesLibrary::Count(FLanguageStatus& Status, FStringView Category, ETextState State, int32 By)
{
    for (FTextCoverage& Coverage : Status.Coverage)
    {
        if (!FProjectTexts::IsCategoryInside(Category, Coverage.Category))
        {
            continue;
        }
        switch (State)
        {
        case ETextState::Translated:
            Coverage.Translated += By;
            break;
        case ETextState::Changed:
            Coverage.Changed += By;
            break;
        case ETextState::Wrong:
            Coverage.Wrong += By;
            break;
        case ETextState::Missing:
            Coverage.Missing += By;
            break;
        }
    }
}

void LTranslationFilesLibrary::PutEntry(FTranslationFile& File, const FString& Id, const TOptional<FLanguageText>& Entry)
{
    TArray<FLanguageText>& Entries = File.Language.Texts;
    const int32* const Found = File.Indices.Find(Id);
    if (Entry.IsSet() && Found != nullptr)
    {
        Entries[*Found] = Entry.GetValue();
    }
    else if (Entry.IsSet())
    {
        File.Indices.FindOrAdd(Id) = Entries.Add(Entry.GetValue());
    }
    else if (Found != nullptr)
    {
        // The last one takes its place, as the file sorts them anyway
        const int32 Place = *Found;
        File.Indices.FindOrAdd(Entries.Last().Id) = Place;
        File.Indices.Remove(Id);
        Entries.RemoveAtSwap(Place);
    }
}

TOptional<FLanguageText> LTranslationFilesLibrary::GetEntry(const FTranslationFile& File, const FString& Id)
{
    const FLanguageText* const Entry = File.Find(Id);
    return Entry != nullptr ? TOptional<FLanguageText>(*Entry) : TOptional<FLanguageText>();
}

TArray<FTranslationChange> LTranslationFilesLibrary::FindEdits(const FTranslationFile& File)
{
    TMap<FString, int32> Before;
    for (int32 Entry = 0; Entry < File.Saved.Texts.Num(); ++Entry)
    {
        Before.FindOrAdd(File.Saved.Texts[Entry].Id) = Entry;
    }
    TArray<FTranslationChange> Edits;
    const auto Add = [&File, &Edits](const FString& Id, const TOptional<FLanguageText>& Old, const TOptional<FLanguageText>& New)
    {
        if (!IsSame(Old, New))
        {
            Edits.Add(FTranslationChange(File.Asset, Id, Old, New));
        }
    };
    for (const FLanguageText& Entry : File.Language.Texts)
    {
        const int32* const Old = Before.Find(Entry.Id);
        Add(Entry.Id, Old != nullptr ? TOptional<FLanguageText>(File.Saved.Texts[*Old]) : TOptional<FLanguageText>(), Entry);
    }
    for (const FLanguageText& Entry : File.Saved.Texts)
    {
        if (!File.Indices.Contains(Entry.Id))
        {
            Add(Entry.Id, Entry, {});
        }
    }
    return Edits;
}

bool LTranslationFilesLibrary::IsSame(const TOptional<FLanguageText>& A, const TOptional<FLanguageText>& B)
{
    // The place follows the project by itself
    if (!A.IsSet() || !B.IsSet())
    {
        return A.IsSet() == B.IsSet();
    }
    return A->Source == B->Source && A->Text == B->Text && A->Note == B->Note;
}

void LTranslationFilesLibrary::SetSaved(FTranslationFile& File, FLanguage Written, FString Data)
{
    File.Ids.Clear();
    for (const FLanguageText& Entry : Written.Texts)
    {
        File.Ids.Add(Entry.Id);
    }
    File.Saved = MoveTemp(Written);
    File.Data = MoveTemp(Data);
    File.MovedCount = 0;
}

void LTranslationFilesLibrary::Index(FTranslationFile& File)
{
    File.Indices.Clear();
    File.Indices.Reserve(File.Language.Texts.Num());
    for (int32 Entry = 0; Entry < File.Language.Texts.Num(); ++Entry)
    {
        File.Indices.FindOrAdd(File.Language.Texts[Entry].Id) = Entry;
    }
}

void LTranslationFilesLibrary::CountMoved(FTranslationFile& File)
{
    File.MovedCount = 0;
    for (const FLanguageText& Entry : File.Saved.Texts)
    {
        File.MovedCount += File.Ids.Contains(Entry.Id) ? 0 : 1;
    }
}

FStringView LTranslationFilesLibrary::GetComment(FStringView Data)
{
    int32 Start = 0;
    int32 End = 0;
    while (Start < Data.Len() && Data[Start] != '[')
    {
        const int32 Break = Data.Find("\n", ECaseSensitivity::Sensitive, Start);
        const int32 Next = Break == IndexNone ? Data.Len() : Break + 1;
        End = Data[Start] == '#' ? Next : End;
        Start = Next;
    }
    return Data.Left(End);
}
