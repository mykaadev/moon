#include "Rendering/MRenderAssets.h"

#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Data/FImage.h"
#include "Images/Library/FImageFile.h"
#include "Images/Library/FImages.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Data/FMeshData.h"
#include "Profiling/MTraceScope.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"

static constexpr FLogCategory LogRenderAssets{"Assets"};

// What a texture's decoding job hands back: the image, or why it failed
struct FTextureDecode final
{
    /** The decoded image, once the job succeeded */
    TOptional<FImage> Image;

    /** Why it failed, when it did */
    FString Error;
};

MRenderAssets::MRenderAssets(const MAssetRegistry& InRegistry, MRenderer& InRenderer, MJobSystem& InJobs)
    : Renderer(InRenderer),
      Jobs(InJobs),
      Registry(InRegistry),
      Loader(MakeUnique<MAssetLoader>(InRegistry, &InJobs))
{
}

MRenderAssets::~MRenderAssets()
{
    // A decode still running writes into its own shared result, so it may finish after the manager
    for (const FPendingTexture& Pending : PendingTextures)
    {
        Jobs.Wait(Pending.Job);
    }
}

TResult<TSharedPtr<MTexture>> MRenderAssets::LoadTexture(FAssetId Id)
{
    if (const TWeakPtr<MTexture>* const Cached = Textures.Find(Id))
    {
        if (TSharedPtr<MTexture> Alive = Cached->Pin())
        {
            return Alive;
        }
    }

    const TResult<FString> SourcePath = Registry.FindSourcePath(Id, EAssetType::Texture);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }

    const TResult<FImage> Image = FImageFile::Load(SourcePath.GetValue());
    if (Image.IsError())
    {
        return Image.GetError();
    }
    TResult<TUniquePtr<MTexture>> Loaded = Renderer.CreateTexture(Image.GetValue(), GetDisplayName(Id));
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MTexture> Texture(Loaded.StealValue());
    Textures.Add(Id, TWeakPtr<MTexture>(Texture));
    return Texture;
}

void MRenderAssets::RequestTexture(FAssetId Id)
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
    const TResult<FString> SourcePath = Registry.FindSourcePath(Id, EAssetType::Texture);
    if (SourcePath.IsError())
    {
        FLog::Error(LogRenderAssets, "A texture cannot be loaded: {}", SourcePath.GetError().Message);
        FailedTextures.Add(Id);
        return;
    }

    StartDecode(Id, SourcePath.GetValue(), ETextureUse::Sprite, false);
}

void MRenderAssets::StartDecode(FAssetId Id, FStringView Path, ETextureUse Use, bool bReload)
{
    // The worker only reads the file and decodes it; the texture is made on the main thread
    TSharedPtr<FTextureDecode> Result = MakeShared<FTextureDecode>();
    const FString File(Path);
    const FJobHandle Job = Jobs.Start(1, 1,
        [Result, File, Use](int32, int32, int32)
        {
            TResult<FImage> Image = FImageFile::Load(File);
            if (Image.IsError())
            {
                Result->Error = Image.GetError().Message;
                return;
            }
            if (Use != ETextureUse::Sprite)
            {
                Image->bSrgb = Use == ETextureUse::MeshColor;
                if (const TResult<void> Made = FImages::MakeMips(Image.GetValue()); Made.IsError())
                {
                    Result->Error = Made.GetError().Message;
                    return;
                }
            }
            Result->Image = Image.StealValue();
        });
    PendingTextures.Add({.Id = Id, .Job = Job, .Result = Result, .bReload = bReload, .Use = Use});
}

TArray<FAssetId> MRenderAssets::RequestMeshTextures(const FMeshData& Data)
{
    TArray<FAssetId> Waiting;
    const auto Request = [this, &Waiting](FAssetId Id, bool bSrgb)
    {
        if (!Id.IsValid() || FindMeshTexture(Id, bSrgb).IsValid() || FailedTextures.Contains(Id))
        {
            return;
        }
        Waiting.AddUnique(Id);
        const ETextureUse Use = bSrgb ? ETextureUse::MeshColor : ETextureUse::MeshLinear;
        for (const FPendingTexture& Pending : PendingTextures)
        {
            if (Pending.Id == Id && Pending.Use == Use)
            {
                return;
            }
        }
        const TResult<FString> SourcePath = Registry.FindSourcePath(Id, EAssetType::Texture);
        if (SourcePath.IsError())
        {
            FLog::Error(LogRenderAssets, "A material's image cannot be loaded: {}", SourcePath.GetError().Message);
            FailedTextures.Add(Id);
            return;
        }
        StartDecode(Id, SourcePath.GetValue(), Use, false);
    };
    for (const FMeshMaterial& Material : Data.Materials)
    {
        Request(Material.ColorMap, true);
        Request(Material.LayerWeights, false);
        for (const FMaterialLayer& Layer : Material.Layers)
        {
            Request(Layer.BaseColor, true);
            Request(Layer.Normal, false);
            Request(Layer.Orm, false);
        }
    }
    return Waiting;
}

TSharedPtr<MTexture> MRenderAssets::FindMeshTexture(FAssetId Id, bool bSrgb) const
{
    const TSharedPtr<MTexture>* const Found = (bSrgb ? ColorMeshTextures : LinearMeshTextures).Find(Id);
    return Found != nullptr ? *Found : TSharedPtr<MTexture>();
}

TSharedPtr<MTexture> MRenderAssets::FindTexture(FAssetId Id) const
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

void MRenderAssets::Update()
{
    if (!Registry.GetChangedAssets().IsEmpty())
    {
        ApplyChanges();
    }
    FinishTextures();
    Loader->Update();
    FinishMeshes();

    // A mesh made in code that went away frees its pages once the frames in flight are done with them
    for (const FAssetId Id : Loader->TakeRemoved())
    {
        Meshes.Remove(Id);
        PendingMeshes.Remove(Id);
        FailedMeshes.Remove(Id);
    }
}

void MRenderAssets::FinishTextures()
{
    for (int32 Index = PendingTextures.Num() - 1; Index >= 0; --Index)
    {
        const FPendingTexture& Pending = PendingTextures[Index];
        if (!MJobSystem::IsDone(Pending.Job))
        {
            continue;
        }
        if (Pending.Result->Image.IsSet())
        {
            TResult<TUniquePtr<MTexture>> Created =
                Renderer.CreateTexture(Pending.Result->Image.GetValue(), GetDisplayName(Pending.Id));
            const TSharedPtr<MTexture> Loaded = Pending.bReload ? FindTexture(Pending.Id) : TSharedPtr<MTexture>();
            if (Created.IsOk() && Pending.Use != ETextureUse::Sprite)
            {
                (Pending.Use == ETextureUse::MeshColor ? ColorMeshTextures : LinearMeshTextures)
                    .Add(Pending.Id, TSharedPtr<MTexture>(Created.StealValue()));
            }
            else if (Created.IsOk() && Loaded.IsValid())
            {
                // The loaded texture takes the new image; the old one goes with the new object
                Loaded->SwapImage(*Created.GetValue());
                FLog::Info(LogRenderAssets, "Reloaded the texture {}.", Pending.Id);
            }
            else if (Created.IsOk())
            {
                TSharedPtr<MTexture> Texture(Created.StealValue());
                Textures.Add(Pending.Id, TWeakPtr<MTexture>(Texture));
                RequestedTextures.Add(Pending.Id, Texture);
            }
            else
            {
                FLog::Error(LogRenderAssets, "A texture cannot be loaded: {}", Created.GetError().Message);
                FailedTextures.Add(Pending.Id);
            }
        }
        else
        {
            FLog::Error(LogRenderAssets, "A texture cannot be loaded: {}", Pending.Result->Error);
            FailedTextures.Add(Pending.Id);
        }
        PendingTextures.RemoveAt(Index);
    }
}

bool MRenderAssets::IsLoading() const
{
    return !PendingTextures.IsEmpty() || !PendingMeshes.IsEmpty() || Loader->IsLoading();
}

TResult<TSharedPtr<MStaticMesh>> MRenderAssets::LoadMesh(FAssetId Id)
{
    if (const TSharedPtr<MStaticMesh> Loaded = FindMesh(Id); Loaded.IsValid())
    {
        return Loaded;
    }
    const TResult<TSharedPtr<const FMeshData>> Data = Loader->LoadMeshData(Id, true);
    if (Data.IsError())
    {
        return Data.GetError();
    }
    // The image assets its materials name are decoded on the workers while this waits for those alone
    for (TArray<FAssetId> Waiting = RequestMeshTextures(*Data.GetValue()); !Waiting.IsEmpty();
        Waiting = RequestMeshTextures(*Data.GetValue()))
    {
        ENGINE_TRACE_SCOPE("Assets.WaitMeshImages");
        for (const FPendingTexture& Pending : PendingTextures)
        {
            if (Waiting.Contains(Pending.Id))
            {
                Jobs.Wait(Pending.Job);
            }
        }
        FinishTextures();
    }
    const TOptional<TArray<FImage>> Images = Loader->TakeImages(Id);
    TResult<TUniquePtr<MStaticMesh>> Loaded = Renderer.CreateMesh(
        *Data.GetValue(), Images.IsSet() ? TArrayView<const FImage>(Images.GetValue()) : TArrayView<const FImage>(),
        [this](FAssetId Image, bool bSrgb)
        { return FindMeshTexture(Image, bSrgb); }, GetDisplayName(Id));
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MStaticMesh> Mesh(Loaded.StealValue());
    Meshes.Add(Id, Mesh);
    PendingMeshes.Remove(Id);
    return Mesh;
}

void MRenderAssets::RequestMesh(FAssetId Id)
{
    if (FindMesh(Id).IsValid() || FailedMeshes.Contains(Id) || PendingMeshes.Contains(Id))
    {
        return;
    }
    Loader->RequestMeshData(Id, true);
    PendingMeshes.Add(Id);
}

TSharedPtr<MStaticMesh> MRenderAssets::FindMesh(FAssetId Id) const
{
    if (const TSharedPtr<MStaticMesh>* const Loaded = Meshes.Find(Id))
    {
        return *Loaded;
    }
    return {};
}

void MRenderAssets::FinishMeshes()
{
    for (int32 Index = PendingMeshes.Num() - 1; Index >= 0; --Index)
    {
        const FAssetId Id = PendingMeshes[Index];
        if (Loader->IsLoading(Id))
        {
            continue;
        }

        // A mesh waits for the image assets its materials name
        if (const TSharedPtr<const FMeshData> Read = Loader->FindMeshData(Id);
            Read.IsValid() && !RequestMeshTextures(*Read).IsEmpty())
        {
            continue;
        }
        PendingMeshes.RemoveAt(Index);

        // The loader logged why a read failed; a mesh that is loaded keeps drawing as it was
        const TOptional<TArray<FImage>> Images = Loader->TakeImages(Id);
        const TSharedPtr<const FMeshData> Data = Loader->FindMeshData(Id);
        if (!Images.IsSet() || !Data.IsValid())
        {
            if (!Meshes.Contains(Id))
            {
                FailedMeshes.Add(Id);
            }
            continue;
        }
        TResult<TUniquePtr<MStaticMesh>> Created = Renderer.CreateMesh(
            *Data, Images.GetValue(), [this](FAssetId Image, bool bSrgb)
            { return FindMeshTexture(Image, bSrgb); },
            GetDisplayName(Id));
        if (Created.IsOk())
        {
            MeshReloads += Meshes.Contains(Id) ? 1 : 0;
            Meshes.Add(Id, TSharedPtr<MStaticMesh>(Created.StealValue()));
        }
        else
        {
            FLog::Error(LogRenderAssets, "A mesh cannot be loaded: {}", Created.GetError().Message);
            FailedMeshes.Add(Id);
        }
    }
}

void MRenderAssets::ApplyChanges()
{
    // A changed texture reloads where it is used; a changed mesh is read again
    for (const FAssetId Id : Registry.GetChangedAssets())
    {
        const FAssetEntry* const Entry = Registry.Find(Id);
        if (Entry == nullptr)
        {
            continue;
        }
        switch (Entry->Type)
        {
        case EAssetType::Texture:
            Loader->Reload(Id);
            FailedTextures.Remove(Id);
            if (FindTexture(Id).IsValid())
            {
                StartDecode(Id, FPath::Normalize(Entry->SourcePath), ETextureUse::Sprite, true);
            }
            break;
        case EAssetType::Mesh:
            // Read again, with its images when it draws; the old mesh draws until the new one is ready
            FailedMeshes.Remove(Id);
            if (FindMesh(Id).IsValid() || PendingMeshes.Contains(Id))
            {
                Loader->Reload(Id, true);
                PendingMeshes.AddUnique(Id);
            }
            else
            {
                Loader->Reload(Id);
            }
            break;
        default: break;
        }
    }
}

FString MRenderAssets::GetDisplayName(FAssetId Id) const
{
    const FAssetEntry* const Entry = Registry.Find(Id);
    return Entry != nullptr && !Entry->SourcePath.IsEmpty() ? FPath::GetFileName(Entry->SourcePath)
                                                            : FString::Format("{}", Id);
}
