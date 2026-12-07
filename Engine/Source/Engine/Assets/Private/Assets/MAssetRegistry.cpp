#include "Assets/MAssetRegistry.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "FileSystem/MFileWatcher.h"

static constexpr FLogCategory LogAssetRegistry{"Assets"};

TResult<TUniquePtr<MAssetRegistry>> MAssetRegistry::Create(FStringView ContentDirectory)
{
    TUniquePtr<MAssetRegistry> Registry(new MAssetRegistry(ContentDirectory));
    if (const TResult<void> Scanned = Registry->Rescan(); Scanned.IsError())
    {
        return Scanned.GetError();
    }
    return Registry;
}

MAssetRegistry::MAssetRegistry(FStringView InContentDirectory) : ContentDirectory(InContentDirectory)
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
        if (const TResult<void> Scanned = Rescan(); Scanned.IsError())
        {
            FLog::Warning(LogAssetRegistry, "{}", Scanned.GetError().Message);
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
                ChangedAssets.Add(Entry.Id);
            }
        }
    }
}

TResult<FString> MAssetRegistry::LoadText(FAssetId Id, EAssetType Expected) const
{
    const TResult<FString> Path = FindSourcePath(Id, Expected);
    if (Path.IsError())
    {
        return Path.GetError();
    }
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
    { return Left.SourcePath < Right.SourcePath; });
    return Sorted;
}

TResult<void> MAssetRegistry::Rescan()
{
    Entries.Clear();
    if (!FFileSystem::IsDirectory(ContentDirectory))
    {
        return {};
    }

    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ContentDirectory, true);
    if (Files.IsError())
    {
        return Files.GetError();
    }

    TArray<FString> Problems;
    for (const FString& File : Files.GetValue())
    {
        if (!FAssetMetaFile::IsMetaPath(File))
        {
            continue;
        }

        const TResult<FAssetMeta> Meta = FAssetMetaFile::Load(File);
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

        Entries.Add(Meta->Id, FAssetEntry{Meta->Id, Meta->Type, SourcePath});
    }

    if (!Problems.IsEmpty())
    {
        return MakeError("The content in '{}' has {} problem(s):\n{}", ContentDirectory, Problems.Num(),
            FString::Join(Problems, "\n"));
    }
    return {};
}

TResult<FString> MAssetRegistry::FindSourcePath(FAssetId Id, EAssetType Expected) const
{
    const FAssetEntry* const Entry = Find(Id);
    if (Entry == nullptr)
    {
        return MakeError(
            "No asset has the id {}. Check the id, and that the asset's .meta file is in '{}'.", Id, ContentDirectory);
    }
    if (Entry->Type != Expected)
    {
        return MakeError("The asset {} ('{}') is a {}, not a {}.", Id, Entry->SourcePath,
            FAssetTypes::GetName(Entry->Type), FAssetTypes::GetName(Expected));
    }
    return Entry->SourcePath;
}
