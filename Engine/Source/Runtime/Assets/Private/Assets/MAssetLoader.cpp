#include "Assets/MAssetLoader.h"

#include "Assets/Library/FAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Images/Library/FImageFile.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FGltfFile.h"
#include "Meshes/Library/FMeshes.h"

static constexpr FLogCategory LogAssetLoader{"Assets"};

// What a mesh's read hands back: the data and its warnings, or why it failed. Only the job writes it, and only before it is done
struct FMeshRead final
{
    /** The data, once the read succeeded */
    TOptional<FMeshData> Data;

    /** What the read left out or could not do well */
    TArray<FString> Warnings;

    /** Why it failed, when it did */
    FString Error;
};

MAssetLoader::MAssetLoader(const MAssetRegistry& InRegistry, MJobSystem* InJobs)
    : Registry(InRegistry), Jobs(InJobs)
{
}

MAssetLoader::~MAssetLoader()
{
    // A running read writes only into its own result, which it shares, so this only keeps reads from outliving the loader
    for (const auto& [Id, Entry] : Meshes)
    {
        if (Jobs != nullptr)
        {
            Jobs->WaitOwn(Entry.Job);
        }
    }
}

void MAssetLoader::RequestMeshData(FAssetId Id)
{
    if (Meshes.Contains(Id))
    {
        return;
    }
    StartRead(Id, Meshes.Add(Id, FMeshEntry()));
}

TSharedPtr<const FMeshData> MAssetLoader::FindMeshData(FAssetId Id) const
{
    const FMeshEntry* const Entry = Meshes.Find(Id);
    return Entry != nullptr ? Entry->Data : TSharedPtr<const FMeshData>();
}

TResult<TSharedPtr<const FMeshData>> MAssetLoader::LoadMeshData(FAssetId Id)
{
    RequestMeshData(Id);
    FMeshEntry& Entry = *Meshes.Find(Id);
    if (Entry.Read.IsValid() && !Entry.Data.IsValid())
    {
        if (Jobs != nullptr)
        {
            Jobs->WaitOwn(Entry.Job);
        }
        FinishRead(Id, Entry);
    }
    if (Entry.Data.IsValid())
    {
        return Entry.Data;
    }
    return MakeError("{}", Entry.Error);
}

void MAssetLoader::AddMeshData(FAssetId Id, FMeshData Data)
{
    FMeshes::Finish(Data);
    FMeshEntry& Entry = Meshes.FindOrAdd(Id);
    Entry.Data = MakeShared<FMeshData>(MoveTemp(Data));
    Entry.Warnings.Clear();
    Entry.Error = FString();
    Entry.Job = {};
    Entry.Read.Reset();
    Entry.Generation = ++LastGeneration;
}

TResult<TSharedPtr<const FGrayImage>> MAssetLoader::LoadHeightMap(FAssetId Id)
{
    FHeightMapEntry& Entry = HeightMaps.FindOrAdd(Id);
    if (Entry.Image.IsValid())
    {
        return Entry.Image;
    }
    if (Entry.Error.IsEmpty())
    {
        const TResult<FString> Path = FindPath(Id, EAssetType::Texture);
        TResult<FGrayImage> Read = Path.IsOk() ? FImageFile::LoadGray(Path.GetValue()) : TResult<FGrayImage>(Path.GetError());
        Entry.Generation = ++LastGeneration;
        if (Read.IsOk())
        {
            Entry.Image = MakeShared<FGrayImage>(Read.StealValue());
            return Entry.Image;
        }
        Entry.Error = Read.GetError().Message;
    }
    return MakeError("{}", Entry.Error);
}

void MAssetLoader::AddHeightMap(FAssetId Id, FGrayImage Image)
{
    FHeightMapEntry& Entry = HeightMaps.FindOrAdd(Id);
    Entry.Image = MakeShared<FGrayImage>(MoveTemp(Image));
    Entry.Error = FString();
    Entry.Generation = ++LastGeneration;
}

TArrayView<const FString> MAssetLoader::GetWarnings(FAssetId Id) const
{
    const FMeshEntry* const Entry = Meshes.Find(Id);
    return Entry != nullptr ? TArrayView<const FString>(Entry->Warnings) : TArrayView<const FString>();
}

uint32 MAssetLoader::GetGeneration(FAssetId Id) const
{
    if (const FMeshEntry* const Entry = Meshes.Find(Id))
    {
        return Entry->Generation;
    }
    if (const FHeightMapEntry* const Entry = HeightMaps.Find(Id))
    {
        return Entry->Generation;
    }
    return 0;
}

void MAssetLoader::Reload(FAssetId Id)
{
    // A read that still runs is left to finish into its own result, which nothing takes
    if (FMeshEntry* const Entry = Meshes.Find(Id))
    {
        StartRead(Id, *Entry);
    }
    if (FHeightMapEntry* const Entry = HeightMaps.Find(Id))
    {
        // Read again the next time it is asked for
        Entry->Image.Reset();
        Entry->Error = FString();
        Entry->Generation = ++LastGeneration;
    }
}

void MAssetLoader::ReleaseUnused()
{
    TArray<FAssetId> Unused;
    for (const auto& [Id, Entry] : Meshes)
    {
        if (!Entry.Read.IsValid() && Entry.Data.IsValid() && Entry.Data.GetOwnerCount() == 1)
        {
            Unused.Add(Id);
        }
    }
    for (const FAssetId Id : Unused)
    {
        Meshes.Remove(Id);
    }
    Unused.Clear();
    for (const auto& [Id, Entry] : HeightMaps)
    {
        if (Entry.Image.IsValid() && Entry.Image.GetOwnerCount() == 1)
        {
            Unused.Add(Id);
        }
    }
    for (const FAssetId Id : Unused)
    {
        HeightMaps.Remove(Id);
    }
}

void MAssetLoader::Update()
{
    for (auto& [Id, Entry] : Meshes)
    {
        if (Entry.Read.IsValid() && MJobSystem::IsDone(Entry.Job))
        {
            FinishRead(Id, Entry);
        }
    }
}

bool MAssetLoader::IsLoading() const
{
    for (const auto& [Id, Entry] : Meshes)
    {
        if (Entry.Read.IsValid())
        {
            return true;
        }
    }
    return false;
}

bool MAssetLoader::IsLoading(FAssetId Id) const
{
    const FMeshEntry* const Entry = Meshes.Find(Id);
    return Entry != nullptr && Entry->Read.IsValid();
}

void MAssetLoader::StartRead(FAssetId Id, FMeshEntry& Entry)
{
    TSharedPtr<FMeshRead> Read = MakeShared<FMeshRead>();
    Entry.Read = Read;
    const TResult<FString> Path = FindPath(Id, EAssetType::Mesh);
    if (Path.IsError())
    {
        Read->Error = Path.GetError().Message;
        FinishRead(Id, Entry);
        return;
    }

    // The worker writes only into its own result; the entry takes it on the main thread
    const FString File = Path.GetValue();
    const auto Work = [Read, File](int32, int32, int32)
    {
        TResult<FMeshData> Data = FGltfFile::Load(File, Read->Warnings);
        if (Data.IsError())
        {
            Read->Error = Data.GetError().Message;
            return;
        }
        Read->Data = Data.StealValue();
    };
    if (Jobs != nullptr)
    {
        Entry.Job = Jobs->Start(1, 1, Work);
    }
    else
    {
        Work(0, 1, 0);
        FinishRead(Id, Entry);
    }
}

void MAssetLoader::FinishRead(FAssetId Id, FMeshEntry& Entry)
{
    const TSharedPtr<FMeshRead> Read = MoveTemp(Entry.Read);
    Entry.Read.Reset();
    Entry.Job = {};
    Entry.Generation = ++LastGeneration;
    if (!Read->Data.IsSet())
    {
        // A reload that fails keeps the data read before
        Entry.Error = Read->Error;
        FLog::Error(LogAssetLoader, "A mesh cannot be read: {}", Entry.Error);
        return;
    }
    Entry.Data = MakeShared<FMeshData>(MoveTemp(Read->Data.GetValue()));
    Entry.Error = FString();
    Entry.Warnings = MoveTemp(Read->Warnings);
    for (const FString& Warning : Entry.Warnings)
    {
        FLog::Warning(LogAssetLoader, "The mesh {}: {}", Id, Warning);
    }
}

TResult<FString> MAssetLoader::FindPath(FAssetId Id, EAssetType Expected) const
{
    const FAssetEntry* const Entry = Registry.Find(Id);
    if (Entry == nullptr)
    {
        return MakeError("No asset has the id {}. Check the id, and that the asset's .meta file is in '{}'.", Id, Registry.GetContentDirectory());
    }
    if (Entry->Type != Expected)
    {
        return MakeError("The asset {} ('{}') is a {}, not a {}.", Id, Entry->SourcePath, FAssetTypes::GetName(Entry->Type), FAssetTypes::GetName(Expected));
    }
    return Entry->SourcePath;
}
