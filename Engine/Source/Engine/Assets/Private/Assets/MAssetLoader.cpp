#include "Assets/MAssetLoader.h"

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImageFile.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FGltfFile.h"
#include "Meshes/Library/FMeshes.h"

static constexpr FLogCategory LogAssetLoader = FLogCategory("Assets");

// What a mesh's read hands back, or why it failed
struct FMeshRead final
{
    /** The data, once a read of it succeeded */
    TOptional<FMeshData> Data;

    /** The images, once a read of them succeeded */
    TOptional<TArray<FImage>> Images;

    /** The images that cannot be decoded, and why */
    TArray<FString> ImageWarnings;

    /** Why it failed, when it did */
    FString Error;

    /** True when it reads the data */
    bool bData = false;

    /** True when it decodes the images */
    bool bImages = false;

    /** True when Selene is on for the mesh, but its clusters are not cooked */
    bool bUncut = false;

    /** Set when cooked data was looked for: true when everything it read came from it */
    TOptional<bool> bCookedHit;
};

MAssetLoader::MAssetLoader(const MAssetRegistry& InRegistry, MJobSystem* InJobs, const FAssetSettings& InSettings)
    : Registry(InRegistry), Jobs(InJobs), bReadCooked(InSettings.bReadCooked)
{
}

void MAssetLoader::RequestMeshData(FAssetId Id, bool bWithImages)
{
    FMeshEntry* const Entry = Meshes.Find(Id);
    if (Entry == nullptr)
    {
        StartRead(Id, Meshes.Add(Id, FMeshEntry()), true, bWithImages);
        return;
    }
    if (!bWithImages || Entry->bMadeInCode || Entry->Images.IsSet() || !Entry->Error.IsEmpty()
        || (Entry->Read.IsValid() && Entry->Read->bImages))
    {
        return;
    }

    // A read of the data alone is replaced by one with the images
    StartRead(Id, *Entry, !Entry->Data.IsValid(), true);
}

TSharedPtr<const FMeshData> MAssetLoader::FindMeshData(FAssetId Id) const
{
    const FMeshEntry* const Entry = Meshes.Find(Id);
    return Entry != nullptr ? Entry->Data : TSharedPtr<const FMeshData>();
}

TResult<TSharedPtr<const FMeshData>> MAssetLoader::LoadMeshData(FAssetId Id, bool bWithImages)
{
    RequestMeshData(Id, bWithImages);
    FMeshEntry& Entry = *Meshes.Find(Id);
    if (Entry.Read.IsValid() && (!Entry.Data.IsValid() || bWithImages))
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
    // A mesh built on a worker may come with its tree made there
    if (Data.BvhTriangles.IsEmpty())
    {
        FMeshes::Finish(Data);
    }
    FMeshEntry& Entry = Meshes.FindOrAdd(Id);
    Entry.Data = MakeShared<FMeshData>(MoveTemp(Data));
    ++MeshReads;
    Entry.Images.Reset();
    Entry.Error = FString();
    Entry.Job = {};
    Entry.Read.Reset();
    Entry.bMadeInCode = true;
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
        const TResult<FString> Path = Registry.FindFile(Id, FAssetsAssetTypes::Texture);
        TResult<FGrayImage> Read =
            Path.IsOk() ? FImageFile::LoadGray(Path.GetValue()) : TResult<FGrayImage>(Path.GetError());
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
    Entry.bMadeInCode = true;
}

void MAssetLoader::Acquire(FAssetId Id)
{
    if (Id.IsValid())
    {
        ++Holders.FindOrAdd(Id);
    }
}

void MAssetLoader::Release(FAssetId Id)
{
    int32* const Count = Holders.Find(Id);
    if (Count == nullptr || --*Count > 0)
    {
        return;
    }
    Holders.Remove(Id);
    const FMeshEntry* const Mesh = Meshes.Find(Id);
    const FHeightMapEntry* const HeightMap = HeightMaps.Find(Id);
    if ((Mesh == nullptr || !Mesh->bMadeInCode) && (HeightMap == nullptr || !HeightMap->bMadeInCode))
    {
        return;
    }
    if (Mesh != nullptr && Mesh->bMadeInCode)
    {
        Meshes.Remove(Id);
    }
    if (HeightMap != nullptr && HeightMap->bMadeInCode)
    {
        HeightMaps.Remove(Id);
    }
    Removed.AddUnique(Id);
}

TArray<FAssetId> MAssetLoader::TakeRemoved()
{
    TArray<FAssetId> Taken = MoveTemp(Removed);
    Removed.Clear();
    return Taken;
}

TArray<FAssetId> MAssetLoader::TakeUncut()
{
    TArray<FAssetId> Taken = MoveTemp(Uncut);
    Uncut.Clear();
    return Taken;
}

TOptional<TArray<FImage>> MAssetLoader::TakeImages(FAssetId Id)
{
    FMeshEntry* const Entry = Meshes.Find(Id);
    if (Entry != nullptr && Entry->bMadeInCode)
    {
        // A mesh made in code draws without images, each time it is asked for
        return TArray<FImage>();
    }
    if (Entry == nullptr || !Entry->Images.IsSet())
    {
        return {};
    }
    TOptional<TArray<FImage>> Images = MoveTemp(Entry->Images);
    Entry->Images.Reset();
    return Images;
}

void MAssetLoader::Reload(FAssetId Id, bool bWithImages)
{
    // A read that still runs is left to finish into its own result, which nothing takes
    if (FMeshEntry* const Mesh = bWithImages ? &Meshes.FindOrAdd(Id) : Meshes.Find(Id);
        Mesh != nullptr && !Mesh->bMadeInCode)
    {
        StartRead(Id, *Mesh, true, bWithImages);
    }
    if (FHeightMapEntry* const HeightMap = HeightMaps.Find(Id); HeightMap != nullptr && !HeightMap->bMadeInCode)
    {
        // Read again the next time it is asked for
        HeightMap->Image.Reset();
        HeightMap->Error = FString();
    }
}

void MAssetLoader::ReleaseUnused()
{
    TArray<FAssetId> Unused;
    for (const auto& [Id, Entry] : Meshes)
    {
        // Images that wait to be taken keep their mesh, so it is not read again
        if (!Entry.bMadeInCode && !Entry.Read.IsValid() && !Entry.Images.IsSet()
            && (!Entry.Data.IsValid() || Entry.Data.GetOwnerCount() == 1))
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
        if (!Entry.bMadeInCode && (!Entry.Image.IsValid() || Entry.Image.GetOwnerCount() == 1))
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
    ENGINE_TRACE_COUNTER("Assets.CookedHits", CookedHits);
    ENGINE_TRACE_COUNTER("Assets.CookedMisses", CookedMisses);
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

void MAssetLoader::StartRead(FAssetId Id, FMeshEntry& Entry, bool bData, bool bImages)
{
    TSharedPtr<FMeshRead> Read = MakeShared<FMeshRead>();
    Read->bData = bData;
    Read->bImages = bImages;
    Entry.Read = Read;
    const TResult<FString> Path = Registry.FindFile(Id, FAssetsAssetTypes::Mesh);
    if (Path.IsError())
    {
        Read->Error = Path.GetError().Message;
        FinishRead(Id, Entry);
        return;
    }

    // The worker writes only its own result and the entry takes it on the main thread
    const FString File = Path.GetValue();
    const FString Cooked = bReadCooked && FCookedFile::CanCook(File)
        ? FCookedFile::GetDirectory(Registry.GetContentDirectory())
        : FString();
    const TSharedPtr<const FMeshData> Earlier = Entry.Data;
    const auto Work = [Read, File, Cooked, Earlier](int32, int32, int32)
    {
        ReadOnWorker(*Read, File, Cooked, Earlier.Get());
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

void MAssetLoader::ReadOnWorker(
    FMeshRead& Read, FStringView File, FStringView CookedDirectory, const FMeshData* Earlier)
{
    if (!CookedDirectory.IsEmpty())
    {
        ReadCooked(Read, File, CookedDirectory);
    }
    if (Read.bData && !Read.Data.IsSet())
    {
        const FMeshImportSettings Settings = FAssetFile::LoadMetaOf(File).MeshImport;
        TResult<FMeshData> Data = FGltfFile::Load(File, Settings.Scale);
        if (Data.IsError())
        {
            Read.Error = Data.GetError().Message;
            return;
        }
        Read.bUncut = Settings.bSelene && !CookedDirectory.IsEmpty();
        Read.Data = Data.StealValue();
    }
    if (Read.bImages && !Read.Images.IsSet())
    {
        const FMeshData& Mesh = Read.bData ? Read.Data.GetValue() : *Earlier;
        TResult<TArray<FImage>> Images = FGltfFile::LoadImages(File, Mesh.Images, Read.ImageWarnings);
        if (Images.IsError())
        {
            Read.Error = Images.GetError().Message;
            return;
        }
        Read.Images = Images.StealValue();
    }
}

void MAssetLoader::ReadCooked(FMeshRead& Read, FStringView File, FStringView Directory)
{
    ENGINE_TRACE_SCOPE("Assets.ReadCooked");
    const TResult<uint64> Key = FCookedFile::ReadKey(File);
    if (Key.IsError())
    {
        return;
    }

    // A missing or bad file leaves its part to be read from the source
    if (Read.bData)
    {
        if (const TResult<TArray<uint8>> Bytes =
                FFileSystem::ReadBinaryFile(FCookedFile::GetPath(Directory, Key.GetValue(), "mesh"));
            Bytes.IsOk())
        {
            if (TResult<FMeshData> Data = FCookedFile::ReadMesh(Bytes.GetValue(), Key.GetValue()); Data.IsOk())
            {
                Read.Data = Data.StealValue();
            }
        }
    }
    if (Read.bImages)
    {
        if (const TResult<TArray<uint8>> Bytes =
                FFileSystem::ReadBinaryFile(FCookedFile::GetPath(Directory, Key.GetValue(), "images"));
            Bytes.IsOk())
        {
            TArray<FString> Warnings;
            if (TResult<TArray<FImage>> Images = FCookedFile::ReadImages(Bytes.GetValue(), Key.GetValue(), Warnings);
                Images.IsOk())
            {
                Read.Images = Images.StealValue();
                Read.ImageWarnings = MoveTemp(Warnings);
            }
        }
    }
    Read.bCookedHit = (!Read.bData || Read.Data.IsSet()) && (!Read.bImages || Read.Images.IsSet());
}

void MAssetLoader::FinishRead(FAssetId Id, FMeshEntry& Entry)
{
    const TSharedPtr<FMeshRead> Read = MoveTemp(Entry.Read);
    Entry.Job = {};
    if (Read->bCookedHit.IsSet())
    {
        ++(Read->bCookedHit.GetValue() ? CookedHits : CookedMisses);
    }
    if (!Read->Error.IsEmpty())
    {
        // A reload that fails keeps the data read before
        Entry.Error = Read->Error;
        FLog::Error(LogAssetLoader, "A mesh cannot be read: {}", Entry.Error);
        return;
    }
    Entry.Error = FString();
    if (Read->Data.IsSet())
    {
        Entry.Data = MakeShared<FMeshData>(MoveTemp(Read->Data.GetValue()));
        ++MeshReads;
        for (const FString& Warning : Entry.Data->Warnings)
        {
            FLog::Warning(LogAssetLoader, "The mesh {}: {}", Id, Warning);
        }
    }
    if (Read->bUncut)
    {
        FLog::Info(LogAssetLoader, "The mesh {} draws whole until it is cooked, by the editor or by 'asset.cook'.", Id);
        Uncut.AddUnique(Id);
    }
    if (Read->Images.IsSet())
    {
        Entry.Images = MoveTemp(Read->Images);
        for (const FString& Warning : Read->ImageWarnings)
        {
            FLog::Warning(LogAssetLoader, "The mesh {}: {}", Id, Warning);
        }
    }
}
