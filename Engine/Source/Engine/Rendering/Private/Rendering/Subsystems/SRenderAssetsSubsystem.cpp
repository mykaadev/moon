#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"

#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Images/Types/FImage.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Rendering/Assets/AMaterialAsset.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialCookLibrary.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialGraphsLibrary.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialShader.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialShaders.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/Objects/MRenderer.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogRenderAssets = FLogCategory("Assets");

// How long nothing loads until a scene is taken to be there with all that it shows
static constexpr float SecondsUntilQuiet = 2.0f;

// What a texture's decoding job hands back: the image, or why it failed
struct FTextureDecode final
{
    /** The decoded image, once the job succeeded */
    TOptional<FImage> Image;

    /** Why it failed, when it did */
    FString Error;
};

void SRenderAssetsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<SRenderAssetsSubsystem>(MoveTemp(Type));
}

void SRenderAssetsSubsystem::Initialize(MSession& Session)
{
    Renderer = &Session.GetSubsystem<MRenderer>();
    Jobs = &Session.GetSubsystem<MJobSystem>();
    Registry = &Session.GetSubsystem<MAssetRegistry>();
    Loader = &Session.GetSubsystem<MAssetLoader>();
    Shaders = Renderer->CreateMaterialShaders(*Jobs, LCookedFileLibrary::GetDirectory(Registry->GetContentDirectory()));
}

SRenderAssetsSubsystem::SRenderAssetsSubsystem() = default;

SRenderAssetsSubsystem::~SRenderAssetsSubsystem()
{
    // A decode still running writes into its own shared result, so it may finish after the manager
    for (const FPendingTexture& Pending : PendingTextures)
    {
        Jobs->Wait(Pending.Job);
    }
}

void SRenderAssetsSubsystem::ReleaseUnused()
{
    QuietSeconds = 0.0f;
    for (const auto& [Id, Loaded] : Materials)
    {
        Unasked.Add(Id);
    }
    for (const auto& [Id, Mesh] : Meshes)
    {
        Unasked.Add(Id);
    }
    for (const auto& [Key, Texture] : KeptTextures)
    {
        Unasked.Add(Key.Id);
    }
}

void SRenderAssetsSubsystem::FreeUnused(float DeltaTime)
{
    if (Unasked.IsEmpty())
    {
        return;
    }
    QuietSeconds = IsLoading() ? 0.0f : QuietSeconds + DeltaTime;
    if (QuietSeconds < SecondsUntilQuiet)
    {
        return;
    }

    // Materials and meshes go first, as they hold the textures that they show
    for (const FAssetId Id : Unasked)
    {
        const FLoadedMaterial* const Loaded = Materials.Find(Id);
        if (Loaded != nullptr && Loaded->bHasFile && !Loaded->bTried && Loaded->Material.GetOwnerCount() <= 1)
        {
            Materials.Remove(Id);
        }
        const TSharedPtr<AStaticMeshAsset>* const Mesh = Meshes.Find(Id);
        if (Mesh != nullptr && Mesh->GetOwnerCount() <= 1)
        {
            Meshes.Remove(Id);
        }
    }
    for (const FAssetId Id : Unasked)
    {
        for (const ETextureUse Use : AllUses)
        {
            const TSharedPtr<ATextureAsset>* const Texture = KeptTextures.Find(FTextureKey(Id, Use));
            if (Texture != nullptr && Texture->GetOwnerCount() <= 1)
            {
                KeptTextures.Remove(FTextureKey(Id, Use));
            }
        }
    }
    Unasked.Clear();

    TSet<FAssetId> UsedGraphs;
    for (const auto& [Id, Loaded] : Materials)
    {
        UsedGraphs.Add(Loaded.Values.Graph);
    }
    for (const FAssetId Id : Graphs.GetKeys())
    {
        if (!UsedGraphs.Contains(Id) && !Graphs.FindChecked(Id).bTried)
        {
            Graphs.Remove(Id);
        }
    }
}

TResult<TSharedPtr<ATextureAsset>> SRenderAssetsSubsystem::LoadTexture(FAssetId Id)
{
    if (const TSharedPtr<ATextureAsset> Loaded = FindTexture(Id))
    {
        return Loaded;
    }
    for (const FPendingTexture& Pending : PendingTextures)
    {
        if (Pending.Id == Id && Pending.Use == ETextureUse::Sprite)
        {
            // The synchronous caller joins the same decode as the asynchronous request.
            const FJobHandle Job = Pending.Job;
            const TSharedPtr<FTextureDecode> Result = Pending.Result;
            Jobs->WaitOwn(Job);
            FinishTextures(true);
            if (const TSharedPtr<ATextureAsset> Loaded = FindTexture(Id))
            {
                return Loaded;
            }
            if (!Result->Error.IsEmpty())
            {
                return MakeError("{}", Result->Error);
            }
            return MakeError("The texture {} could not be created; see the log.", Id);
        }
    }
    if (TakeCodeImage(Id, ETextureUse::Sprite))
    {
        if (const TSharedPtr<ATextureAsset> Made = FindTexture(Id))
        {
            return Made;
        }
        return MakeError("The texture {} could not be created; see the log.", Id);
    }

    const TResult<FString> SourcePath = Registry->FindFile(Id, FAssetsAssetTypes::Texture);
    ENGINE_RETURN_IF_ERROR(SourcePath);

    TResult<FImage> Image = LImageFileLibrary::Load(SourcePath.GetValue());
    ENGINE_RETURN_IF_ERROR(Image);
    ReadSettings(SourcePath.GetValue(), Image.GetValue());
    TResult<TUniquePtr<ATextureAsset>> Loaded = Renderer->CreateTexture(Image.GetValue(), GetDebugName(Id));
    ENGINE_RETURN_IF_ERROR(Loaded);
    TSharedPtr<ATextureAsset> Texture(Loaded.StealValue());
    Textures.Add(Id, TWeakPtr<ATextureAsset>(Texture));
    return Texture;
}

void SRenderAssetsSubsystem::ReadSettings(const FString& File, FImage& OutImage)
{
    const FAssetMeta Meta = LAssetFileLibrary::LoadMetaOf(File);
    OutImage.bSharpPixels = Meta.TextureImport.bSharpPixels;
    OutImage.NormalMap = Meta.Sprites.NormalMap;
}

bool SRenderAssetsSubsystem::RequestTexture(FAssetId Id)
{
    if (FindTexture(Id).IsValid() || FailedTextures.Contains(Id))
    {
        return false;
    }
    if (PendingTextures.ContainsByPredicate([Id](const FPendingTexture& Pending)
    {
        return Pending.Id == Id && Pending.Use == ETextureUse::Sprite;
    }))
    {
        return true;
    }
    if (TakeCodeImage(Id, ETextureUse::Sprite))
    {
        return false;
    }
    const TResult<FString> SourcePath = Registry->FindFile(Id, FAssetsAssetTypes::Texture);
    if (SourcePath.IsError())
    {
        LLogLibrary::Error(LogRenderAssets, "A texture cannot be loaded: {}", SourcePath.GetError().Message);
        FailedTextures.Add(Id);
        return false;
    }

    StartDecode(Id, SourcePath.GetValue(), ETextureUse::Sprite, false);
    return true;
}

void SRenderAssetsSubsystem::StartDecode(FAssetId Id, FStringView Path, ETextureUse Use, bool bReload)
{
    // The worker only reads the file and decodes it; the texture is made on the main thread
    TSharedPtr<FTextureDecode> Result = MakeShared<FTextureDecode>();
    const FString File(Path);
    FPendingTexture Pending;
    Pending.Id = Id;
    Pending.Result = Result;
    Pending.bReload = bReload;
    Pending.Use = Use;
    Pending.Job = Jobs->Start(1, 1,
        [Result, File, Use](int32, int32, int32)
    {
        TResult<FImage> Image = LImageFileLibrary::Load(File);
        if (Image.IsError())
        {
            Result->Error = Image.GetError().Message;
            return;
        }
        ReadSettings(File, Image.GetValue());
        if (Use != ETextureUse::Sprite)
        {
            Image->bSrgb = Use != ETextureUse::MeshLinear;
            const float Cutoff = Use == ETextureUse::MeshCutOut ? 0.5f : 0.0f;
            if (const TResult<void> Made = LImagesLibrary::MakeMips(Image.GetValue(), Cutoff); Made.IsError())
            {
                Result->Error = Made.GetError().Message;
                return;
            }
        }
        Result->Image = Image.StealValue();
    });
    PendingTextures.Add(MoveTemp(Pending));
}

void SRenderAssetsSubsystem::RequestImage(FAssetId Id, EMaterialImage Read, TArray<FAssetId>& Waiting)
{
    if (!Id.IsValid() || FindMeshTexture(Id, Read).IsValid() || FailedTextures.Contains(Id))
    {
        return;
    }
    const ETextureUse Use = GetUse(Read);
    if (TakeCodeImage(Id, Use))
    {
        return;
    }
    Waiting.AddUnique(Id);
    for (const FPendingTexture& Pending : PendingTextures)
    {
        if (Pending.Id == Id && Pending.Use == Use)
        {
            return;
        }
    }
    const TResult<FString> SourcePath = Registry->FindFile(Id, FAssetsAssetTypes::Texture);
    if (SourcePath.IsError())
    {
        LLogLibrary::Error(LogRenderAssets, "A material's image cannot be loaded: {}", SourcePath.GetError().Message);
        FailedTextures.Add(Id);
        return;
    }
    StartDecode(Id, SourcePath.GetValue(), Use, false);
}

TArray<FAssetId> SRenderAssetsSubsystem::RequestImages(TArrayView<const FMeshMaterial> Surfaces)
{
    TArray<FAssetId> Waiting;
    const auto Request = [this, &Waiting](FAssetId Id, EMaterialImage Read)
    {
        RequestImage(Id, Read, Waiting);
    };
    for (const FMeshMaterial& Material : Surfaces)
    {
        Request(Material.ColorMap, Material.AlphaCutoff > 0.0f ? EMaterialImage::CutOut : EMaterialImage::Color);
        Request(Material.NormalMap, EMaterialImage::Numbers);
        Request(Material.OrmMap, EMaterialImage::Numbers);
        Request(Material.LayerWeights, EMaterialImage::Numbers);
        for (const FAssetId Weights : Material.MoreLayerWeights)
        {
            Request(Weights, EMaterialImage::Numbers);
        }
        for (const FAssetId Paint : Material.LayerPaint)
        {
            Request(Paint, EMaterialImage::Numbers);
        }
        for (const FMaterialLayer& Layer : Material.Layers)
        {
            Request(Layer.BaseColor, EMaterialImage::Color);
            Request(Layer.Normal, EMaterialImage::Numbers);
            Request(Layer.Orm, EMaterialImage::Numbers);
        }
    }
    return Waiting;
}

SRenderAssetsSubsystem::ETextureUse SRenderAssetsSubsystem::GetUse(EMaterialImage Read)
{
    switch (Read)
    {
    case EMaterialImage::Color:
        return ETextureUse::MeshColor;
    case EMaterialImage::CutOut:
        return ETextureUse::MeshCutOut;
    case EMaterialImage::Numbers:
        return ETextureUse::MeshLinear;
    }
    return ETextureUse::MeshColor;
}

TSharedPtr<ATextureAsset> SRenderAssetsSubsystem::FindMeshTexture(FAssetId Id, EMaterialImage Read) const
{
    Unasked.Remove(Id);
    const TSharedPtr<ATextureAsset>* const Found = KeptTextures.Find(FTextureKey(Id, GetUse(Read)));
    return Found != nullptr ? *Found : TSharedPtr<ATextureAsset>();
}

TSharedPtr<ATextureAsset> SRenderAssetsSubsystem::TakeSceneTexture(FAssetId Id)
{
    if (const TSharedPtr<ATextureAsset> Found = FindMeshTexture(Id, EMaterialImage::Color))
    {
        return Found;
    }
    FMeshMaterial Surface;
    Surface.ColorMap = Id;
    (void)RequestImages(TArrayView<const FMeshMaterial>(&Surface, 1));
    return FindMeshTexture(Id, EMaterialImage::Color);
}

TSharedPtr<ATextureAsset> SRenderAssetsSubsystem::FindTexture(FAssetId Id) const
{
    Unasked.Remove(Id);
    if (const TSharedPtr<ATextureAsset>* const Requested = KeptTextures.Find(FTextureKey(Id, ETextureUse::Sprite)))
    {
        return *Requested;
    }
    if (const TWeakPtr<ATextureAsset>* const Cached = Textures.Find(Id))
    {
        return Cached->Pin();
    }
    return {};
}

void SRenderAssetsSubsystem::OnFrame(float DeltaTime)
{
    if (!Registry->GetChangedAssets().IsEmpty())
    {
        ApplyChanges();
    }

    // What was made in code and went away frees its memory once the frames in flight are done with it
    for (const FAssetId Id : Loader->TakeRemoved())
    {
        Meshes.Remove(Id);
        PendingMeshes.Remove(Id);
        FailedMeshes.Remove(Id);
        Textures.Remove(Id);
        for (const ETextureUse Use : AllUses)
        {
            KeptTextures.Remove(FTextureKey(Id, Use));
        }
        FailedTextures.Remove(Id);
    }
    ShowImageChanges();
    Shaders->Update();
    FinishTextures(false);
    Loader->Update();
    FinishMeshes();
    FreeUnused(DeltaTime);
}

bool SRenderAssetsSubsystem::TakeCodeImage(FAssetId Id, ETextureUse Use)
{
    const FImage* const Image = Loader->FindImage(Id);
    if (Image == nullptr)
    {
        return false;
    }

    // The field that names it says what its values are, as for the image of a file
    TResult<TUniquePtr<ATextureAsset>> Created = Renderer->CreateChangingTexture(
        *Image, Use == ETextureUse::MeshColor || Use == ETextureUse::MeshCutOut, Use != ETextureUse::Sprite, FString::Format("{} made in code", Id));
    if (Created.IsError())
    {
        LLogLibrary::Error(LogRenderAssets, "An image made in code cannot be shown: {}", Created.GetError().Message);
        FailedTextures.Add(Id);
        return true;
    }
    KeptTextures.Add(FTextureKey(Id, Use), TSharedPtr<ATextureAsset>(Created.StealValue()));
    return true;
}

void SRenderAssetsSubsystem::ShowImageChanges()
{
    for (const FImageChange& Change : Loader->TakeImageChanges())
    {
        const FAssetId Id = Change.Id;
        if (!Change.bNew)
        {
            // The same textures take the new pixels, so nothing that shows them is made again
            for (const ETextureUse Use : AllUses)
            {
                const TSharedPtr<ATextureAsset>* const Kept = KeptTextures.Find(FTextureKey(Id, Use));
                const TResult<void> Changed = Kept != nullptr
                    ? Renderer->ChangeTexture(**Kept, *Loader->FindImage(Id), Change.Areas) : TResult<void>();
                if (Changed.IsError())
                {
                    LLogLibrary::Error(LogRenderAssets, "An image made in code cannot be changed: {}", Changed.GetError().Message);
                }
            }
            continue;
        }

        // Holders of the texture show the new image; materials and meshes that name it are made again
        FailedTextures.Remove(Id);
        if (const TSharedPtr<ATextureAsset> Shown = FindTexture(Id))
        {
            KeptTextures.Remove(FTextureKey(Id, ETextureUse::Sprite));
            (void)TakeCodeImage(Id, ETextureUse::Sprite);
            if (const TSharedPtr<ATextureAsset>* const Made = KeptTextures.Find(FTextureKey(Id, ETextureUse::Sprite)))
            {
                Shown->SwapImage(**Made);
            }
            KeptTextures.Add(FTextureKey(Id, ETextureUse::Sprite), Shown);
        }
        ReloadMaterialImage(Id);
    }
}

void SRenderAssetsSubsystem::FinishTextures(bool bAll)
{
    for (int32 Index = 0; Index < PendingTextures.Num() && (bAll || Renderer->HasUploadRoom());)
    {
        const FPendingTexture& Pending = PendingTextures[Index];
        if (!MJobSystem::IsDone(Pending.Job))
        {
            ++Index;
            continue;
        }
        TResult<TUniquePtr<ATextureAsset>> Created = Pending.Result->Image.IsSet()
            ? Renderer->CreateTexture(Pending.Result->Image.GetValue(), GetDebugName(Pending.Id))
            : TResult<TUniquePtr<ATextureAsset>>(MakeError("{}", Pending.Result->Error));
        if (Created.IsError())
        {
            LLogLibrary::Error(LogRenderAssets, "A texture cannot be loaded: {}", Created.GetError().Message);
            FailedTextures.Add(Pending.Id);
        }
        else
        {
            KeepTexture(Pending, Created.StealValue());
        }
        PendingTextures.RemoveAt(Index);
    }

    // The materials that waited for an image or a shader show it now
    for (auto& [Id, Loaded] : Materials)
    {
        Reloads += Loaded.bWaiting && PlaceMaterial(Loaded) ? 1 : 0;
    }
}

void SRenderAssetsSubsystem::KeepTexture(const FPendingTexture& Pending, TUniquePtr<ATextureAsset> Texture)
{
    if (Pending.Use != ETextureUse::Sprite)
    {
        KeptTextures.Add(FTextureKey(Pending.Id, Pending.Use), TSharedPtr<ATextureAsset>(MoveTemp(Texture)));
        return;
    }
    if (const TSharedPtr<ATextureAsset> Loaded = Pending.bReload ? FindTexture(Pending.Id) : TSharedPtr<ATextureAsset>())
    {
        // The loaded texture takes the new image; the old one goes with the new object
        Loaded->SwapImage(*Texture);
        LLogLibrary::Info(LogRenderAssets, "Reloaded the texture {}.", Pending.Id);
        return;
    }
    TSharedPtr<ATextureAsset> Shared(MoveTemp(Texture));
    Textures.Add(Pending.Id, TWeakPtr<ATextureAsset>(Shared));
    KeptTextures.Add(FTextureKey(Pending.Id, ETextureUse::Sprite), Shared);
}

bool SRenderAssetsSubsystem::IsLoading() const
{
    return !PendingTextures.IsEmpty() || !PendingMeshes.IsEmpty() || Loader->IsLoading() || Shaders->IsBusy();
}

void SRenderAssetsSubsystem::RequestMesh(FAssetId Id)
{
    if (FindMesh(Id).IsValid() || FailedMeshes.Contains(Id) || PendingMeshes.Contains(Id))
    {
        return;
    }
    Loader->RequestMeshData(Id, true);

    // Data that is there already, such as a mesh made in code, need not wait for the next frame
    if (!FinishMesh(Id))
    {
        PendingMeshes.Add(Id);
    }
}

TSharedPtr<AStaticMeshAsset> SRenderAssetsSubsystem::FindMesh(FAssetId Id) const
{
    Unasked.Remove(Id);
    if (const TSharedPtr<AStaticMeshAsset>* const Loaded = Meshes.Find(Id))
    {
        return *Loaded;
    }
    return {};
}

void SRenderAssetsSubsystem::FinishMeshes()
{
    for (int32 Index = 0; Index < PendingMeshes.Num() && Renderer->HasUploadRoom();)
    {
        if (FinishMesh(PendingMeshes[Index]))
        {
            PendingMeshes.RemoveAt(Index);
            continue;
        }
        ++Index;
    }
}

bool SRenderAssetsSubsystem::FinishMesh(FAssetId Id)
{
    if (Loader->IsLoading(Id))
    {
        return false;
    }

    // A mesh waits for the image assets its materials name
    const TSharedPtr<const FMeshData> Data = Loader->FindMeshData(Id);
    if (Data.IsValid() && !RequestImages(Data->Materials).IsEmpty())
    {
        return false;
    }

    // The loader logged why a read failed; a mesh that is loaded keeps drawing as it was
    const TOptional<TArray<FImage>> Images = Loader->TakeImages(Id);
    if (!Images.IsSet() || !Data.IsValid())
    {
        if (!Meshes.Contains(Id))
        {
            FailedMeshes.Add(Id);
        }
        return true;
    }
    TResult<TUniquePtr<AStaticMeshAsset>> Created = MakeMesh(Id, *Data, Images.GetValue());
    if (Created.IsOk())
    {
        Reloads += Meshes.Contains(Id) ? 1 : 0;
        Meshes.Add(Id, TSharedPtr<AStaticMeshAsset>(Created.StealValue()));
    }
    else
    {
        LLogLibrary::Error(LogRenderAssets, "A mesh cannot be loaded: {}", Created.GetError().Message);
        FailedMeshes.Add(Id);
    }
    return true;
}

TResult<TUniquePtr<AStaticMeshAsset>> SRenderAssetsSubsystem::MakeMesh(
    FAssetId Id, const FMeshData& Data, TArrayView<const FImage> Images) const
{
    return Renderer->CreateMesh(
        Data, Images, [this](FAssetId Image, EMaterialImage Read)
    {
        return FindMeshTexture(Image, Read);
    }, GetDebugName(Id), Loader->GetShape(Id));
}

TSharedPtr<AMaterialAsset> SRenderAssetsSubsystem::FindMaterial(FAssetId Id)
{
    Unasked.Remove(Id);
    if (const FLoadedMaterial* const Known = Materials.Find(Id))
    {
        return Known->Material;
    }
    FLoadedMaterial& Loaded = Materials.Add(Id, FLoadedMaterial());
    (void)SetMaterial(Loaded, LMaterialsLibrary::Load(*Registry, Id));
    return Loaded.Material;
}

const FMaterial* SRenderAssetsSubsystem::FindMaterialValues(FAssetId Id)
{
    return FindMaterial(Id).IsValid() ? &Materials.FindChecked(Id).Values : nullptr;
}

void SRenderAssetsSubsystem::ShowMaterial(FAssetId Id, const FMaterial& Values)
{
    FLoadedMaterial& Loaded = Materials.FindOrAdd(Id);
    Loaded.bHasFile = Registry->FindAsset(Id) != nullptr;
    Loaded.bTried = true;
    Reloads += SetMaterial(Loaded, Values) ? 1 : 0;
}

void SRenderAssetsSubsystem::ShowGraph(FAssetId Id, const FMaterialGraph& Graph)
{
    ShowGraphCode(Id, MMaterialWriter::Write(Graph));
}

void SRenderAssetsSubsystem::ShowGraphCode(FAssetId Id, FMaterialCode Code)
{
    // One that is not whole, such as while its links are made, keeps the last look
    if (!Code.Problems.IsEmpty())
    {
        return;
    }
    FLoadedGraph& Loaded = Graphs.FindOrAdd(Id);
    if (Code.Text == Loaded.Code.Text && Code.Numbers == Loaded.Code.Numbers && Code.Slots == Loaded.Code.Slots)
    {
        return;
    }
    Loaded.Code = MoveTemp(Code);
    Loaded.bTried = true;
    Loaded.Shader = Shaders->Request(Loaded.Code);
    PlaceGraph(Id);
}

bool SRenderAssetsSubsystem::SetMaterial(FLoadedMaterial& Loaded, const TResult<FMaterial>& Read)
{
    if (Read.IsError())
    {
        return FailMaterial(Loaded, Read.GetError().Message);
    }
    if (Loaded.Material.IsValid() && Read.GetValue() == Loaded.Values)
    {
        return false;
    }
    Loaded.Values = Read.GetValue();
    return PlaceMaterial(Loaded);
}

bool SRenderAssetsSubsystem::PlaceMaterial(FLoadedMaterial& Loaded)
{
    // It keeps its look until the new images and the shader of its graph are there; a new one draws without them until then
    const FMeshMaterial Surface = LMaterialsLibrary::MakeMeshMaterial(Loaded.Values);
    TArray<FAssetId> Images = RequestImages(TArrayView<const FMeshMaterial>(&Surface, 1));
    FMaterialGraphUse Use;
    bool bMaking = false;
    if (Loaded.Values.Graph.IsValid() && LMaterialsLibrary::GetRules(Loaded.Values.Kind).bGraphs)
    {
        const FLoadedGraph& Graph = TakeGraph(Loaded.Values.Graph);
        for (const FMaterialSlot& Slot : Graph.Code.Slots)
        {
            if (Slot.Value.Kind == EMaterialValueKind::Image)
            {
                RequestImage(LMaterialGraphsLibrary::GetImage(Slot, Loaded.Values.Values), Slot.Read, Images);
            }
        }
        if (Graph.Shader.IsValid() && Graph.Shader->IsReady())
        {
            Use.Shader = Graph.Shader;
            Use.Code = &Graph.Code;
            Use.Values = Loaded.Values.Values;
        }
        bMaking = Graph.Shader.IsValid() && !Graph.Shader->IsReady() && Graph.Shader->GetError().IsEmpty();
    }
    Loaded.bWaiting = bMaking || !Images.IsEmpty();
    if (Loaded.bWaiting && Loaded.Material.IsValid())
    {
        return false;
    }
    TResult<TUniquePtr<AMaterialAsset>> Created = Renderer->CreateMaterial(Surface, Use, [this](FAssetId Image, EMaterialImage Read)
    {
        return FindMeshTexture(Image, Read);
    });
    if (Created.IsError())
    {
        return FailMaterial(Loaded, Created.GetError().Message);
    }

    // The frames being drawn may still read the old one, so it keeps its place until they are done
    Loaded.Material = TSharedPtr<AMaterialAsset>(Created.StealValue());
    Loaded.Error.Clear();
    return true;
}

FString SRenderAssetsSubsystem::GetGraphError(FAssetId Id) const
{
    const FLoadedGraph* const Known = Graphs.Find(Id);
    return Known != nullptr && Known->Shader.IsValid() ? Known->Shader->GetError() : FString();
}

const SRenderAssetsSubsystem::FLoadedGraph& SRenderAssetsSubsystem::TakeGraph(FAssetId Id)
{
    if (const FLoadedGraph* const Known = Graphs.Find(Id))
    {
        return *Known;
    }
    FLoadedGraph& Loaded = Graphs.Add(Id, FLoadedGraph());
    TResult<FMaterialCode> Read = LMaterialCookLibrary::ReadGraph(*Registry, Id);
    if (Read.IsError())
    {
        LLogLibrary::Error(LogRenderAssets, "A material graph cannot be drawn: {}", Read.GetError().Message);
        return Loaded;
    }
    Loaded.Code = Read.StealValue();
    Loaded.Shader = Shaders->Request(Loaded.Code);
    return Loaded;
}

void SRenderAssetsSubsystem::ReloadGraph(FAssetId Id)
{
    if (Graphs.Remove(Id))
    {
        PlaceGraph(Id);
    }
}

void SRenderAssetsSubsystem::PlaceGraph(FAssetId Id)
{
    for (auto& [Material, Loaded] : Materials)
    {
        if (Loaded.Error.IsEmpty() && Loaded.Values.Graph == Id)
        {
            Reloads += PlaceMaterial(Loaded) ? 1 : 0;
        }
    }
}

bool SRenderAssetsSubsystem::ShowsInGraph(const FMaterial& Values, FAssetId Id) const
{
    const FLoadedGraph* const Graph = Graphs.Find(Values.Graph);
    return Graph != nullptr && Graph->Code.Slots.ContainsByPredicate([&Values, Id](const FMaterialSlot& Slot)
    {
        return Slot.Value.Kind == EMaterialValueKind::Image && LMaterialGraphsLibrary::GetImage(Slot, Values.Values) == Id;
    });
}

bool SRenderAssetsSubsystem::FailMaterial(FLoadedMaterial& Loaded, FStringView Error)
{
    // The meshes draw their own materials from now on
    if (Error != Loaded.Error)
    {
        LLogLibrary::Error(LogRenderAssets, "A material cannot be loaded: {}", Error);
    }
    const bool bHadMaterial = Loaded.Material.IsValid();
    FLoadedMaterial Failed;
    Failed.Error = FString(Error);
    Loaded = MoveTemp(Failed);
    return bHadMaterial;
}

void SRenderAssetsSubsystem::ReloadMaterialImage(FAssetId Id)
{
    for (const ETextureUse Use : MeshUses)
    {
        PendingTextures.RemoveAll([Id, Use](const FPendingTexture& Pending) { return Pending.Id == Id && Pending.Use == Use; });
        KeptTextures.Remove(FTextureKey(Id, Use));
    }
    for (auto& [Material, Loaded] : Materials)
    {
        const FMaterial& Values = Loaded.Values;
        if (Loaded.Error.IsEmpty() && (Values.ColorMap == Id || Values.NormalMap == Id || Values.OrmMap == Id || ShowsInGraph(Values, Id)))
        {
            Reloads += PlaceMaterial(Loaded) ? 1 : 0;
        }
    }

    // Only meshes made in code, such as a terrain's, name image assets
    TArray<FAssetId> Shown;
    for (const auto& [Mesh, Loaded] : Meshes)
    {
        const TSharedPtr<const FMeshData> Data = Loader->FindMeshData(Mesh);
        if (Data.IsValid() && Data->Materials.ContainsByPredicate([Id](const FMeshMaterial& Material)
        {
            return Material.ColorMap == Id || Material.NormalMap == Id || Material.OrmMap == Id
                || Material.LayerWeights == Id || Material.MoreLayerWeights.Contains(Id)
                || Material.LayerPaint.Contains(Id) || Material.Layers.ContainsByPredicate([Id](const FMaterialLayer& Layer)
            {
                return Layer.BaseColor == Id || Layer.Normal == Id || Layer.Orm == Id;
            });
        }))
        {
            Shown.Add(Mesh);
        }
    }
    for (const FAssetId Mesh : Shown)
    {
        ReloadMesh(Mesh);
    }
}

void SRenderAssetsSubsystem::ReloadMaterials()
{
    for (auto& [Id, Loaded] : Materials)
    {
        if (Loaded.bHasFile)
        {
            Loaded.bTried = false;
            Reloads += SetMaterial(Loaded, LMaterialsLibrary::Load(*Registry, Id)) ? 1 : 0;
        }
    }
}

void SRenderAssetsSubsystem::ApplyChanges()
{
    const bool bMaterials = Registry->GetChangedAssets().ContainsByPredicate([this](FAssetId Id)
    {
        const FAssetEntry* const Entry = Registry->FindAsset(Id);
        return Materials.Contains(Id) || (Entry != nullptr && Entry->Type == FAssetsAssetTypes::Material);
    });
    if (bMaterials)
    {
        ReloadMaterials();
    }
    for (const FAssetId Id : Registry->GetChangedAssets())
    {
        ReloadGraph(Id);
    }

    // A changed texture reloads where it is used; a changed mesh is read again
    for (const FAssetId Id : Registry->GetChangedAssets())
    {
        // An image made in code stands in for the file with its id
        if (Loader->FindImage(Id) != nullptr)
        {
            continue;
        }
        const FAssetEntry* const Entry = Registry->FindAsset(Id);
        if (Entry == nullptr || Entry->Type != FAssetsAssetTypes::Texture)
        {
            // Finish workers of a removed or retyped asset before dropping their results
            for (const FPendingTexture& Pending : PendingTextures)
            {
                if (Pending.Id == Id)
                {
                    Jobs->WaitOwn(Pending.Job);
                }
            }
            PendingTextures.RemoveAll([Id](const FPendingTexture& Pending) { return Pending.Id == Id; });
            Textures.Remove(Id);
            for (const ETextureUse Use : AllUses)
            {
                KeptTextures.Remove(FTextureKey(Id, Use));
            }
            FailedTextures.Remove(Id);
        }
        if (Entry == nullptr || Entry->Type != FAssetsAssetTypes::Mesh)
        {
            if (Meshes.Remove(Id))
            {
                ++Reloads;
            }
            PendingMeshes.Remove(Id);
            FailedMeshes.Remove(Id);
        }
        if (Entry == nullptr || (Entry->Type != FAssetsAssetTypes::Texture && Entry->Type != FAssetsAssetTypes::Mesh))
        {
            Loader->Reload(Id);
            continue;
        }
        if (Entry->Type == FAssetsAssetTypes::Texture)
        {
            Loader->Reload(Id);
            FailedTextures.Remove(Id);
            const bool bLoaded = FindTexture(Id).IsValid();
            const bool bPending = PendingTextures.ContainsByPredicate([Id](const FPendingTexture& Pending)
            {
                return Pending.Id == Id && Pending.Use == ETextureUse::Sprite;
            });
            // A worker keeps its own result, so discard an older decode without waiting for it.
            PendingTextures.RemoveAll([Id](const FPendingTexture& Pending)
            {
                return Pending.Id == Id && Pending.Use == ETextureUse::Sprite;
            });
            if (bLoaded || bPending)
            {
                StartDecode(Id, LPathLibrary::Normalize(Entry->File), ETextureUse::Sprite, bLoaded);
            }
            ReloadMaterialImage(Id);
        }
        else if (Entry->Type == FAssetsAssetTypes::Mesh)
        {
            ReloadMesh(Id);
        }
    }
}

void SRenderAssetsSubsystem::ReloadMesh(FAssetId Id)
{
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
}

FString SRenderAssetsSubsystem::GetDebugName(FAssetId Id) const
{
    const FAssetEntry* const Entry = Registry->FindAsset(Id);
    return Entry != nullptr && !Entry->File.IsEmpty() ? LPathLibrary::GetFileName(Entry->File)
                                                            : FString::Format("{}", Id);
}
