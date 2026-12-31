#include "Assets/Registries/MAssetRegistry.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Objects/MFileWatcher.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"

static constexpr FLogCategory LogAssetRegistry = FLogCategory("Assets");

/** What the path people see for the project's own assets starts with */
static constexpr FStringView ProjectRoot = "Content";

TResult<TUniquePtr<MAssetRegistry>> MAssetRegistry::Create(
    FStringView ContentDirectory, const MAssetTypeRegistry& InAssetTypes, TArray<FModuleContent> ModuleContent, MJobSystem* InJobs)
{
    TUniquePtr<MAssetRegistry> Registry(new MAssetRegistry(ContentDirectory, InAssetTypes, MoveTemp(ModuleContent), InJobs));
    ENGINE_RETURN_IF_ERROR(Registry->Scan());
    return Registry;
}

MAssetRegistry::MAssetRegistry(
    FStringView InContentDirectory, const MAssetTypeRegistry& InAssetTypes, TArray<FModuleContent> InModuleContent, MJobSystem* InJobs)
    : AssetTypes(InAssetTypes), Jobs(InJobs), ContentDirectory(InContentDirectory),
      WatchedRoot(FString::Format("{}/", LPathLibrary::Normalize(InContentDirectory))), ModuleContent(MoveTemp(InModuleContent))
{
}

MAssetRegistry::~MAssetRegistry() = default;

void MAssetRegistry::WatchFiles()
{
#if !ENGINE_BUILD_SHIPPING
    // A program without content has none to watch
    if (Watcher.IsValid() || !LFileSystemLibrary::IsDirectory(ContentDirectory))
    {
        return;
    }
    if (TResult<TUniquePtr<MFileWatcher>> Created = MFileWatcher::Create(ContentDirectory); Created.IsOk())
    {
        Watcher = Created.StealValue();
    }
    else
    {
        LLogLibrary::Warning(LogAssetRegistry, "Changed content files will not reload: {}", Created.GetError().Message);
    }
#endif
}

void MAssetRegistry::PollChanges()
{
    ENGINE_TRACE_SCOPE("Assets.PollChanges");
    ChangedFiles = Watcher.IsValid() ? Watcher->Poll() : TArray<FFileChange>();

    // A file in an asset's own folder, such as a scene's entity, changes that asset and not the index
    bool bRescan = false;
    TArray<FString> Present;
    for (const FFileChange& Change : ChangedFiles)
    {
        if (const FAssetId Owner = FindOwner(Change.Path); Owner.IsValid())
        {
            NextChangedAssets.AddUnique(Owner);
        }
        else if (!LAssetFileLibrary::IsAssetPath(Change.Path))
        {
            // It may have brought a folder, or taken one along
            bRescan = bRescan || Change.Change != EFileChange::Modified;
        }
        else if (Change.Change == EFileChange::Removed)
        {
            // The scan after a command has already left out what the command deleted or moved
            bRescan = bRescan || FindAssetAt(Change.Path) != nullptr;
        }
        else
        {
            Present.Add(Change.Path);
        }
    }

    // An asset file needs a scan only when it names another id or type than the last one found, or cannot be read
    for (const FAssetHead& Head : ReadHeads(Present))
    {
        if (const FAssetHead* const Old = Heads.Find(Head.Path))
        {
            // A table needs a scan too when a row came, went or has another name
            bool bSameRows = Old->Rows.Num() == Head.Rows.Num();
            for (int32 Index = 0; bSameRows && Index < Head.Rows.Num(); ++Index)
            {
                bSameRows = Head.Rows[Index].IsSameAsset(Old->Rows[Index]);
            }
            bRescan = bRescan || !bSameRows;
            AddChangedRows(*Old, Head);
        }
        Heads.Add(Head.Path, Head);
        const FAssetEntry* const Entry = FindAssetAt(Head.Path);
        bRescan = bRescan || Entry == nullptr || !Entry->Type.GetText().Equals(Head.Type, ECaseSensitivity::Insensitive);
    }
    if (bRescan)
    {
        if (const TResult<void> Scanned = Rescan(); Scanned.IsError())
        {
            LLogLibrary::Warning(LogAssetRegistry, "{}", Scanned.GetError().Message);
        }
    }

    // An asset file whose contents changed names the asset to load fresh
    for (const FFileChange& Change : ChangedFiles)
    {
        const FAssetEntry* const Entry = Change.Change == EFileChange::Modified ? FindAssetAt(Change.Path) : nullptr;
        if (Entry != nullptr)
        {
            NextChangedAssets.AddUnique(Entry->Id);
        }
    }
    ChangedAssets = MoveTemp(NextChangedAssets);
    if (!ChangedAssets.IsEmpty())
    {
        ++ChangeCount;
        for (const FAssetId Id : ChangedAssets)
        {
            LastChanges.Add(Id, ChangeCount);
        }
    }
}

TArray<FAssetId> MAssetRegistry::GetChangedAssets(uint64 Since) const
{
    TArray<FAssetId> Changed;
    if (Since == ChangeCount)
    {
        return Changed;
    }
    for (const auto& [Id, Count] : LastChanges)
    {
        if (Count > Since)
        {
            Changed.Add(Id);
        }
    }
    return Changed;
}

FAssetId MAssetRegistry::FindOwner(FStringView Path) const
{
    // Content/<asset id>/...: the first folder in Content names the asset
    if (!Path.StartsWith(WatchedRoot, ECaseSensitivity::Insensitive))
    {
        return FAssetId();
    }
    const FStringView Inside = Path.Mid(WatchedRoot.Len());
    const int32 Slash = Inside.Find("/");
    const TOptional<FAssetId> Id = Slash == IndexNone ? TOptional<FAssetId>() : FAssetId::Parse(Inside.Left(Slash));
    return Id.IsSet() && Entries.Contains(*Id) ? *Id : FAssetId();
}

void MAssetRegistry::PollSoon()
{
    if (Watcher.IsValid())
    {
        Watcher->CompareSoon();
    }
}

TResult<FString> MAssetRegistry::LoadText(FAssetId Id, FName Expected) const
{
    // A delete looks for users only in the files of such types
    const FAssetTypeDesc* const Type = AssetTypes.FindDesc(Expected);
    ENGINE_CHECKF(Type == nullptr || Type->bTextReferences, "The asset type '{}' is read as text: set its bTextReferences.",
        Expected.GetText());
    const TResult<FString> Path = FindFile(Id, Expected);
    ENGINE_RETURN_IF_ERROR(Path);
    return LAssetFileLibrary::LoadText(Path.GetValue());
}

TResult<TArray<uint8>> MAssetRegistry::LoadData(FAssetId Id, FName Expected) const
{
    const TResult<FString> Path = FindFile(Id, Expected);
    ENGINE_RETURN_IF_ERROR(Path);
    return LAssetFileLibrary::LoadData(Path.GetValue());
}

const FAssetEntry* MAssetRegistry::FindAssetAt(const FString& Path) const
{
    // Of two files with one id, only the first is the asset
    const FAssetHead* const Head = Heads.Find(Path);
    const FAssetEntry* const Entry = Head != nullptr ? FindAsset(Head->Id) : nullptr;
    return Entry != nullptr && LPathLibrary::Normalize(Entry->File) == Path ? Entry : nullptr;
}

TArray<MAssetRegistry::FAssetHead> MAssetRegistry::ReadHeads(TArrayView<const FString> Files) const
{
    // The first read of a file just written is slow on Windows, which adds up when many are new together
    TArray<FAssetHead> Read;
    Read.SetNum(Files.Num());
    MJobSystem::RunEach(Jobs, Files.Num(), 1, [this, Files, &Read](int32 Index)
    {
        Read[Index] = ReadHead(Files[Index]);
    });
    return Read;
}

MAssetRegistry::FAssetHead MAssetRegistry::ReadHead(const FString& File) const
{
    FAssetHead Head;
    Head.Path = LPathLibrary::Normalize(File);

    // Asked before the read, so that a change right after it is found the next time
    const TOptional<uint64> Stamp = LFileSystemLibrary::GetChangeStamp(File);
    const FAssetHead* const Known = Heads.Find(Head.Path);
    if (Known != nullptr && Stamp.IsSet() && Known->Stamp == Stamp)
    {
        return *Known;
    }
    const TResult<FAssetMeta> Meta = LAssetFileLibrary::LoadMeta(File, &Head.Warnings);
    if (Meta.IsError())
    {
        Head.Problem = Meta.GetError().Message;
        return Head;
    }
    Head.Id = Meta->Id;
    Head.Type = Meta->Type;
    if (FName::FromRuntime(Head.Type) == FAssetsAssetTypes::DataTable)
    {
        Head.Problem = ReadRows(File, Head.Rows);
    }
    if (Head.Warnings.IsEmpty() && Head.Problem.IsEmpty())
    {
        Head.Stamp = Stamp;
    }
    return Head;
}

FString MAssetRegistry::ReadRows(const FString& File, TArray<FRowHead>& OutRows)
{
    const TResult<TArray<FAssetRow>> Rows = LAssetTablesLibrary::ReadRows(File);
    if (Rows.IsError())
    {
        return Rows.GetError().Message;
    }
    TSet<FString> Names;
    for (const FAssetRow& Row : *Rows)
    {
        FRowHead& Head = OutRows.Emplace();
        Head.Path = LAssetFileLibrary::GetPath(File, Row.Name);
        Head.Hash = LHashLibrary::Bytes(0, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Row.Text.GetCStr()), Row.Text.Len()));
        const TResult<FAssetMeta> Meta = LAssetFileLibrary::ParseMeta(LAssetFileLibrary::GetHead(Row.Text), Head.Path);
        if (Meta.IsError())
        {
            Head.Problem = Meta.GetError().Message;
            continue;
        }
        Head.Id = Meta->Id;
        Head.Type = Meta->Type;
        const FString Name = Row.Name.ToLower();
        if (Names.Contains(Name))
        {
            Head.Problem = FString::Format("The table '{}' has two rows named '{}'. Give one of them another name.", File, Row.Name);
        }
        Names.Add(Name);
    }
    return FString();
}

void MAssetRegistry::AddChangedRows(const FAssetHead& Old, const FAssetHead& New)
{
    TMap<FAssetId, uint64> Before;
    for (const FRowHead& Row : Old.Rows)
    {
        Before.Add(Row.Id, Row.Hash);
    }
    for (const FRowHead& Row : New.Rows)
    {
        if (const uint64* const Hash = Before.Find(Row.Id); Hash != nullptr && *Hash != Row.Hash)
        {
            NextChangedAssets.AddUnique(Row.Id);
        }
    }
}

static void SortByFile(TArray<FAssetEntry>& Entries)
{
    Entries.Sort([](const FAssetEntry& Left, const FAssetEntry& Right)
    {
        return Left.File < Right.File;
    });
}

TArray<FAssetEntry> MAssetRegistry::GetEntries() const
{
    TArray<FAssetEntry> Sorted;
    Sorted.Reserve(Entries.Num());
    for (const auto& [Id, Entry] : Entries)
    {
        Sorted.Add(Entry);
    }
    SortByFile(Sorted);
    return Sorted;
}

TArray<FAssetEntry> MAssetRegistry::GetEntries(FName Type) const
{
    TArray<FAssetEntry> OfType;
    for (const auto& [Id, Entry] : Entries)
    {
        if (AssetTypes.IsA(Entry.Type, Type))
        {
            OfType.Add(Entry);
        }
    }
    SortByFile(OfType);
    return OfType;
}

const FAssetEntry* MAssetRegistry::FindTable(const FAssetEntry& Row) const
{
    return LAssetTablesLibrary::IsRow(Row.File) ? FindAssetAt(LAssetTablesLibrary::GetFile(Row.File)) : nullptr;
}

TArray<FAssetEntry> MAssetRegistry::GetRows(const FAssetEntry& Table) const
{
    TArray<FAssetEntry> Rows;
    if (const FAssetHead* const Head = Heads.Find(LPathLibrary::Normalize(Table.File)))
    {
        for (const FRowHead& Row : Head->Rows)
        {
            if (const FAssetEntry* const Entry = FindAsset(Row.Id); Entry != nullptr && Entry->File == Row.Path)
            {
                Rows.Add(*Entry);
            }
        }
    }
    return Rows;
}

TResult<void> MAssetRegistry::CheckCanChange(const FAssetEntry& Entry)
{
    if (!Entry.Module.IsEmpty())
    {
        return MakeError("{} belongs to the module {}. Duplicate it to change it.", GetDisplayName(Entry), Entry.Module);
    }
    return {};
}

FString MAssetRegistry::GetRootName(const FAssetEntry& Entry)
{
    return Entry.Module.IsEmpty() ? FString(ProjectRoot) : Entry.Module;
}

FString MAssetRegistry::GetContentRoot(const FAssetEntry& Entry) const
{
    const FModuleContent* const Module = ModuleContent.FindByPredicate([&Entry](const FModuleContent& Candidate)
    {
        return Candidate.Module == Entry.Module;
    });
    return LPathLibrary::Normalize(Module != nullptr ? Module->Directory : ContentDirectory);
}

FString MAssetRegistry::GetContentPath(const FAssetEntry& Entry) const
{
    const FString Content = GetContentRoot(Entry);
    const FString Source = LPathLibrary::Normalize(Entry.File);
    const FString Prefix = FString::Format("{}/", Content);
    return Source.StartsWith(Prefix, ECaseSensitivity::Insensitive) ? FString(Source.View().Mid(Prefix.Len())) : Source;
}

FString MAssetRegistry::GetDisplayPath(const FAssetEntry& Entry) const
{
    const FString Root = GetRootName(Entry);
    const FString Folder = LPathLibrary::GetDirectory(LAssetTablesLibrary::GetShownPath(GetContentPath(Entry)));
    return Folder.IsEmpty() ? FString::Format("{}/{}", Root, GetDisplayName(Entry))
                            : FString::Format("{}/{}/{}", Root, Folder, GetDisplayName(Entry));
}

FString MAssetRegistry::GetDisplayName(const FAssetEntry& Entry)
{
    return LPathLibrary::GetBaseFileName(Entry.File);
}

FString MAssetRegistry::Describe(const FAssetEntry& Entry) const
{
    return FString::Format(
        "{} \xC2\xB7 {} \xC2\xB7 {}", GetDisplayName(Entry), Entry.Type.GetText(), GetDisplayPath(Entry));
}

FString MAssetRegistry::GetNoun(FName Type) const
{
    const FAssetTypeDesc* const Desc = AssetTypes.FindDesc(Type);
    return Desc != nullptr ? Desc->GetNoun() : FString(Type.GetText()).ToLower();
}

FString MAssetRegistry::GetLabel(FName Type) const
{
    const FAssetTypeDesc* const Desc = AssetTypes.FindDesc(Type);
    return FString(Desc != nullptr ? Desc->GetLabel() : Type.GetText());
}

TResult<FAssetEntry> MAssetRegistry::Resolve(FStringView Text, TArrayView<const FName> Wanted) const
{
    TArray<FString> Nouns;
    for (const FName Type : Wanted)
    {
        Nouns.Add(GetNoun(Type));
    }
    const FString Noun = Nouns.IsEmpty() ? FString("asset") : FString::Join(Nouns, " or ");
    const auto IsWanted = [this, Wanted](FName Type)
    {
        bool bWanted = Wanted.IsEmpty();
        for (const FName Each : Wanted)
        {
            bWanted = bWanted || AssetTypes.IsA(Type, Each);
        }
        return bWanted;
    };

    // An id names one asset, which must be of a type asked for
    if (const TOptional<FAssetId> Id = FAssetId::Parse(Text); Id.IsSet())
    {
        const FAssetEntry* const Entry = FindAsset(Id.GetValue());
        if (Entry == nullptr)
        {
            return MakeError("No asset has the id {}.", Text);
        }
        if (!IsWanted(Entry->Type))
        {
            return MakeError("{} is a {}, not a {}.", GetDisplayName(*Entry), GetNoun(Entry->Type), Noun);
        }
        return *Entry;
    }

    // The path people see wins, with or without the extension: it says whose asset it is
    FString Path = LPathLibrary::Normalize(Text.TrimStartAndEnd());

    // Putting paths together takes long, so only for the few files with the right name
    TArray<const FAssetEntry*> Named;
    const FString Name = LPathLibrary::GetFileName(Path);
    for (const auto& [Id, Entry] : Entries)
    {
        if (HasName(Entry.File, Name) && IsWanted(Entry.Type))
        {
            Named.Add(&Entry);
        }
    }
    for (const FAssetEntry* const Entry : Named)
    {
        if (GetDisplayPath(*Entry) == Path || FString::Format("{}/{}", GetRootName(*Entry), GetContentPath(*Entry)) == Path)
        {
            return *Entry;
        }
    }

    // Then project assets, whose paths may omit Content: an exact path wins, else all matches
    const FString ProjectPrefix = FString::Format("{}/", ProjectRoot);
    const bool bProjectOnly = Path.StartsWith(ProjectPrefix);
    if (bProjectOnly)
    {
        Path = FString(Path.View().Mid(ProjectPrefix.Len()));
    }
    TArray<FAssetEntry> Matches;
    TArray<FAssetEntry> ModuleMatches;
    for (const FAssetEntry* const Each : Named)
    {
        const FAssetEntry& Entry = *Each;
        const FString ContentPath = GetContentPath(Entry);
        if (!Entry.Module.IsEmpty())
        {
            if (!bProjectOnly && IsNamedBy(FString::Format("{}/{}", Entry.Module, ContentPath), Path))
            {
                ModuleMatches.Add(Entry);
            }
            continue;
        }
        if (ContentPath == Path || GetDisplayPath(Entry).View().Mid(ProjectPrefix.Len()) == Path)
        {
            return Entry;
        }
        if (IsNamedBy(ContentPath, Path))
        {
            Matches.Add(Entry);
        }
    }
    if (Matches.IsEmpty())
    {
        Matches = MoveTemp(ModuleMatches);
    }
    if (Matches.Num() == 1)
    {
        return Matches[0];
    }
    if (Matches.IsEmpty())
    {
        return MakeError("No {} is named '{}'. Give its name, its path in Content, or its id.", Noun, Path);
    }
    TArray<FString> Paths;
    for (const FAssetEntry& Match : Matches)
    {
        Paths.Add(FString::Format("{} ({})", GetDisplayPath(Match), GetNoun(Match.Type)));
    }
    Paths.Sort();
    return MakeError("'{}' names {} assets: {}. Give its path.", Path, Matches.Num(), FString::Join(Paths, ", "));
}

bool MAssetRegistry::HasName(FStringView File, FStringView Name)
{
    int32 At = File.Len();
    while (At > 0 && File[At - 1] != '/' && File[At - 1] != '\\')
    {
        --At;
    }
    const auto SkipSpaces = [](FStringView Text, int32& Place)
    {
        while (Place < Text.Len() && Text[Place] == ' ')
        {
            ++Place;
        }
    };
    int32 Letter = 0;
    for (;; ++At, ++Letter)
    {
        SkipSpaces(File, At);
        SkipSpaces(Name, Letter);
        if (Letter == Name.Len())
        {
            // All of the file's name, or all before its extension
            return At == File.Len() || File[At] == '.';
        }
        if (At == File.Len() || !File.Mid(At, 1).Equals(Name.Mid(Letter, 1), ECaseSensitivity::Insensitive))
        {
            return false;
        }
    }
}

bool MAssetRegistry::IsNamedBy(FStringView Path, FStringView Wanted)
{
    const FString Name = LPathLibrary::GetBaseFileName(Path);
    if (!Wanted.Contains("/"))
    {
        const FString Compact = FString(Wanted).Replace(" ", "");
        return Compact.Equals(Name.Replace(" ", ""), ECaseSensitivity::Insensitive)
            || Compact.Equals(LPathLibrary::GetFileName(Path).Replace(" ", ""), ECaseSensitivity::Insensitive);
    }
    const FString Folder = LPathLibrary::GetDirectory(Path);
    const FString WithoutExtension = Folder.IsEmpty() ? Name : FString::Format("{}/{}", Folder, Name);
    return Wanted.Equals(Path, ECaseSensitivity::Insensitive) || Wanted.Equals(WithoutExtension, ECaseSensitivity::Insensitive)
        || Wanted.Equals(LAssetTablesLibrary::GetShownPath(WithoutExtension), ECaseSensitivity::Insensitive);
}

TResult<void> MAssetRegistry::Rescan()
{
    const TMap<FAssetId, FAssetEntry> Before = MoveTemp(Entries);
    Entries.Clear();
    const TResult<void> Scanned = Scan();

    // Caches must hear when an id disappears, returns, changes type or moves, also after a scan with problems
    for (const auto& [Id, Old] : Before)
    {
        const FAssetEntry* const Now = FindAsset(Id);
        if (Now == nullptr || Now->Type != Old.Type || Now->File != Old.File)
        {
            NextChangedAssets.AddUnique(Id);
        }
    }
    for (const auto& [Id, Now] : Entries)
    {
        if (!Before.Contains(Id))
        {
            NextChangedAssets.AddUnique(Id);
        }
    }
    return Scanned;
}

TResult<void> MAssetRegistry::Scan()
{
    ++ScanCount;
    Problems.Clear();
    TMap<FString, FAssetHead> Found;
    ENGINE_RETURN_IF_ERROR(ScanFolder(ContentDirectory, FStringView(), Found));
    for (const FModuleContent& Content : ModuleContent)
    {
        ENGINE_RETURN_IF_ERROR(ScanFolder(Content.Directory, Content.Module, Found));
    }

    for (const auto& [Path, Head] : Found)
    {
        if (const FAssetHead* const Old = Head.Rows.IsEmpty() ? nullptr : Heads.Find(Path))
        {
            AddChangedRows(*Old, Head);
        }
    }

    // A file that is gone takes its head along
    Heads = MoveTemp(Found);
    if (!Problems.IsEmpty())
    {
        TArray<FString> Messages;
        for (const FAssetProblem& Problem : Problems)
        {
            Messages.Add(Problem.Message);
        }
        return MakeError("The content in '{}' has {} problem(s):\n{}", ContentDirectory, Problems.Num(),
            FString::Join(Messages, "\n"));
    }
    return {};
}

TResult<void> MAssetRegistry::ScanFolder(FStringView Directory, FStringView Module, TMap<FString, FAssetHead>& OutHeads)
{
    if (!LFileSystemLibrary::IsDirectory(Directory))
    {
        return {};
    }

    TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Directory, true);
    ENGINE_RETURN_IF_ERROR(Files);
    Files->RemoveAll([](const FString& File)
    {
        return !LAssetFileLibrary::IsAssetPath(File);
    });
    const TArray<FAssetHead> Read = ReadHeads(*Files);
    for (int32 Index = 0; Index < Read.Num(); ++Index)
    {
        const FString& File = (*Files)[Index];
        const FAssetHead& Head = Read[Index];
        OutHeads.Add(Head.Path, Head);
        for (const FString& Warning : Head.Warnings)
        {
            LLogLibrary::Warning(LogAssetRegistry, "{}", Warning);
        }
        AddFound(Head.Id, Head.Type, File, Module, Head.Problem);
        for (const FRowHead& Row : Head.Rows)
        {
            AddFound(Row.Id, Row.Type, Row.Path, Module, Row.Problem);
        }
    }
    return {};
}

void MAssetRegistry::AddFound(FAssetId Id, const FString& Type, const FString& File, FStringView Module, const FString& Problem)
{
    if (!Problem.IsEmpty())
    {
        Problems.Add(FAssetProblem(File, Problem));
        return;
    }
    if (const FAssetEntry* const Existing = Entries.Find(Id))
    {
        Problems.Add(FAssetProblem(File, FString::Format("'{}' and '{}' have the same asset id {}. Give one of them a new id.", Existing->File, File, Id)));
        return;
    }
    const FAssetTypeDesc* const Desc = AssetTypes.FindDesc(FName::FromRuntime(Type));
    Entries.Add(Id, FAssetEntry(Id, Desc != nullptr ? Desc->Name : GetUnknownType(Type), File, FString(Module)));
}

FName MAssetRegistry::GetUnknownType(const FString& Type)
{
    for (const TUniquePtr<FString>& Known : UnknownTypes)
    {
        if (*Known == Type)
        {
            return FName::FromRuntime(*Known);
        }
    }

    LLogLibrary::Warning(LogAssetRegistry, "No module loads the type '{}'. Its assets are listed and saved back unchanged.", Type);
    UnknownTypes.Add(MakeUnique<FString>(Type));
    return FName::FromRuntime(*UnknownTypes.Last());
}

TResult<FString> MAssetRegistry::FindFile(FAssetId Id, FName Expected) const
{
    const FAssetEntry* const Entry = FindAsset(Id);
    if (Entry == nullptr)
    {
        return MakeError(
            "No asset has the id {}. Check the id, that the asset's file is in '{}', and that the project links the "
            "module it came from, if any.", Id, ContentDirectory);
    }
    if (Entry->Type != Expected)
    {
        return MakeError("The asset {} ('{}') is a {}, not a {}.", Id, Entry->File, Entry->Type.GetText(),
            Expected.GetText());
    }
    return Entry->File;
}
