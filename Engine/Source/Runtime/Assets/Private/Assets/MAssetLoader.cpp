#include "Assets/MAssetLoader.h"

#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Images/Library/FImageFile.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FGltfFile.h"
#include "Meshes/Library/FMeshes.h"

static constexpr FLogCategory LogAssetLoader{"Assets"};

// What a mesh's read hands back, or why it failed. Only the job writes it, and only before it is done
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

    /** True when its model can be cooked, so cooked data was looked for */
    bool bLookedForCooked = false;

    /** True when everything it read came from cooked data */
    bool bFromCooked = false;
};

MAssetLoader::MAssetLoader(const MAssetRegistry& InRegistry, MJobSystem* InJobs)
    : Registry(InRegistry), Jobs(InJobs)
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
    if (!bWithImages || Entry->bMadeInCode || Entry->Images.IsSet() || !Entry->Error.IsEmpty() || (Entry->Read.IsValid() && Entry->Read->bImages))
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
    FMeshes::Finish(Data);
    FMeshEntry& Entry = Meshes.FindOrAdd(Id);
    Entry.Data = MakeShared<FMeshData>(MoveTemp(Data));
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
        const TResult<FString> Path = Registry.FindSourcePath(Id, EAssetType::Texture);
        TResult<FGrayImage> Read = Path.IsOk() ? FImageFile::LoadGray(Path.GetValue()) : TResult<FGrayImage>(Path.GetError());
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

TOptional<TArray<FImage>> MAssetLoader::TakeImages(FAssetId Id)
{
    FMeshEntry* const Entry = Meshes.Find(Id);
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
    if (FMeshEntry* const Mesh = bWithImages ? &Meshes.FindOrAdd(Id) : Meshes.Find(Id); Mesh != nullptr && !Mesh->bMadeInCode)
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
        if (!Entry.bMadeInCode && !Entry.Read.IsValid() && !Entry.Images.IsSet() && (!Entry.Data.IsValid() || Entry.Data.GetOwnerCount() == 1))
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
    ENGINE_TRACE_COUNTER("Assets.DerivedHits", DerivedHits);
    ENGINE_TRACE_COUNTER("Assets.DerivedMisses", DerivedMisses);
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
    const TResult<FString> Path = Registry.FindSourcePath(Id, EAssetType::Mesh);
    if (Path.IsError())
    {
        Read->Error = Path.GetError().Message;
        FinishRead(Id, Entry);
        return;
    }

    // The worker writes only into its own result; the entry takes it on the main thread
    const FString File = Path.GetValue();
    const FString Cooked = FCookedFile::CanCook(File) ? FCookedFile::GetDirectory(Registry.GetContentDirectory()) : FString();
    const auto Work = [Read, File, Cooked](int32, int32, int32)
    {
        if (!Cooked.IsEmpty())
        {
            ReadCooked(*Read, File, Cooked);
        }
        if (Read->bData && !Read->Data.IsSet())
        {
            TResult<FMeshData> Data = FGltfFile::Load(File);
            if (Data.IsError())
            {
                Read->Error = Data.GetError().Message;
                return;
            }
            Read->Data = Data.StealValue();
        }
        if (Read->bImages && !Read->Images.IsSet())
        {
            TResult<TArray<FImage>> Images = FGltfFile::LoadImages(File, Read->ImageWarnings);
            if (Images.IsError())
            {
                Read->Error = Images.GetError().Message;
                return;
            }
            Read->Images = Images.StealValue();
        }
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

void MAssetLoader::ReadCooked(FMeshRead& Read, FStringView File, FStringView Directory)
{
    ENGINE_TRACE_SCOPE("Assets.ReadDerived");
    const TResult<uint64> Key = FCookedFile::ReadKey(File);
    if (Key.IsError())
    {
        return;
    }
    Read.bLookedForCooked = true;
    Read.bFromCooked = true;

    // A missing or bad file leaves its part to be read from the source
    if (Read.bData)
    {
        const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(FCookedFile::GetPath(Directory, Key.GetValue(), "mesh"));
        TResult<FMeshData> Data = Bytes.IsOk() ? FCookedFile::ReadMesh(Bytes.GetValue(), Key.GetValue()) : TResult<FMeshData>(Bytes.GetError());
        if (Data.IsOk())
        {
            Read.Data = Data.StealValue();
        }
        Read.bFromCooked = Data.IsOk();
    }
    if (Read.bImages)
    {
        TArray<FString> Warnings;
        const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(FCookedFile::GetPath(Directory, Key.GetValue(), "images"));
        TResult<TArray<FImage>> Images = Bytes.IsOk() ? FCookedFile::ReadImages(Bytes.GetValue(), Key.GetValue(), Warnings) : TResult<TArray<FImage>>(Bytes.GetError());
        if (Images.IsOk())
        {
            Read.Images = Images.StealValue();
            Read.ImageWarnings = MoveTemp(Warnings);
        }
        Read.bFromCooked = Read.bFromCooked && Images.IsOk();
    }
}

void MAssetLoader::FinishRead(FAssetId Id, FMeshEntry& Entry)
{
    const TSharedPtr<FMeshRead> Read = MoveTemp(Entry.Read);
    Entry.Job = {};
    if (Read->bLookedForCooked)
    {
        ++(Read->bFromCooked ? DerivedHits : DerivedMisses);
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
        for (const FString& Warning : Entry.Data->Warnings)
        {
            FLog::Warning(LogAssetLoader, "The mesh {}: {}", Id, Warning);
        }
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
