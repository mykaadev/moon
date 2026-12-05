#include "Assets/MAssetManager.h"

#include "Assets/MAssetLoader.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "FileSystem/MFileWatcher.h"
#include "Jobs/MJobSystem.h"
#include "Images/Data/FImage.h"
#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FGltfFile.h"
#include "Images/Library/FImageFile.h"
#include "Rendering/MStaticMesh.h"

// What a mesh's decoding job hands back: the images of its file, or why they cannot be read
struct FMeshDecode final
{
    /** The images, once the job succeeded */
    TOptional<TArray<FImage>> Images;

    /** Why it failed, when it did */
    FString Error;
};

// What a texture's decoding job hands back: the image, or why it failed
struct FTextureDecode final
{
    /** The decoded image, once the job succeeded */
    TOptional<FImage> Image;

    /** Why it failed, when it did */
    FString Error;
};
#include "Input/Library/FInputActionFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "Input/Data/FInputActionSet.h"

#include "Assets/MAssetRegistry.h"
#include "Audio/MSound.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"

static constexpr FLogCategory LogAssetManager{"Assets"};

TResult<TUniquePtr<MAssetManager>> MAssetManager::Create(FStringView ContentDirectory, MRenderer& InRenderer, MJobSystem& InJobs)
{
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory);
    if (Registry.IsError())
    {
        return Registry.GetError();
    }
    FLog::Info(LogAssetManager, "Found {} asset(s) in '{}'.", Registry.GetValue()->Num(), ContentDirectory);
    return TUniquePtr<MAssetManager>(new MAssetManager(Registry.StealValue(), InRenderer, InJobs));
}

MAssetManager::MAssetManager(TUniquePtr<MAssetRegistry> InRegistry, MRenderer& InRenderer, MJobSystem& InJobs)
    : Renderer(InRenderer), Jobs(InJobs), Registry(MoveTemp(InRegistry)), Loader(MakeUnique<MAssetLoader>(*Registry, &InJobs))
{
#if !ENGINE_BUILD_SHIPPING
    // Files changed by other programs, such as an image editor, reload while the program runs; a program without content has none to watch
    if (!FFileSystem::IsDirectory(Registry->GetContentDirectory()))
    {
        return;
    }
    if (TResult<TUniquePtr<MFileWatcher>> Created = MFileWatcher::Create(Registry->GetContentDirectory()); Created.IsOk())
    {
        Watcher = Created.StealValue();
    }
    else
    {
        FLog::Warning(LogAssetManager, "Changed content files will not reload: {}", Created.GetError().Message);
    }
#endif
}

MAssetManager::~MAssetManager()
{
    // A decode still running writes into its own shared result, so it may finish after the manager
    for (const FPendingTexture& Pending : PendingTextures)
    {
        Jobs.Wait(Pending.Job);
    }
    for (const FPendingMesh& Pending : PendingMeshes)
    {
        Jobs.Wait(Pending.Job);
    }
}

TResult<TSharedPtr<MTexture>> MAssetManager::LoadTexture(FAssetId Id)
{
    if (const TWeakPtr<MTexture>* const Cached = Textures.Find(Id))
    {
        if (TSharedPtr<MTexture> Alive = Cached->Pin())
        {
            return Alive;
        }
    }

    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Texture);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }

    const TResult<FImage> Image = FImageFile::Load(SourcePath.GetValue());
    if (Image.IsError())
    {
        return Image.GetError();
    }
    TResult<TUniquePtr<MTexture>> Loaded = Renderer.CreateTexture(Image.GetValue(), SourcePath.GetValue());
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MTexture> Texture(Loaded.StealValue());
    Textures.Add(Id, TWeakPtr<MTexture>(Texture));
    return Texture;
}

void MAssetManager::RequestTexture(FAssetId Id)
{
    if (FindTexture(Id).IsValid() || FailedTextures.Contains(Id))
    {
        return;
    }
    for (const FPendingTexture& Pending : PendingTextures)
    {
        if (Pending.Id == Id)
        {
            return;
        }
    }
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Texture);
    if (SourcePath.IsError())
    {
        FLog::Error(LogAssetManager, "A texture cannot be loaded: {}", SourcePath.GetError().Message);
        FailedTextures.Add(Id);
        return;
    }

    StartDecode(Id, SourcePath.GetValue(), false);
}

void MAssetManager::StartDecode(FAssetId Id, FStringView Path, bool bReload)
{
    // The worker only reads the file and decodes it; the texture is made on the main thread
    TSharedPtr<FTextureDecode> Result = MakeShared<FTextureDecode>();
    const FString File(Path);
    const FJobHandle Job = Jobs.Start(1, 1, [Result, File](int32, int32, int32)
    {
        TResult<FImage> Image = FImageFile::Load(File);
        if (Image.IsError())
        {
            Result->Error = Image.GetError().Message;
            return;
        }
        Result->Image = Image.StealValue();
    });
    PendingTextures.Add({.Id = Id, .Job = Job, .Result = Result, .bReload = bReload});
}

TSharedPtr<MTexture> MAssetManager::FindTexture(FAssetId Id) const
{
    if (const TSharedPtr<MTexture>* const Requested = RequestedTextures.Find(Id))
    {
        return *Requested;
    }
    if (const TWeakPtr<MTexture>* const Cached = Textures.Find(Id))
    {
        return Cached->Pin();
    }
    return {};
}

void MAssetManager::Update()
{
    ChangedFiles.SetNum(0);
    if (Watcher.IsValid())
    {
        ChangedFiles = Watcher->Poll();
        if (!ChangedFiles.IsEmpty())
        {
            ApplyChanges();
        }
    }
    for (int32 Index = PendingTextures.Num() - 1; Index >= 0; --Index)
    {
        const FPendingTexture& Pending = PendingTextures[Index];
        if (!MJobSystem::IsDone(Pending.Job))
        {
            continue;
        }
        if (Pending.Result->Image.IsSet())
        {
            const FString Name = FString::Format("{}", Pending.Id);
            TResult<TUniquePtr<MTexture>> Created = Renderer.CreateTexture(Pending.Result->Image.GetValue(), Name);
            const TSharedPtr<MTexture> Loaded = Pending.bReload ? FindTexture(Pending.Id) : TSharedPtr<MTexture>();
            if (Created.IsOk() && Loaded.IsValid())
            {
                // The loaded texture takes the new image; the old one goes with the new object
                Loaded->SwapImage(*Created.GetValue());
                FLog::Info(LogAssetManager, "Reloaded the texture {}.", Pending.Id);
            }
            else if (Created.IsOk())
            {
                TSharedPtr<MTexture> Texture(Created.StealValue());
                Textures.Add(Pending.Id, TWeakPtr<MTexture>(Texture));
                RequestedTextures.Add(Pending.Id, Texture);
            }
            else
            {
                FLog::Error(LogAssetManager, "A texture cannot be loaded: {}", Created.GetError().Message);
                FailedTextures.Add(Pending.Id);
            }
        }
        else
        {
            FLog::Error(LogAssetManager, "A texture cannot be loaded: {}", Pending.Result->Error);
            FailedTextures.Add(Pending.Id);
        }
        PendingTextures.RemoveAt(Index);
    }
    Loader->Update();
    FinishMeshes();
}

bool MAssetManager::IsLoading() const
{
    return !PendingTextures.IsEmpty() || !PendingMeshes.IsEmpty() || Loader->IsLoading();
}

TResult<TSharedPtr<MStaticMesh>> MAssetManager::LoadMesh(FAssetId Id)
{
    if (const TSharedPtr<MStaticMesh> Loaded = FindMesh(Id); Loaded.IsValid())
    {
        return Loaded;
    }
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Mesh);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    const TResult<TSharedPtr<const FMeshData>> Data = Loader->LoadMeshData(Id);
    if (Data.IsError())
    {
        return Data.GetError();
    }
    TResult<TArray<FImage>> Images = FGltfFile::LoadImages(SourcePath.GetValue());
    if (Images.IsError())
    {
        return Images.GetError();
    }
    TResult<TUniquePtr<MStaticMesh>> Loaded = Renderer.CreateMesh(*Data.GetValue(), Images.GetValue(), FString::Format("{}", Id));
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MStaticMesh> Mesh(Loaded.StealValue());
    Meshes.Add(Id, Mesh);
    return Mesh;
}

void MAssetManager::RequestMesh(FAssetId Id)
{
    if (FindMesh(Id).IsValid() || FailedMeshes.Contains(Id))
    {
        return;
    }
    for (const FPendingMesh& Pending : PendingMeshes)
    {
        if (Pending.Id == Id)
        {
            return;
        }
    }
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Mesh);
    if (SourcePath.IsError())
    {
        FLog::Error(LogAssetManager, "A mesh cannot be loaded: {}", SourcePath.GetError().Message);
        FailedMeshes.Add(Id);
        return;
    }
    Loader->RequestMeshData(Id);
    StartMeshDecode(Id, SourcePath.GetValue());
}

TSharedPtr<MStaticMesh> MAssetManager::FindMesh(FAssetId Id) const
{
    if (const TSharedPtr<MStaticMesh>* const Loaded = Meshes.Find(Id))
    {
        return *Loaded;
    }
    return {};
}

void MAssetManager::StartMeshDecode(FAssetId Id, FStringView Path)
{
    // The worker decodes the file's images while the loader reads its data; the GPU objects are made on the main thread
    TSharedPtr<FMeshDecode> Result = MakeShared<FMeshDecode>();
    const FString File(Path);
    const FJobHandle Job = Jobs.Start(1, 1, [Result, File](int32, int32, int32)
    {
        TResult<TArray<FImage>> Images = FGltfFile::LoadImages(File);
        if (Images.IsError())
        {
            Result->Error = Images.GetError().Message;
            return;
        }
        Result->Images = Images.StealValue();
    });
    PendingMeshes.Add({.Id = Id, .Job = Job, .Result = Result});
}

void MAssetManager::FinishMeshes()
{
    for (int32 Index = PendingMeshes.Num() - 1; Index >= 0; --Index)
    {
        const FPendingMesh& Pending = PendingMeshes[Index];
        if (!MJobSystem::IsDone(Pending.Job) || Loader->IsLoading(Pending.Id))
        {
            continue;
        }

        // The loader logged why the data cannot be read; a mesh without its images draws white
        const TResult<TSharedPtr<const FMeshData>> Data = Loader->LoadMeshData(Pending.Id);
        if (Data.IsError())
        {
            FailedMeshes.Add(Pending.Id);
            PendingMeshes.RemoveAt(Index);
            continue;
        }
        if (!Pending.Result->Images.IsSet())
        {
            FLog::Warning(LogAssetManager, "The mesh {} draws without its images: {}", Pending.Id, Pending.Result->Error);
        }
        const TArrayView<const FImage> Images = Pending.Result->Images.IsSet() ? TArrayView<const FImage>(Pending.Result->Images.GetValue()) : TArrayView<const FImage>();
        TResult<TUniquePtr<MStaticMesh>> Created = Renderer.CreateMesh(*Data.GetValue(), Images, FString::Format("{}", Pending.Id));
        if (Created.IsOk())
        {
            Meshes.Add(Pending.Id, TSharedPtr<MStaticMesh>(Created.StealValue()));
        }
        else
        {
            FLog::Error(LogAssetManager, "A mesh cannot be loaded: {}", Created.GetError().Message);
            FailedMeshes.Add(Pending.Id);
        }
        PendingMeshes.RemoveAt(Index);
    }
}

TResult<TSharedPtr<MSound>> MAssetManager::LoadSound(FAssetId Id)
{
    if (const TWeakPtr<MSound>* const Cached = Sounds.Find(Id))
    {
        if (TSharedPtr<MSound> Alive = Cached->Pin())
        {
            return Alive;
        }
    }
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Sound);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    TResult<TUniquePtr<MSound>> Loaded = MSound::Load(SourcePath.GetValue());
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MSound> Sound(Loaded.StealValue());
    Sounds.Add(Id, TWeakPtr<MSound>(Sound));
    return Sound;
}

TResult<MDataAsset> MAssetManager::LoadData(FAssetId Id) const
{
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Data);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    return MDataAsset::Load(SourcePath.GetValue());
}

TResult<FInputActionSet> MAssetManager::LoadInputActions(FAssetId Id) const
{
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::InputActions);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(SourcePath.GetValue());
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return FInputActionFile::Parse(Text.GetValue(), SourcePath.GetValue());
}

void MAssetManager::ApplyChanges()
{
    // New, moved or removed files, and changed .meta files, change the index
    bool bRescan = false;
    for (const FFileChange& Change : ChangedFiles)
    {
        bRescan = bRescan || Change.Change != EFileChange::Modified || Change.Path.EndsWith(".meta");
    }
    if (bRescan)
    {
        if (const TResult<void> Scanned = Registry->Rescan(); Scanned.IsError())
        {
            FLog::Warning(LogAssetManager, "{}", Scanned.GetError().Message);
        }
    }

    // A changed texture reloads where it is used; sounds and fonts load fresh the next time
    const TArray<FAssetEntry> Entries = Registry->GetEntries();
    for (const FFileChange& Change : ChangedFiles)
    {
        if (Change.Change != EFileChange::Modified)
        {
            continue;
        }
        for (const FAssetEntry& Entry : Entries)
        {
            if (FPath::Normalize(Entry.SourcePath) != Change.Path)
            {
                continue;
            }
            switch (Entry.Type)
            {
            case EAssetType::Texture:
                Loader->Reload(Entry.Id);
                FailedTextures.Remove(Entry.Id);
                if (FindTexture(Entry.Id).IsValid())
                {
                    StartDecode(Entry.Id, Change.Path, true);
                }
                break;
            case EAssetType::Sound:
                Sounds.Remove(Entry.Id);
                break;
            case EAssetType::Mesh:
                // Read again; the old mesh draws until the new one is ready
                FailedMeshes.Remove(Entry.Id);
                Loader->Reload(Entry.Id);
                if (FindMesh(Entry.Id).IsValid())
                {
                    StartMeshDecode(Entry.Id, Change.Path);
                }
                break;
            case EAssetType::Flipbook:
                Flipbooks.Remove(Entry.Id);
                break;
            default:
                break;
            }
        }
    }
}

TResult<void> MAssetManager::RescanContent()
{
    Loader->ReleaseUnused();
    return Registry->Rescan();
}

const FFlipbook* MAssetManager::FindFlipbook(FAssetId Id)
{
    if (const TOptional<FFlipbook>* const Read = Flipbooks.Find(Id))
    {
        return Read->IsSet() ? &Read->GetValue() : nullptr;
    }
    const TResult<FString> Text = LoadText(Id, EAssetType::Flipbook);
    TResult<FFlipbook> Parsed = Text.IsOk() ? FFlipbooks::Parse(Text.GetValue(), FString::Format("{}", Id)) : TResult<FFlipbook>(Text.GetError());
    if (Parsed.IsError())
    {
        FLog::Error(LogAssetManager, "A flipbook cannot be read: {}", Parsed.GetError().Message);
        Flipbooks.Add(Id, TOptional<FFlipbook>());
        return nullptr;
    }
    const TOptional<FFlipbook>& Kept = Flipbooks.Add(Id, Parsed.StealValue());
    return &Kept.GetValue();
}

TResult<FString> MAssetManager::LoadText(FAssetId Id, EAssetType Expected) const
{
    const TResult<FString> Path = FindSourcePath(Id, Expected);
    if (Path.IsError())
    {
        return Path.GetError();
    }
    return FFileSystem::ReadTextFile(Path.GetValue());
}

TResult<FString> MAssetManager::FindSourcePath(FAssetId Id, EAssetType Expected) const
{
    const FAssetEntry* const Entry = Registry->Find(Id);
    if (Entry == nullptr)
    {
        return MakeError("No asset has the id {}. Check the id, and that the asset's .meta file is in '{}'.", Id, Registry->GetContentDirectory());
    }
    if (Entry->Type != Expected)
    {
        return MakeError("The asset {} ('{}') is a {}, not a {}.", Id, Entry->SourcePath, FAssetTypes::GetName(Entry->Type), FAssetTypes::GetName(Expected));
    }
    return Entry->SourcePath;
}
