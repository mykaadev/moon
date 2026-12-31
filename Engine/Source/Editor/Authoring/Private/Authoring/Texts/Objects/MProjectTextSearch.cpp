#include "Authoring/Texts/Objects/MProjectTextSearch.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Texts/Libraries/LCodeTextsLibrary.h"
#include "Authoring/Texts/Libraries/LDefaultTextsLibrary.h"
#include "Authoring/Texts/Libraries/LSavedTextsLibrary.h"
#include "Authoring/Texts/Types/FFoundTexts.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

// How many sources or files one job takes: a main thread that helps the workers gets only a few of them, and stays fast
static constexpr int32 PartSize = 64;

// The folder of a module whose code never ships
static constexpr FStringView TestsFolder = "Tests";

MProjectTextSearch::MProjectTextSearch(const MAssetRegistry& InAssets, const MComponentRegistry& InTypes, FStringView InSourceDirectory, MJobSystem& InJobs)
    : Assets(InAssets)
    , Types(InTypes)
    , SourceDirectory(InSourceDirectory)
    , Jobs(InJobs)
    , Texts(MakeUnique<FProjectTexts>())
    , NextTexts(MakeUnique<FProjectTexts>())
{
}

MProjectTextSearch::~MProjectTextSearch()
{
    Jobs.WaitOwn(Job);
}

void MProjectTextSearch::Update()
{
    if (!MJobSystem::IsDone(Job))
    {
        return;
    }
    if (Step == EStep::Idle && bWanted)
    {
        Begin();
    }
    if (Step != EStep::Idle)
    {
        StartPart();
    }
}

void MProjectTextSearch::Finish()
{
    while (IsBusy())
    {
        Jobs.WaitOwn(Job);
        Update();
    }
}

void MProjectTextSearch::Begin()
{
    bWanted = false;
    Step = EStep::List;
    Started = 0;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry.Type);
        const bool bObjects = LSceneLibrary::HoldsObjects(Entry.Type);

        // A language file holds translations, not texts to translate
        if (Entry.Type == FLocalizationAssetTypes::Language || (Type != nullptr && !bObjects && !Type->bTextReferences))
        {
            continue;
        }
        FTextSource& Source = Sources.Emplace();
        Source.Asset = Entry;
        Source.Type = Type;
        Source.Directory = bObjects ? LSceneLibrary::GetEntitiesDirectory(Assets, Entry) : FString();
        if (Type == nullptr)
        {
            Source.Problem = FString::Format("No module has the asset type {} now, so the texts in this asset are not known.", Entry.Type.GetText());
        }
    }
    for (const FAssetProblem& Problem : Assets.GetProblems())
    {
        FTextSource& Source = Sources.Emplace();
        Source.Asset.File = Problem.File;
        Source.Problem = Problem.Message;
    }
    if (!SourceDirectory.IsEmpty())
    {
        Sources.Emplace().Directory = SourceDirectory;
    }
}

void MProjectTextSearch::StartPart()
{
    if (Step == EStep::List)
    {
        if (Started < Sources.Num())
        {
            const int32 First = Started;
            Started = LMathLibrary::Min(First + PartSize, Sources.Num());
            Job = Jobs.Start(Started - First, 1, [this, First](int32 Begin, int32 End, int32)
            {
                for (int32 Index = Begin; Index < End; ++Index)
                {
                    ListFiles(Sources[First + Index]);
                }
            });
            return;
        }

        for (FTextSource& Source : Sources)
        {
            for (FTextFile& File : Source.Files)
            {
                if (!File.Found.IsValid())
                {
                    Unread.Add(FUnreadTextFile(&Source, &File));
                }
            }
        }
        Step = EStep::Read;
        Started = 0;
    }
    if (Step == EStep::Read)
    {
        if (Started < Unread.Num())
        {
            const int32 First = Started;
            Started = LMathLibrary::Min(First + PartSize, Unread.Num());
            Job = Jobs.Start(Started - First, 1, [this, First](int32 Begin, int32 End, int32)
            {
                for (int32 Index = Begin; Index < End; ++Index)
                {
                    const FUnreadTextFile& Next = Unread[First + Index];
                    ReadFile(*Next.Source, *Next.File);
                }
            });
            return;
        }
        Unread.Clear();
        Step = EStep::Combine;
        Started = 0;
    }
    if (Started == 0)
    {
        Started = 1;
        Job = Jobs.Start(1, 1, [this](int32, int32, int32)
        {
            Combine();
        });
        return;
    }
    if (bNewTexts)
    {
        Swap(Texts, NextTexts);
        ++ChangeCount;
    }
    Step = EStep::Idle;
}

void MProjectTextSearch::ListFiles(FTextSource& Source) const
{
    if (!Source.Problem.IsEmpty())
    {
        return;
    }
    TArray<FString> Paths;
    if (Source.Directory.IsEmpty())
    {
        Paths.Add(Source.Asset.File);
    }
    else
    {
        const bool bCode = Source.Type == nullptr;
        if (bCode && !LFileSystemLibrary::IsDirectory(Source.Directory))
        {
            return;
        }
        TResult<TArray<FString>> Listed = bCode ? LFileSystemLibrary::ListFiles(Source.Directory, true) : LSceneLibrary::FindEntityFiles(Source.Directory);
        if (Listed.IsError())
        {
            Source.Problem = Listed.GetError().Message;
            return;
        }
        Paths = Listed.StealValue();
        if (bCode)
        {
            const FString Root = LPathLibrary::Normalize(Source.Directory);
            Paths.RemoveAll([&Root](const FString& Path)
            {
                const FString Extension = LPathLibrary::GetExtension(Path);
                const TArray<FString> Folders = LPathLibrary::Normalize(Path).RightChop(Root.Len()).Split("/", true);
                const bool bTest = Folders.Num() > 2 && Folders[1] == TestsFolder;
                return bTest || (Extension != "h" && Extension != "cpp");
            });
        }
    }
    Paths.Sort();
    for (FString& Path : Paths)
    {
        // Without a stamp the file is gone since it was listed
        if (const TOptional<uint64> Stamp = LFileSystemLibrary::GetChangeStamp(LAssetTablesLibrary::GetFile(Path)); Stamp.IsSet())
        {
            FTextFile& File = Source.Files.Emplace();
            const FTextFile* const Before = Known.Find(Path);
            File.Found = Before != nullptr && Before->Stamp == Stamp ? Before->Found : nullptr;
            File.Path = MoveTemp(Path);
            File.Stamp = Stamp;
        }
    }
}

void MProjectTextSearch::ReadFile(const FTextSource& Source, FTextFile& File) const
{
    const bool bAsset = Source.Type != nullptr && Source.Directory.IsEmpty();
    const TResult<FString> Text = bAsset ? LAssetFileLibrary::LoadText(File.Path) : LFileSystemLibrary::ReadTextFile(File.Path);
    if (Text.IsError())
    {
        // Another program can hold the file for a moment, which does not change its stamp
        File.Stamp.Reset();
        File.Found = MakeShared<const FFoundTexts>(LSavedTextsLibrary::MakeUnread(Text.GetError().Message));
        return;
    }
    File.Found = MakeShared<const FFoundTexts>(bAsset ? LSavedTextsLibrary::FindInFile(*Text, File.Path, *Source.Type, Types)
        : Source.Type != nullptr                      ? LSavedTextsLibrary::FindInObject(*Text, Types)
                                                      : LCodeTextsLibrary::Find(*Text));
}

void MProjectTextSearch::Combine()
{
    *NextTexts = FProjectTexts();
    Known.Clear();
    for (const FTextSource& Source : Sources)
    {
        if (!Source.Problem.IsEmpty())
        {
            const FString& File = Source.Directory.IsEmpty() ? Source.Asset.File : Source.Directory;
            AddFound(LSavedTextsLibrary::MakeUnread(Source.Problem), LPathLibrary::GetBaseFileName(Source.Asset.File.IsEmpty() ? File : Source.Asset.File), Source.Asset.Id, File);
        }
        for (const FTextFile& File : Source.Files)
        {
            Known.Add(File.Path, File);
            const FString Owner = Source.Type != nullptr ? MAssetRegistry::GetDisplayName(Source.Asset) : LPathLibrary::GetFileName(File.Path);
            AddFound(*File.Found, Owner, Source.Asset.Id, File.Path);
        }
    }
    Sources.Clear();

    // The defaults of every type that a file can name
    TArray<const FStructInfo*> Structs = Types.GetStructs();
    for (const FComponentType& Type : Types.GetTypes())
    {
        Structs.AddUnique(Type.Struct);
    }
    for (const FAssetTypeDesc* const Type : Assets.GetAssetTypes().GetSorted())
    {
        for (const FStructInfo* const Struct : Type->GetTableTypes ? Type->GetTableTypes() : TArray<const FStructInfo*>())
        {
            Structs.AddUnique(Struct);
        }
    }
    const FFoundTexts Defaults = LDefaultTextsLibrary::Find(Structs);
    AddFound(Defaults, FTextPlace::DefaultsOwner, FAssetId(), FStringView());
    for (const FStructInfo* const Struct : Structs)
    {
        NextTexts->Types.Add(MComponentRegistry::GetKey(*Struct));
    }
    FinishTexts();
    bNewTexts = !(*NextTexts == *Texts);
}

void MProjectTextSearch::AddFound(const FFoundTexts& Found, FStringView Owner, FAssetId Asset, FStringView File)
{
    const auto MakePlace = [Owner, Asset, File](const FTextPlace& Inside)
    {
        FTextPlace Place = Inside;
        Place.Owner = FString(Owner);
        Place.Asset = Asset;
        Place.File = FString(File);
        return Place;
    };
    for (const FTextProblem& Problem : Found.Problems)
    {
        NextTexts->Problems.Add(FTextProblem(Problem.Message, MakePlace(Problem.Place), Problem.bUnread));
    }
    for (const FUnknownText& Unknown : Found.Unknown)
    {
        NextTexts->Unknown.Add(FUnknownText(Unknown.Words, MakePlace(Unknown.Place)));
    }
    for (const FFoundText& Text : Found.Texts)
    {
        const FString Id = Text.Key.IsEmpty() ? FText::MakeId(Text.Category, Text.Source) : Text.Key;
        const FTextPlace Place = MakePlace(Text.Place);
        if (const int32* const Index = NextTexts->Indices.Find(Id))
        {
            FProjectText& Other = NextTexts->Texts[*Index];
            Other.Places.Add(Place);
            if (Other.Source != Text.Source)
            {
                const FTextPlace& First = Other.Places[0];
                NextTexts->Problems.Add(FTextProblem(FString::Format("The key {} has other words in {}, line {}: \"{}\". Give one of the two another key, or both the same words.",
                    Id, First.Owner, First.Line, Other.Source), Place, false));
            }
            continue;
        }
        NextTexts->Indices.Add(Id, NextTexts->Texts.Num());
        FProjectText& Added = NextTexts->Texts.Emplace();
        Added.Id = Id;
        Added.Key = Text.Key;
        Added.Category = Text.Category;
        Added.Source = Text.Source;
        Added.Places.Add(Place);
    }
}

void MProjectTextSearch::FinishTexts()
{
    TArray<FProjectText>& All = NextTexts->Texts;
    for (const FProjectText& Text : All)
    {
        for (const FString& Mistake : LTextFormatLibrary::FindMistakes(Text.Source))
        {
            NextTexts->Problems.Add(FTextProblem(Mistake, Text.Places[0], false));
        }
    }

    // In a category the texts stay in the order of their files
    All.StableSort([](const FProjectText& Left, const FProjectText& Right)
    {
        return FProjectTexts::IsCategoryBefore(Left.Category, Right.Category);
    });
    for (int32 Index = 0; Index < All.Num(); ++Index)
    {
        NextTexts->Indices.Add(All[Index].Id, Index);
    }
}
