#include "LocalizationEditor/Translations/Objects/MTranslations.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Localization/Libraries/LLanguageFileLibrary.h"
#include "Localization/Libraries/LTestLanguageLibrary.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "LocalizationEditor/Translations/Libraries/LCommonLanguagesLibrary.h"
#include "LocalizationEditor/Translations/Libraries/LTranslationFilesLibrary.h"

static constexpr FLogCategory LogTranslations = FLogCategory("Translations");

MTranslations::MTranslations(MAssetRegistry& InAssets, const MComponentRegistry& InTypes, MJobSystem& InJobs)
    : Assets(InAssets)
    , Jobs(InJobs)
    , ProjectDirectory(LPathLibrary::GetDirectory(LPathLibrary::Normalize(InAssets.GetContentDirectory())))
    , Search(InAssets, InTypes, LPathLibrary::Combine(ProjectDirectory, "Source"), InJobs)
    , AssetsCount(InAssets.GetChangeCount())
{
}

MTranslations::~MTranslations()
{
    SaveNow();
    for (const FTranslationFile* const File : GetFiles())
    {
        if (File->HasEdits())
        {
            KeepEdits(*File);
        }
    }
}

void MTranslations::SetSourceLanguage(FStringView Code)
{
    if (SourceLanguage != Code)
    {
        SourceLanguage = FString(Code);
        bJoinWanted = true;
    }
}

void MTranslations::Update(float DeltaTime)
{
    FollowAssets();
    if (!MJobSystem::IsDone(Job))
    {
        return;
    }
    FinishJoin();
    FinishSave();
    for (FTranslationFile* const File : GetFiles())
    {
        File->SecondsToSave = LMathLibrary::Max(File->SecondsToSave - DeltaTime, 0.0f);
    }
    Search.Update();
    if (!IsReady() && Search.IsBusy())
    {
        return;
    }
    if (bJoinWanted || Search.GetChangeCount() != TextsCount)
    {
        StartJoin();
        return;
    }
    StartSave(false);
}

void MTranslations::Finish()
{
    FinishJob();
    FollowAssets();
    Search.Finish();
    if (bJoinWanted || Search.GetChangeCount() != TextsCount)
    {
        StartJoin();
        FinishJob();
    }
    SaveNow();
}

void MTranslations::FollowAssets()
{
    if (Assets.GetChangeCount() == AssetsCount)
    {
        return;
    }
    const TArray<FAssetId> Changed = Assets.GetChangedAssets(AssetsCount);
    AssetsCount = Assets.GetChangeCount();
    for (const FAssetId Id : Changed)
    {
        const FAssetEntry* const Entry = Assets.FindAsset(Id);
        const bool bKnown = FindFile(Id) != nullptr;
        const bool bLanguage = Entry != nullptr ? Entry->Type == FLocalizationAssetTypes::Language : bKnown;
        bJoinWanted |= bLanguage;

        // Of the language files, the search tells those that the registry cannot read
        if (!bLanguage || bKnown != (Entry != nullptr))
        {
            Search.Refresh();
        }
    }
}

void MTranslations::StartJoin()
{
    bJoinWanted = false;
    Join = MakeUnique<FTranslationJoin>();
    Join->SourceLanguage = SourceLanguage;
    Join->TextsCount = Search.GetChangeCount();
    Join->bTextsChanged = bMoveWanted || Search.GetChangeCount() != TextsCount || SourceLanguage != JoinedSourceLanguage;
    bMoveWanted = false;
    for (const FAssetEntry& Entry : Assets.GetEntries(FLocalizationAssetTypes::Language))
    {
        FTranslationFile& File = Join->Files.Emplace();
        File.Asset = Entry.Id;
        File.Path = Entry.File;
        File.Title = Assets.GetDisplayPath(Entry);
    }
    Job = Jobs.Start(1, 1, [this, Out = Join.Get()](int32, int32, int32)
    {
        RunJoin(*Out);
    });
}

void MTranslations::RunJoin(FTranslationJoin& Out) const
{
    TArray<const FTranslationFile*> Known;
    bool bSame = !Out.bTextsChanged && Out.Files.Num() == Languages.Num() + (Source.Asset.IsValid() ? 1 : 0);
    for (const FTranslationFile& File : Out.Files)
    {
        const auto IsIt = [&File](const FTranslationFile& Each)
        {
            return Each.Asset == File.Asset;
        };
        Known.Add(IsIt(Source) ? &Source : Languages.FindByPredicate(IsIt));
        const FTranslationFile* const Old = Known.Last();
        if (bSame)
        {
            const TResult<FString> Data = LAssetFileLibrary::LoadText(File.Path);
            bSame = Old != nullptr && Old->bRead && Old->Path == File.Path && Data.IsOk() && *Data == Old->Data;
        }
    }
    if (bSame)
    {
        return;
    }
    Out.bChanged = true;
    Out.Texts = Search.GetTexts();
    for (int32 Index = 0; Index < Out.Files.Num(); ++Index)
    {
        FTranslationFile& File = Out.Files[Index];
        if (Known[Index] != nullptr)
        {
            const FString Path = File.Path;
            const FString Title = File.Title;
            File = *Known[Index];
            File.Path = Path;
            File.Title = Title;
        }
        LTranslationFilesLibrary::Refresh(File, Out);
    }
    SortFiles(Out);
    LTranslationFilesLibrary::Check(Out.Files, Out.Texts, Out.SourceLanguage);
}

void MTranslations::SortFiles(FTranslationJoin& Out)
{
    // The game takes the first of two files with the same language
    for (int32 Index = 0; Index < Out.Files.Num(); ++Index)
    {
        FTranslationFile& File = Out.Files[Index];
        File.Twin.Clear();
        for (int32 Before = 0; Before < Index && File.Twin.IsEmpty() && !File.Language.Code.IsEmpty(); ++Before)
        {
            if (Out.Files[Before].Language.Code.Equals(File.Language.Code, ECaseSensitivity::Insensitive))
            {
                File.Twin = Out.Files[Before].Title;
            }
        }
    }
    Out.Files.StableSort([](const FTranslationFile& A, const FTranslationFile& B)
    {
        return A.GetName().ToLower() < B.GetName().ToLower();
    });
}

void MTranslations::FinishJob()
{
    Jobs.WaitOwn(Job);
    FinishJoin();
    FinishSave();
}

void MTranslations::FinishJoin()
{
    if (!Join.IsValid())
    {
        return;
    }
    const TUniquePtr<FTranslationJoin> New = MoveTemp(Join);
    TextsCount = New->TextsCount;
    JoinedSourceLanguage = New->SourceLanguage;
    if (!New->bChanged && JoinCount > 0)
    {
        return;
    }
    TArray<FAssetId> Repaired;
    for (const FTranslationFile& File : New->Files)
    {
        const FTranslationFile* const Old = FindFile(File.Asset);
        if (File.bRead && (Old == nullptr || !Old->bRead))
        {
            Repaired.Add(File.Asset);
        }
        if (!File.bRead && (Old == nullptr || Old->bRead))
        {
            Messages.Add(FString::Format("{} cannot be read, so nothing is written to it until it is repaired.", File.Title));
        }
    }
    for (const FTranslationFile* const Old : GetFiles())
    {
        const bool bGone = !New->Files.ContainsByPredicate([Old](const FTranslationFile& File)
        {
            return File.Asset == Old->Asset;
        });
        if (bGone && Old->HasEdits())
        {
            KeepEdits(*Old);
        }
    }
    Texts = MoveTemp(New->Texts);
    TSet<FString> Categories;
    for (const FProjectText& Text : Texts.Texts)
    {
        const int32 Dot = Text.Category.Find(".");
        Categories.Add(Dot == IndexNone ? Text.Category : Text.Category.Left(Dot));
    }
    Categories.Remove(FString());
    CategoryCount = Categories.Num();
    Languages = MoveTemp(New->Files);
    Source = FTranslationFile();
    const int32 SourceIndex = Languages.IndexOfByPredicate([this](const FTranslationFile& File)
    {
        return File.IsLanguage() && File.Language.Code.Equals(JoinedSourceLanguage, ECaseSensitivity::Insensitive);
    });
    if (SourceIndex != IndexNone)
    {
        Source = MoveTemp(Languages[SourceIndex]);
        Languages.RemoveAt(SourceIndex);
    }
    ++JoinCount;
    bStepOpen = false;
    for (TArray<FTranslationStep>* const Steps : {&Done, &Undone})
    {
        for (FTranslationStep& Step : *Steps)
        {
            LTranslationFilesLibrary::Follow(Step.Changes, New->Moves);
        }
    }
    KeepBoth(New->Both);
    for (const FAssetId Id : Repaired)
    {
        TakeKeptEdits(*FindFile(Id));
    }
}

void MTranslations::KeepBoth(const TArray<FTranslationChange>& Both)
{
    for (const FTranslationFile* const File : GetFiles())
    {
        FTranslationStep Step;
        for (const FTranslationChange& Change : Both)
        {
            if (Change.File == File->Asset)
            {
                Step.Changes.Add(Change);
            }
        }
        if (!Step.Changes.IsEmpty())
        {
            Messages.Add(FString::Format("{} changed outside of the editor too. Yours stay; Undo takes theirs.",
                FString::FormatCount(Step.Changes.Num(), FString::Format("text that you changed in {}", File->GetName()),
                    FString::Format("texts that you changed in {}", File->GetName()))));
            Step.Label = FString::Format("your texts over others in {}", File->GetName());
            AddStep(MoveTemp(Step));
        }
    }
}

bool MTranslations::HasEdits() const
{
    return Source.HasEdits() || Languages.ContainsByPredicate([](const FTranslationFile& File)
    {
        return File.HasEdits();
    });
}

const FTranslationFile* MTranslations::Find(FStringView Code) const
{
    return Languages.FindByPredicate([Code](const FTranslationFile& File)
    {
        return File.IsLanguage() && File.Language.Code.Equals(Code, ECaseSensitivity::Insensitive);
    });
}

FString MTranslations::GetSourceName() const
{
    return Source.Asset.IsValid() ? Source.GetName() : LCommonLanguagesLibrary::GetName(SourceLanguage);
}

FString MTranslations::GetNote(const FString& Id) const
{
    const FLanguageText* const Entry = Source.Find(Id);
    return Entry != nullptr ? Entry->Note : FString();
}

TArray<FTranslationFile*> MTranslations::GetFiles()
{
    TArray<FTranslationFile*> Files;
    for (FTranslationFile& File : Languages)
    {
        Files.Add(&File);
    }
    if (Source.Asset.IsValid())
    {
        Files.Add(&Source);
    }
    return Files;
}

FTranslationFile* MTranslations::FindFile(FAssetId Asset)
{
    for (FTranslationFile* const File : GetFiles())
    {
        if (File->Asset == Asset)
        {
            return File;
        }
    }
    return nullptr;
}

TResult<FTranslationFile*> MTranslations::FindToChange(FString Code)
{
    if (Join.IsValid())
    {
        FinishJob();
    }
    const FTranslationFile* const Found = Find(Code);
    if (Found == nullptr)
    {
        return MakeError("The project has no translations for the language '{}'. Add the language first.", Code);
    }
    ENGINE_RETURN_IF_ERROR(CheckCanChange(*Found));
    return FindFile(Found->Asset);
}

TResult<void> MTranslations::CheckCanChange(const FTranslationFile& File) const
{
    const FAssetEntry* const Entry = Assets.FindAsset(File.Asset);
    if (Entry == nullptr)
    {
        return MakeError("{} is gone, so nothing can be written to it.", File.Title);
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    if (!File.bRead)
    {
        return MakeError("{} cannot be read, so nothing is written to it. Repair it first: {}", File.Title, File.Problem);
    }
    return {};
}

TResult<void> MTranslations::SetTranslation(FStringView Code, const FString& Id, FStringView Words)
{
    const TResult<FTranslationFile*> File = FindToChange(FString(Code));
    ENGINE_RETURN_IF_ERROR(File);
    const FProjectText* const Text = Texts.Find(Id);
    if (Text == nullptr)
    {
        return MakeError("The project has no text '{}'.", Id);
    }
    const TOptional<FLanguageText> Before = LTranslationFilesLibrary::GetEntry(**File, Id);
    TOptional<FLanguageText> After = Before.IsSet() ? Before : TOptional<FLanguageText>(FLanguageText());
    After->Id = Id;
    After->Source = Text->Source;
    After->Text = Words.TrimStartAndEnd().IsEmpty() ? FString() : FString(Words);
    After->Place = Text->Places[0].ToText();
    if (After->Text.IsEmpty() && After->Note.IsEmpty())
    {
        After = {};
    }
    Change(**File, Id, After, FString::Format("a translation into {}", (*File)->GetName()));
    return {};
}

TResult<void> MTranslations::SetNote(const FString& Id, FStringView Note)
{
    if (Join.IsValid())
    {
        FinishJob();
    }
    const FProjectText* const Text = Texts.Find(Id);
    if (Text == nullptr)
    {
        return MakeError("The project has no text '{}'.", Id);
    }
    if (!Source.Asset.IsValid())
    {
        ENGINE_RETURN_IF_ERROR(CreateFile(SourceLanguage, LCommonLanguagesLibrary::GetName(SourceLanguage)));
        return SetNote(Id, Note);
    }
    ENGINE_RETURN_IF_ERROR(CheckCanChange(Source));
    const TOptional<FLanguageText> Before = LTranslationFilesLibrary::GetEntry(Source, Id);
    TOptional<FLanguageText> After = Before.IsSet() ? Before : TOptional<FLanguageText>(FLanguageText());
    After->Id = Id;
    After->Source = Text->Source;
    After->Place = Text->Places[0].ToText();
    After->Note = Note.TrimStartAndEnd().IsEmpty() ? FString() : FString(Note);
    if (After->Text.IsEmpty() && After->Note.IsEmpty())
    {
        After = {};
    }
    Change(Source, Id, After, "a note for translators");
    return {};
}

TResult<void> MTranslations::RemoveUnused(FStringView Code, TArrayView<const FString> Ids)
{
    const TResult<FTranslationFile*> File = FindToChange(FString(Code));
    ENGINE_RETURN_IF_ERROR(File);
    TSet<FString> Unused;
    for (const FLanguageText& Entry : (*File)->Status.Unused)
    {
        Unused.Add(Entry.Id);
    }
    FTranslationStep Step;
    for (const FString& Id : Ids)
    {
        if (!Unused.Contains(Id))
        {
            return MakeError("The project may still use the text '{}', so its translation stays.", Id);
        }
        Step.Changes.Add(FTranslationChange((*File)->Asset, Id, LTranslationFilesLibrary::GetEntry(**File, Id), {}));
    }
    if (Step.Changes.IsEmpty())
    {
        return {};
    }
    PutEntries(**File, Step.Changes, false);
    Step.Label = FString::FormatCount(Step.Changes.Num(), "removed translation", "removed translations");
    AddStep(MoveTemp(Step));
    return {};
}

TResult<void> MTranslations::AddLanguage(FStringView Code, FStringView Name)
{
    const FStringView Clean = Code.TrimStartAndEnd();
    for (const char Letter : Clean)
    {
        const bool bFits = (Letter >= 'a' && Letter <= 'z') || (Letter >= 'A' && Letter <= 'Z') || (Letter >= '0' && Letter <= '9') || Letter == '-';
        if (!bFits)
        {
            return MakeError("'{}' is not the code of a language. Write letters and dashes, such as fr or pt-BR.", Clean);
        }
    }
    if (Clean.IsEmpty())
    {
        return MakeError("Write the code of the language, such as fr or pt-BR.");
    }
    if (Clean.Equals(LTestLanguageLibrary::Code, ECaseSensitivity::Insensitive))
    {
        return MakeError("'{}' is the test language, which the engine makes by itself.", Clean);
    }
    if (Clean.Equals(SourceLanguage, ECaseSensitivity::Insensitive))
    {
        return MakeError("The texts of the project are in '{}' already.", Clean);
    }

    // Also the first languages, which can have this one
    Finish();
    if (const FTranslationFile* const Known = Find(Clean))
    {
        return MakeError("The project has {} already, in {}.", Known->GetName(), Known->Title);
    }
    const FCommonLanguage* const Common = LCommonLanguagesLibrary::Find(Clean);
    const FStringView Own = Name.TrimStartAndEnd();
    return CreateFile(Common != nullptr ? Common->Code : Clean, !Own.IsEmpty() ? Own : (Common != nullptr ? Common->Name : Clean));
}

TResult<void> MTranslations::CreateFile(FStringView Code, FStringView Name)
{
    // Beside the languages that the project has
    FString Directory = LPathLibrary::Combine(Assets.GetContentDirectory(), "Languages");
    for (const FAssetEntry& Entry : Assets.GetEntries(FLocalizationAssetTypes::Language))
    {
        if (Entry.Module.IsEmpty())
        {
            Directory = LPathLibrary::GetDirectory(Entry.File);
            break;
        }
    }
    const auto FindAssetAt = [this](const FString& Path)
    {
        const FAssetEntry* Found = nullptr;
        const FString Wanted = LPathLibrary::Normalize(Path);
        for (const FAssetEntry& Entry : Assets.GetEntries())
        {
            Found = LPathLibrary::Normalize(Entry.File) == Wanted ? Assets.FindAsset(Entry.Id) : Found;
        }
        return Found;
    };
    const FCommonLanguage* const Common = LCommonLanguagesLibrary::Find(Code);
    FString Path = LAssetFileLibrary::GetPath(Directory, Common != nullptr ? Common->EnglishName : Code);
    const FAssetEntry* const There = FindAssetAt(Path);
    const FTranslationFile* const Known = There != nullptr ? FindFile(There->Id) : nullptr;
    if (There != nullptr && (There->Type != FLocalizationAssetTypes::Language || (Known != nullptr && !Known->Language.Code.IsEmpty())))
    {
        // Something else has the name
        Path = LAssetFileLibrary::GetPath(Directory, Code);
    }
    if (LFileSystemLibrary::Exists(Path))
    {
        return MakeError("{} is there already. Repair, rename or delete it first.", LPathLibrary::ToDisplayPath(Path));
    }
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(Directory));
    FLanguage Language;
    Language.Code = FString(Code);
    Language.Name = FString(Name);
    ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::Create(Path, FLocalizationAssetTypes::Language.GetText(), LLanguageFileLibrary::Write(Language)));

    // It also tells what is wrong with other assets, which does not matter here
    const TResult<void> Scanned = Assets.Rescan();
    if (Scanned.IsError() && FindAssetAt(Path) == nullptr)
    {
        return Scanned;
    }
    FinishJob();
    StartJoin();
    FinishJob();
    return {};
}

void MTranslations::SaveMoved()
{
    if (Join.IsValid())
    {
        FinishJob();
    }
    for (FTranslationFile* const File : GetFiles())
    {
        if (File->IsLanguage() && File->MovedCount > 0 && CheckCanChange(*File).IsOk())
        {
            ++File->EditCount;
            File->SecondsToSave = 0.0f;
        }
    }
}

void MTranslations::Change(FTranslationFile& File, const FString& Id, const TOptional<FLanguageText>& Entry, FStringView Label)
{
    const TOptional<FLanguageText> Before = LTranslationFilesLibrary::GetEntry(File, Id);
    if (LTranslationFilesLibrary::IsSame(Before, Entry))
    {
        return;
    }
    const bool bGoesOn = bStepOpen && !Done.IsEmpty() && Done.Last().Label == Label && Done.Last().Changes.Num() == 1
        && Done.Last().Changes[0].File == File.Asset && Done.Last().Changes[0].Id == Id;
    FTranslationStep Step;
    Step.Label = FString(Label);
    Step.Changes.Add(FTranslationChange(File.Asset, Id, Before, Entry));
    PutEntries(File, Step.Changes, false);
    if (bGoesOn)
    {
        Done.Last().Changes[0].After = Entry;
        return;
    }
    AddStep(MoveTemp(Step));
    bStepOpen = true;
}

void MTranslations::PutEntries(FTranslationFile& File, const TArray<FTranslationChange>& Changes, bool bBack)
{
    LTranslationFilesLibrary::SetEntries(File, Changes, bBack, Texts);
    for (const FTranslationChange& Each : Changes)
    {
        LTranslationFilesLibrary::CheckText(Languages, Texts, Each.Id, JoinedSourceLanguage);

        // The text of one that comes back can have another id since then
        bMoveWanted = bMoveWanted || ((bBack ? Each.Before : Each.After).IsSet() && Texts.Find(Each.Id) == nullptr);
    }
    bJoinWanted = bJoinWanted || bMoveWanted;
    ++File.EditCount;
    File.SecondsToSave = SaveDelay;
}

void MTranslations::AddStep(FTranslationStep Step)
{
    Done.Add(MoveTemp(Step));
    Undone.Clear();
    bStepOpen = false;
}

TResult<void> MTranslations::MoveStep(TArray<FTranslationStep>& From, TArray<FTranslationStep>& To, bool bBack)
{
    if (Join.IsValid())
    {
        FinishJob();
    }
    if (From.IsEmpty())
    {
        return {};
    }
    bStepOpen = false;
    FTranslationFile* const File = FindFile(From.Last().Changes[0].File);
    if (File != nullptr)
    {
        ENGINE_RETURN_IF_ERROR(CheckCanChange(*File));
    }

    // What others changed since then stays
    FTranslationStep Step = From.Pop();
    Step.Changes.RemoveAll([File, bBack](const FTranslationChange& Each)
    {
        return File == nullptr || !LTranslationFilesLibrary::IsSame(LTranslationFilesLibrary::GetEntry(*File, Each.Id), bBack ? Each.After : Each.Before);
    });
    if (Step.Changes.IsEmpty())
    {
        return MakeError("Somebody else changed the same text since then, so it stays as it is.");
    }
    PutEntries(*File, Step.Changes, bBack);
    To.Add(MoveTemp(Step));
    return {};
}

void MTranslations::StartSave(bool bNow)
{
    for (const FTranslationFile* const File : GetFiles())
    {
        if (File->HasEdits() && File->bRead && (bNow || File->SecondsToSave <= 0.0f))
        {
            StartSave(*File);
            return;
        }
    }
}

void MTranslations::StartSave(const FTranslationFile& File)
{
    Save = MakeUnique<FTranslationSave>();
    Save->Asset = File.Asset;
    Save->Path = File.Path;
    Save->Title = File.Title;
    Save->Known = File.Data;
    Save->Language = File.Language;
    Save->EditCount = File.EditCount;
    Job = Jobs.Start(1, 1, [Out = Save.Get()](int32, int32, int32)
    {
        RunSave(*Out);
    });
}

void MTranslations::RunSave(FTranslationSave& Out)
{
    const TResult<FString> Now = LAssetFileLibrary::LoadText(Out.Path);
    if (Now.IsError())
    {
        Out.Result = Now.GetError();
        return;
    }
    if (*Now != Out.Known)
    {
        Out.bOthersWrote = true;
        return;
    }
    Out.Data = LLanguageFileLibrary::Write(Out.Language, LTranslationFilesLibrary::GetComment(Out.Known));
    Out.Result = LAssetFileLibrary::SaveData(Out.Path, Out.Data);
}

void MTranslations::FinishSave()
{
    if (!Save.IsValid())
    {
        return;
    }
    const TUniquePtr<FTranslationSave> Written = MoveTemp(Save);
    bStepOpen = false;
    FTranslationFile* const File = FindFile(Written->Asset);
    if (File == nullptr)
    {
        return;
    }
    if (Written->bOthersWrote)
    {
        bJoinWanted = true;
        return;
    }
    if (Written->Result.IsError())
    {
        if (File->Problem != Written->Result.GetError().Message)
        {
            File->Problem = Written->Result.GetError().Message;
            Messages.Add(FString::Format("{} is not saved. {}", File->Title, File->Problem));
        }
        File->SecondsToSave = RetryDelay;
        return;
    }
    File->Problem.Clear();
    File->SavedEditCount = Written->EditCount;
    LTranslationFilesLibrary::SetSaved(*File, MoveTemp(Written->Language), MoveTemp(Written->Data));
    if (!File->HasEdits() && LFileSystemLibrary::IsFile(GetKeptPath(File->Language.Code)))
    {
        if (const TResult<void> Deleted = LFileSystemLibrary::DeleteFile(GetKeptPath(File->Language.Code)); Deleted.IsError())
        {
            LLogLibrary::Warning(LogTranslations, "{}", Deleted.GetError().Message);
        }
    }
}

void MTranslations::SaveNow()
{
    // A file that others write to at the same time gets another try once it is joined
    static constexpr int32 MostTries = 3;
    FinishJob();
    for (int32 Try = 0; Try < MostTries && HasEdits(); ++Try)
    {
        for (const FTranslationFile* const File : GetFiles())
        {
            if (File->HasEdits() && File->bRead)
            {
                StartSave(*File);
                FinishJob();
            }
        }
        if (bJoinWanted)
        {
            StartJoin();
            FinishJob();
        }
    }
}

void MTranslations::KeepEdits(const FTranslationFile& File)
{
    FLanguage Kept;
    Kept.Code = File.Language.Code;
    Kept.Name = File.Language.Name;
    for (const FTranslationChange& Edit : LTranslationFilesLibrary::FindEdits(File))
    {
        // One without words and a note says that the translation went away
        FLanguageText Entry = Edit.After.IsSet() ? *Edit.After : FLanguageText();
        Entry.Id = Edit.Id;
        Kept.Texts.Add(MoveTemp(Entry));
    }
    if (Kept.Texts.IsEmpty())
    {
        return;
    }
    const FString Path = GetKeptPath(Kept.Code);
    TResult<void> Written = LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Path));
    if (Written.IsOk())
    {
        Written = LFileSystemLibrary::WriteTextFile(Path, LLanguageFileLibrary::Write(Kept));
    }
    if (Written.IsError())
    {
        LLogLibrary::Error(LogTranslations, "{} could not be saved, and neither could a copy of the changes. {}", File.Title, Written.GetError().Message);
        return;
    }
    Messages.Add(FString::Format("{} could not be saved. The changes are kept and come back with the file.", File.Title));
    LLogLibrary::Warning(LogTranslations, "{} could not be saved. Its changes are in {} and come back with the file.", File.Title, LPathLibrary::ToDisplayPath(Path));
}

void MTranslations::TakeKeptEdits(FTranslationFile& File)
{
    const FString Path = GetKeptPath(File.Language.Code);
    if (!File.IsLanguage() || !LFileSystemLibrary::IsFile(Path))
    {
        return;
    }
    const TResult<FString> Data = LFileSystemLibrary::ReadTextFile(Path);
    TResult<FLanguage> Kept = Data.IsOk() ? LLanguageFileLibrary::Parse(*Data, LPathLibrary::ToDisplayPath(Path)) : TResult<FLanguage>(Data.GetError());
    if (Kept.IsError())
    {
        Messages.Add(FString::Format("The changes that were kept for {} cannot be read. {}", File.GetName(), Kept.GetError().Message));
        return;
    }
    FTranslationStep Step;
    for (const FLanguageText& Entry : Kept->Texts)
    {
        const TOptional<FLanguageText> Before = LTranslationFilesLibrary::GetEntry(File, Entry.Id);
        const TOptional<FLanguageText> After = Entry.Text.IsEmpty() && Entry.Note.IsEmpty() ? TOptional<FLanguageText>() : TOptional<FLanguageText>(Entry);
        if (!LTranslationFilesLibrary::IsSame(Before, After))
        {
            Step.Changes.Add(FTranslationChange(File.Asset, Entry.Id, Before, After));
        }
    }
    if (!Step.Changes.IsEmpty())
    {
        PutEntries(File, Step.Changes, false);
        Messages.Add(FString::Format("{} from before are back in {}.", FString::FormatCount(Step.Changes.Num(), "change", "changes"), File.GetName()));
        Step.Label = FString::Format("the changes that came back in {}", File.GetName());
        AddStep(MoveTemp(Step));
        return;
    }

    // The file has all of them; writing it once more takes the copy away
    ++File.EditCount;
}

FString MTranslations::GetKeptPath(FStringView Code) const
{
    return LPathLibrary::Combine(ProjectDirectory, FString::Format("Saved/Localization/{}.toml", Code));
}

TArray<FString> MTranslations::TakeMessages()
{
    TArray<FString> Taken = MoveTemp(Messages);
    Messages.Clear();
    return Taken;
}
