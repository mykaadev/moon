#include "Assets/Objects/MAssetLoader.h"

#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"
#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LMemoryLibrary.h"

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

    /** True when its cooked file is missing or old, so its clusters were cut now */
    bool bUncooked = false;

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

uint64 MAssetLoader::GetShape(FAssetId Id) const
{
    const FMeshEntry* const Entry = Meshes.Find(Id);
    return Entry != nullptr ? Entry->Shape : 0;
}

void MAssetLoader::AddMeshData(FAssetId Id, FMeshData Data, uint64 Shape)
{
    // A mesh built on a worker may come with its tree made there
    if (Data.BvhTriangles.IsEmpty())
    {
        LMeshesLibrary::Finish(Data);
    }
    FMeshEntry& Entry = Meshes.FindOrAdd(Id);
    Entry.Data = MakeShared<FMeshData>(MoveTemp(Data));
    Entry.Shape = Shape != 0 ? Shape : NextShape++;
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
            Path.IsOk() ? LImageFileLibrary::LoadGray(Path.GetValue()) : TResult<FGrayImage>(Path.GetError());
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

TResult<void> MAssetLoader::AddImage(FAssetId Id, FImage Image)
{
    if (Image.Format != EImageFormat::Rgba8 || Image.MipCount != 1 || Image.Width <= 0 || Image.Height <= 0
        || Image.Pixels.Num() != LImagesLibrary::GetByteCount(Image.Width, Image.Height, 1))
    {
        return MakeError("An image made in code takes the RGBA8 pixels of one size: {} bytes in {} sizes of {} are not "
                         "{}x{} pixels.",
            Image.Pixels.Num(), Image.MipCount, LImagesLibrary::GetFormatName(Image.Format), Image.Width, Image.Height);
    }
    FImageEntry& Entry = CodeImages.FindOrAdd(Id);
    const bool bSame = Entry.Image.Width == Image.Width && Entry.Image.Height == Image.Height
        && Entry.Image.bSharpPixels == Image.bSharpPixels;
    Entry.Image = MoveTemp(Image);
    Entry.Change.Id = Id;
    Entry.Change.bNew |= !bSame;
    NoteChange(Entry, FImageArea(0, 0, Entry.Image.Width, Entry.Image.Height));
    return {};
}

TResult<void> MAssetLoader::ChangeImage(FAssetId Id, const FImage& Part, int32 X, int32 Y)
{
    FImageEntry* const Entry = CodeImages.Find(Id);
    if (Entry == nullptr)
    {
        return MakeError("No image made in code has the id {}. Make it with AddImage first.", Id);
    }
    if (Part.Format != EImageFormat::Rgba8 || Part.Width < 0 || Part.Height < 0
        || Part.Pixels.Num() < LImagesLibrary::GetByteCount(Part.Width, Part.Height, 1))
    {
        return MakeError("The {} bytes of {} do not make a part of {}x{} RGBA8 pixels.", Part.Pixels.Num(),
            LImagesLibrary::GetFormatName(Part.Format), Part.Width, Part.Height);
    }

    // A brush at the border reaches past it
    FImage& Image = Entry->Image;
    const int32 Left = LMathLibrary::Max(X, 0);
    const int32 Top = LMathLibrary::Max(Y, 0);
    const int32 Right = static_cast<int32>(LMathLibrary::Min(static_cast<int64>(X) + Part.Width, static_cast<int64>(Image.Width)));
    const int32 Bottom = static_cast<int32>(LMathLibrary::Min(static_cast<int64>(Y) + Part.Height, static_cast<int64>(Image.Height)));
    if (Right <= Left || Bottom <= Top)
    {
        return {};
    }
    for (int32 Row = Top; Row < Bottom; ++Row)
    {
        LMemoryLibrary::Copy(&Image.Pixels[(Row * Image.Width + Left) * 4], &Part.Pixels[((Row - Y) * Part.Width + Left - X) * 4],
            static_cast<size_t>(Right - Left) * 4);
    }
    NoteChange(*Entry, FImageArea(Left, Top, Right - Left, Bottom - Top));
    return {};
}

const FImage* MAssetLoader::FindImage(FAssetId Id) const
{
    const FImageEntry* const Entry = CodeImages.Find(Id);
    return Entry != nullptr ? &Entry->Image : nullptr;
}

TArray<FImageChange> MAssetLoader::TakeImageChanges()
{
    TArray<FImageChange> Taken;
    for (auto& [Id, Entry] : CodeImages)
    {
        if (Entry.Change.bNew || !Entry.Change.Areas.IsEmpty())
        {
            Taken.Add(MoveTemp(Entry.Change));
            Entry.Change = FImageChange();
            Entry.Change.Id = Id;
        }
    }
    return Taken;
}

void MAssetLoader::NoteChange(FImageEntry& Entry, const FImageArea& Area)
{
    // A new image is sent whole
    TArray<FImageArea>& Areas = Entry.Change.Areas;
    if (Entry.Change.bNew)
    {
        Areas.Clear();
        return;
    }
    Areas.Add(Area);

    // Areas that overlap, or that are many, become the one around them
    static constexpr int32 MostAreas = 64;
    int64 Pixels = 0;
    int32 Left = Area.X;
    int32 Top = Area.Y;
    int32 Right = Area.X + Area.Width;
    int32 Bottom = Area.Y + Area.Height;
    for (const FImageArea& Each : Areas)
    {
        Pixels += Each.GetPixelCount();
        Left = LMathLibrary::Min(Left, Each.X);
        Top = LMathLibrary::Min(Top, Each.Y);
        Right = LMathLibrary::Max(Right, Each.X + Each.Width);
        Bottom = LMathLibrary::Max(Bottom, Each.Y + Each.Height);
    }
    const FImageArea Around(Left, Top, Right - Left, Bottom - Top);
    if (Areas.Num() > MostAreas || Pixels >= Around.GetPixelCount())
    {
        Areas = {Around};
    }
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
    const bool bImage = CodeImages.Remove(Id);
    if (!bImage && (Mesh == nullptr || !Mesh->bMadeInCode) && (HeightMap == nullptr || !HeightMap->bMadeInCode))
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

TArray<FAssetId> MAssetLoader::TakeUncooked()
{
    TArray<FAssetId> Taken = MoveTemp(Uncooked);
    Uncooked.Clear();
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
    const FString Cooked = bReadCooked && LCookedFileLibrary::CanCook(File)
        ? LCookedFileLibrary::GetDirectory(Registry.GetContentDirectory())
        : FString();
    const TSharedPtr<const FMeshData> Earlier = Entry.Data;
    const auto Work = [Read, File, Cooked, Earlier, Workers = Jobs](int32, int32, int32)
    {
        ReadOnWorker(*Read, File, Cooked, Earlier.Get(), Workers);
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
    FMeshRead& Read, FStringView File, FStringView CookedDirectory, const FMeshData* Earlier, MJobSystem* Workers)
{
    if (!CookedDirectory.IsEmpty())
    {
        ReadCooked(Read, File, CookedDirectory);
    }
    const FMeshImportSettings Settings = Read.bData ? LAssetFileLibrary::LoadMetaOf(File).MeshImport : FMeshImportSettings();
    if (Read.bData && !Read.Data.IsSet())
    {
        TResult<FMeshData> Data = LGltfFileLibrary::Load(File, Settings.Scale);
        if (Data.IsError())
        {
            Read.Error = Data.GetError().Message;
            return;
        }
        LMeshClustersLibrary::Cut(Data.GetValue(), Workers);
        Read.bUncooked = !CookedDirectory.IsEmpty();
        Read.Data = Data.StealValue();
    }
    if (Read.bData)
    {
        LMeshesLibrary::SetSoftness(Read.Data.GetValue(), Settings.Wind);
    }
    if (Read.bImages && !Read.Images.IsSet())
    {
        const FMeshData& Mesh = Read.bData ? Read.Data.GetValue() : *Earlier;
        TResult<TArray<FImage>> Images = LGltfFileLibrary::LoadImages(File, Mesh.Images, Read.ImageWarnings);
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
    const TResult<uint64> Key = LCookedFileLibrary::ReadKey(File);
    if (Key.IsError())
    {
        return;
    }

    // A missing or bad file leaves its part to be read from the source
    if (Read.bData)
    {
        if (const TResult<TArray<uint8>> Bytes =
                LFileSystemLibrary::ReadBinaryFile(LCookedFileLibrary::GetPath(Directory, Key.GetValue(), "mesh"));
            Bytes.IsOk())
        {
            if (TResult<FMeshData> Data = LCookedFileLibrary::ReadMesh(Bytes.GetValue(), Key.GetValue()); Data.IsOk())
            {
                Read.Data = Data.StealValue();
            }
        }
    }
    if (Read.bImages)
    {
        if (const TResult<TArray<uint8>> Bytes =
                LFileSystemLibrary::ReadBinaryFile(LCookedFileLibrary::GetPath(Directory, Key.GetValue(), "images"));
            Bytes.IsOk())
        {
            TArray<FString> Warnings;
            if (TResult<TArray<FImage>> Images = LCookedFileLibrary::ReadImages(Bytes.GetValue(), Key.GetValue(), Warnings);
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
        LLogLibrary::Error(LogAssetLoader, "A mesh cannot be read: {}", Entry.Error);
        return;
    }
    Entry.Error = FString();
    if (Read->Data.IsSet())
    {
        Entry.Data = MakeShared<FMeshData>(MoveTemp(Read->Data.GetValue()));
        Entry.Shape = NextShape++;
        ++MeshReads;
        for (const FString& Warning : Entry.Data->Warnings)
        {
            LLogLibrary::Warning(LogAssetLoader, "The mesh {}: {}", Id, Warning);
        }
    }
    if (Read->bUncooked)
    {
        LLogLibrary::Info(LogAssetLoader,
            "The mesh {} is cut into clusters each time it loads, until the editor or 'asset.cook' cooks it.", Id);
        Uncooked.AddUnique(Id);
    }
    if (Read->Images.IsSet())
    {
        Entry.Images = MoveTemp(Read->Images);
        for (const FString& Warning : Read->ImageWarnings)
        {
            LLogLibrary::Warning(LogAssetLoader, "The mesh {}: {}", Id, Warning);
        }
    }
}
