#include "Assets/MAssetRegistry.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "FileSystem/MFileWatcher.h"

static constexpr FLogCategory LogAssetRegistry{"Assets"};

TResult<TUniquePtr<MAssetRegistry>> MAssetRegistry::Create(FStringView ContentDirectory, const MAssetTypes& InAssetTypes)
{
    TUniquePtr<MAssetRegistry> Registry(new MAssetRegistry(ContentDirectory, InAssetTypes));
    ENGINE_RETURN_IF_ERROR(Registry->Rescan());
    return Registry;
}

MAssetRegistry::MAssetRegistry(FStringView InContentDirectory, const MAssetTypes& InAssetTypes)
    : AssetTypes(InAssetTypes), ContentDirectory(InContentDirectory)
{
}

MAssetRegistry::~MAssetRegistry() = default;

void MAssetRegistry::WatchFiles()
{
#if !ENGINE_BUILD_SHIPPING
    // A program without content has none to watch
    if (Watcher.IsValid() || !FFileSystem::IsDirectory(ContentDirectory))
    {
        return;
    }
    if (TResult<TUniquePtr<MFileWatcher>> Created = MFileWatcher::Create(ContentDirectory); Created.IsOk())
    {
        Watcher = Created.StealValue();
    }
    else
    {
        FLog::Warning(LogAssetRegistry, "Changed content files will not reload: {}", Created.GetError().Message);
    }
#endif
}

void MAssetRegistry::PollChanges()
{
    ChangedFiles.SetNum(0);
    ChangedAssets.SetNum(0);
    if (!Watcher.IsValid())
    {
        return;
    }
    ChangedFiles = Watcher->Poll();
    if (ChangedFiles.IsEmpty())
    {
        return;
    }

    // New, moved or removed files, and changed .meta files, change the index
    bool bRescan = false;
    for (const FFileChange& Change : ChangedFiles)
    {
        bRescan = bRescan || Change.Change != EFileChange::Modified || Change.Path.EndsWith(".meta");
    }
    if (bRescan)
    {
        const TMap<FAssetId, FAssetEntry> Before = Entries;
        if (const TResult<void> Scanned = Rescan(); Scanned.IsError())
        {
            FLog::Warning(LogAssetRegistry, "{}", Scanned.GetError().Message);
        }
        // Caches must hear when an id disappears, returns, changes type or moves too.
        for (const auto& [Id, Old] : Before)
        {
            const FAssetEntry* const Now = FindAsset(Id);
            if (Now == nullptr || Now->Type != Old.Type || FPath::Normalize(Now->SourcePath) != FPath::Normalize(Old.SourcePath))
            {
                ChangedAssets.AddUnique(Id);
            }
        }
        for (const auto& [Id, Now] : Entries)
        {
            if (!Before.Contains(Id))
            {
                ChangedAssets.AddUnique(Id);
            }
        }
    }

    // A file whose contents changed names the assets to load fresh
    const TArray<FAssetEntry> Sorted = GetEntries();
    for (const FFileChange& Change : ChangedFiles)
    {
        if (Change.Change != EFileChange::Modified)
        {
            continue;
        }
        for (const FAssetEntry& Entry : Sorted)
        {
            if (FPath::Normalize(Entry.SourcePath) == Change.Path)
            {
                ChangedAssets.AddUnique(Entry.Id);
            }
        }
    }
}

TResult<FString> MAssetRegistry::LoadText(FAssetId Id, FName Expected) const
{
    const TResult<FString> Path = FindSourcePath(Id, Expected);
    ENGINE_RETURN_IF_ERROR(Path);
    return FFileSystem::ReadTextFile(Path.GetValue());
}

TArray<FAssetEntry> MAssetRegistry::GetEntries() const
{
    TArray<FAssetEntry> Sorted;
    Sorted.Reserve(Entries.Num());
    for (const auto& [Id, Entry] : Entries)
    {
        Sorted.Add(Entry);
    }
    Sorted.Sort([](const FAssetEntry& Left, const FAssetEntry& Right)
    {
        return Left.SourcePath < Right.SourcePath;
    });
    return Sorted;
}

TArray<FAssetEntry> MAssetRegistry::GetEntries(FName Type) const
{
    TArray<FAssetEntry> OfType = GetEntries();
    OfType.RemoveAll([Type](const FAssetEntry& Entry)
    {
        return Entry.Type != Type;
    });
    return OfType;
}

FString MAssetRegistry::GetContentPath(const FAssetEntry& Entry) const
{
    const FString Content = FPath::Normalize(ContentDirectory);
    const FString Source = FPath::Normalize(Entry.SourcePath);
    const FString Prefix = FString::Format("{}/", Content);
    return Source.StartsWith(Prefix, ECaseSensitivity::Insensitive) ? FString(Source.View().Mid(Prefix.Len())) : Source;
}

FString MAssetRegistry::GetDisplayPath(const FAssetEntry& Entry) const
{
    const FString Folder = FPath::GetDirectory(GetContentPath(Entry));
    if (IsFolderAsset(Entry.Type) && FPath::GetFileName(Folder) == GetDisplayName(Entry))
    {
        return FString::Format("Content/{}", Folder);
    }
    return Folder.IsEmpty() ? FString::Format("Content/{}", GetDisplayName(Entry))
                            : FString::Format("Content/{}/{}", Folder, GetDisplayName(Entry));
}

FString MAssetRegistry::GetDisplayName(const FAssetEntry& Entry)
{
    return FPath::GetBaseFileName(Entry.SourcePath);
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

bool MAssetRegistry::IsFolderAsset(FName Type) const
{
    const FAssetTypeDesc* const Desc = AssetTypes.FindDesc(Type);
    return Desc != nullptr && Desc->bFolderAsset;
}

TResult<FAssetEntry> MAssetRegistry::Resolve(FStringView Text, TArrayView<const FName> Wanted) const
{
    TArray<FString> Nouns;
    for (const FName Type : Wanted)
    {
        Nouns.Add(GetNoun(Type));
    }
    const FString Noun = Nouns.IsEmpty() ? FString("asset") : FString::Join(Nouns, " or ");
    const auto IsWanted = [Wanted](FName Type)
    {
        return Wanted.IsEmpty() || Wanted.Contains(Type);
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

    // An exact path wins; otherwise every asset the text could name is a match
    FString Path = FPath::Normalize(Text.TrimStartAndEnd());
    if (Path.StartsWith("Content/"))
    {
        Path = FString(Path.View().Mid(FStringView("Content/").Len()));
    }
    TArray<FAssetEntry> Matches;
    for (const auto& [Id, Entry] : Entries)
    {
        if (!IsWanted(Entry.Type))
        {
            continue;
        }
        const FString ContentPath = GetContentPath(Entry);
        if (ContentPath == Path || GetDisplayPath(Entry).View().Mid(FStringView("Content/").Len()) == Path)
        {
            return Entry;
        }
        if (IsNamedBy(ContentPath, IsFolderAsset(Entry.Type), Path))
        {
            Matches.Add(Entry);
        }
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

bool MAssetRegistry::IsNamedBy(FStringView Path, bool bFolderAsset, FStringView Wanted)
{
    const FString Name = FPath::GetBaseFileName(Path);
    if (!Wanted.Contains("/"))
    {
        const FString Compact = FString(Wanted).Replace(" ", "");
        return Compact.Equals(Name.Replace(" ", ""), ECaseSensitivity::Insensitive)
            || Compact.Equals(FPath::GetFileName(Path).Replace(" ", ""), ECaseSensitivity::Insensitive);
    }
    const FString Folder = FPath::GetDirectory(Path);
    const FString WithoutExtension = Folder.IsEmpty() ? Name : FString::Format("{}/{}", Folder, Name);
    return Wanted.Equals(Path, ECaseSensitivity::Insensitive)
        || Wanted.Equals(WithoutExtension, ECaseSensitivity::Insensitive)
        || (bFolderAsset && Wanted.Equals(Folder, ECaseSensitivity::Insensitive));
}

TResult<void> MAssetRegistry::Rescan()
{
    Entries.Clear();
    if (!FFileSystem::IsDirectory(ContentDirectory))
    {
        return {};
    }

    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ContentDirectory, true);
    ENGINE_RETURN_IF_ERROR(Files);

    TArray<FString> Problems;
    for (const FString& File : Files.GetValue())
    {
        if (!FAssetMetaFile::IsMetaPath(File))
        {
            continue;
        }

        TArray<FString> Warnings;
        const TResult<FAssetMeta> Meta = FAssetMetaFile::Load(File, &Warnings);
        for (const FString& Warning : Warnings)
        {
            FLog::Warning(LogAssetRegistry, "{}", Warning);
        }
        if (Meta.IsError())
        {
            Problems.Add(Meta.GetError().Message);
            continue;
        }

        const FString SourcePath = File.LeftChop(FAssetMeta::FileExtension.Len() + 1);
        if (!FFileSystem::IsFile(SourcePath))
        {
            Problems.Add(
                FString::Format("'{}' describes '{}', which does not exist. Restore the file or delete the .meta file.",
                    File, SourcePath));
            continue;
        }

        if (const FAssetEntry* const Existing = Entries.Find(Meta->Id))
        {
            Problems.Add(FString::Format("'{}' and '{}' have the same asset id {}. Give one of them a new id.",
                Existing->SourcePath, SourcePath, Meta->Id));
            continue;
        }

        const FAssetTypeDesc* const Type = AssetTypes.FindDesc(FName::FromRuntime(Meta->Type));
        Entries.Add(Meta->Id, FAssetEntry{Meta->Id, Type != nullptr ? Type->Name : GetUnknownType(Meta->Type), SourcePath});
    }

    if (!Problems.IsEmpty())
    {
        return MakeError("The content in '{}' has {} problem(s):\n{}", ContentDirectory, Problems.Num(),
            FString::Join(Problems, "\n"));
    }
    return {};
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

    FLog::Warning(LogAssetRegistry, "No module loads the type '{}'. Its assets are listed and saved back unchanged.", Type);
    UnknownTypes.Add(MakeUnique<FString>(Type));
    return FName::FromRuntime(*UnknownTypes.Last());
}

TResult<FString> MAssetRegistry::FindSourcePath(FAssetId Id, FName Expected) const
{
    const FAssetEntry* const Entry = FindAsset(Id);
    if (Entry == nullptr)
    {
        return MakeError(
            "No asset has the id {}. Check the id, and that the asset's .meta file is in '{}'.", Id, ContentDirectory);
    }
    if (Entry->Type != Expected)
    {
        return MakeError("The asset {} ('{}') is a {}, not a {}.", Id, Entry->SourcePath, Entry->Type.GetText(),
            Expected.GetText());
    }
    return Entry->SourcePath;
}
