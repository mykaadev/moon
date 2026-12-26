#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Types/FileSystemTypes.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/Views/Libraries/LEditorViewsLibrary.h"
#include "EditorFramework/Views/Objects/MEditorViewCamera.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Objects/MWorldRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FRenderFrame.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FScenePlane.h"
#include "World/Types/FWorldAssetTypes.h"

/** How many bars the waveform of a sound has */
static constexpr int32 WaveformBars = 40;

MAssetThumbnailsTool::MAssetThumbnailsTool(MEditor& InEditor)
    : MEditorTool(InEditor)
    , Editor(InEditor)
{
}

MAssetThumbnailsTool::~MAssetThumbnailsTool()
{
    Drawn.Clear();
    WorldRenderer.Reset();
}

const ATextureAsset* MAssetThumbnailsTool::FindDrawn(FAssetId Id, bool bPrefab, FColor Background)
{
    if (FDrawnAsset* const Found = Drawn.Find(Id))
    {
        // A new style changes the tile's color, so the picture is drawn again on it
        if (Found->Background != Background && !Found->bFailed)
        {
            Found->Background = Background;
            Found->DrawnFrames = 0;
            Queue.AddUnique(Id);
        }
        return !Found->bFailed && Found->bShown ? Found->Picture.Get() : nullptr;
    }
    FDrawnAsset Asset;
    Asset.bPrefab = bPrefab;
    Asset.Background = Background;
    Drawn.Add(Id, MoveTemp(Asset));
    Queue.Add(Id);
    return nullptr;
}

void MAssetThumbnailsTool::Render(MRenderer& Renderer)
{
    ForgetDrawn();

    // One picture each frame: the oldest waiting whose meshes are loaded
    for (int32 Index = 0; Index < Queue.Num(); ++Index)
    {
        const FAssetId Id = Queue[Index];
        FDrawnAsset* const Asset = Drawn.Find(Id);
        MWorld* const World = Asset != nullptr ? FindWorld(Id, *Asset) : nullptr;
        if (World == nullptr || !LViewportSceneLibrary::HasMeshes(*World))
        {
            if (Asset != nullptr)
            {
                Asset->bFailed = true;
            }
            Queue.RemoveAt(Index--);
            continue;
        }
        if (!AreMeshesLoaded(*World))
        {
            if (++Asset->WaitedFrames > FramesToWait)
            {
                Asset->bFailed = true;
                Asset->Preview.Reset();
                Queue.RemoveAt(Index--);
            }
            continue;
        }
        Draw(Renderer, *Asset, *World);
        if (Asset->bFailed || ++Asset->DrawnFrames >= FramesToDraw)
        {
            Asset->bShown = !Asset->bFailed;
            Asset->Preview.Reset();
            Queue.RemoveAt(Index);
        }
        return;
    }
}

MWorld* MAssetThumbnailsTool::FindWorld(FAssetId Id, FDrawnAsset& Asset)
{
    if (Asset.bPrefab)
    {
        MWorld* const World = Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>().GetWorld(Id);
        if (World != nullptr)
        {
            World->RefreshTransforms();
        }
        return World;
    }
    if (!Asset.Preview.IsValid())
    {
        Asset.Preview = LAssetViewerLibrary::MakePreview(Id, "Thumbnail");
    }
    return Asset.Preview.Get();
}

bool MAssetThumbnailsTool::AreMeshesLoaded(MWorld& World) const
{
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    bool bLoaded = true;
    const auto CheckMesh = [&Assets, &bLoaded](FEntity, const CStaticMeshComponent& Mesh)
    {
        if (Mesh.Mesh.IsValid() && !Assets.FindMesh(Mesh.Mesh).IsValid())
        {
            Assets.RequestMesh(Mesh.Mesh);
            bLoaded = false;
        }
    };
    World.Each<CStaticMeshComponent>(CheckMesh);
    return bLoaded;
}

void MAssetThumbnailsTool::Draw(MRenderer& Renderer, FDrawnAsset& Asset, MWorld& World)
{
    const FVector2 Size = FVector2(PictureSize, PictureSize);
    FVector Min;
    FVector Max;
    if (!LViewportSceneLibrary::GetMeshBounds(Editor, World, Min, Max) || !Renderer.FitRenderTarget(Asset.Picture, Size))
    {
        Asset.bFailed = true;
        return;
    }
    if (!WorldRenderer.IsValid())
    {
        MApplication& Application = Editor.GetApplication();
        WorldRenderer = MakeUnique<MWorldRenderer>(
            Application.GetSubsystem<SRenderAssetsSubsystem>(), Application.GetSubsystem<MAssetLoader>(), Renderer);
    }

    // A little to the side and above, so the asset fills the picture but for a margin
    const FVector Center = (Min + Max) * 0.5f;
    const FVector Half = (Max - Min) * (0.5f * FramedShare);
    MEditorViewCamera View;
    FEditorViewPose Pose;
    Pose.View = EEditorView::Perspective;
    Pose.Yaw = -40.0f;
    Pose.Pitch = 25.0f;
    View.MoveTo(Pose);
    View.Frame(Center - Half, Center + Half, Size, false);

    // The editor's sky and a sun above the camera's left shoulder, so the first frame looks final
    const FQuat Look = View.GetPose().GetRotation();
    const FVector TowardSun = Look.RotateVector(FVector::Forward()) * -0.45f + Look.RotateVector(FVector::Right()) * -0.6f
        + FVector::Up() * 0.95f;
    const FRenderViewDesc& Mode = MRenderViewRegistry::Lit;
    FRenderFrame Frame = LEditorViewsLibrary::MakeFrame(World, View, Size, Mode);
    Frame.Scene.Exposure.bAutomatic = false;
    const bool bSky = Frame.Scene.Sky.IsSet();
    if (bSky)
    {
        LEditorViewsLibrary::SetDefaultLight(Frame.Scene);
    }
    bool bOwnSun = false;
    World.Each<CDirectionalLightComponent>([&bOwnSun](FEntity, const CDirectionalLightComponent&) { bOwnSun = true; });
    if (!bOwnSun || bSky)
    {
        Frame.Scene.SunDirection = (-TowardSun).GetSafeNormal();
    }
    Renderer.SetRenderTarget(Asset.Picture.Get());
    Renderer.Clear(LRenderViewsLibrary::GetBackground(Mode.Output, Asset.Background));
    Renderer.SetCamera(FCameraView());
    WorldRenderer->DrawMeshes(World, Frame);
    Renderer.SetRenderTarget(nullptr);
}

void MAssetThumbnailsTool::ForgetDrawn()
{
    const uint32 Reloads = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().GetReloads();
    const uint64 Forgets = Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>().GetForgetCount();
    if (Reloads == AssetReloads && Forgets == PrefabForgets)
    {
        return;
    }
    const bool bAssets = Reloads != AssetReloads;
    AssetReloads = Reloads;
    PrefabForgets = Forgets;

    // A changed mesh or material redraws everything, a forgotten prefab only prefabs
    for (auto& [Id, Asset] : Drawn)
    {
        if ((bAssets || Asset.bPrefab) && (Asset.DrawnFrames > 0 || Asset.bFailed))
        {
            Asset.DrawnFrames = 0;
            Asset.WaitedFrames = 0;
            Asset.bFailed = false;
            Queue.AddUnique(Id);
        }
    }
}

FAssetThumbnailView MAssetThumbnailsTool::Describe(const FAssetEntry& Entry)
{
    // The type's look: its icon in its color on a dark tint, then the asset's own picture
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
    const FColor Color = Type != nullptr ? LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue) : LUILibrary::GetStyle().Colors.EntityOther;
    FAssetThumbnailView View;
    View.Color = Color;
    View.Background = FColor::Lerp(LUILibrary::GetStyle().Colors.PanelHeader, Color, 0.16f);
    View.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    if (Entry.Type == FAssetsAssetTypes::Texture)
    {
        if (const TSharedPtr<ATextureAsset> Picture = RequestPicture(Entry.Id); Picture.IsValid())
        {
            View.PictureId = Picture->GetUITextureId();
            View.PictureSize = Picture->GetSize();
            View.bSharpPixels = Picture->HasSharpPixels();
        }
    }
    else if (Entry.Type == FWorldAssetTypes::Flipbook)
    {
        ShowFlipbook(Entry, View);
    }
    else if (Entry.Type == FAssetsAssetTypes::Mesh)
    {
        ShowDrawn(Entry, false, View);
    }
    else if (Entry.Type == FAssetsAssetTypes::Material)
    {
        // Its color fills the tile
        if (const FMaterial* const Material = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().FindMaterialValues(Entry.Id))
        {
            View.Background = FColor(Material->Color.R, Material->Color.G, Material->Color.B, 255);
            View.Icon = EUIIcon::None;
        }
    }
    else if (Entry.Type == FWorldAssetTypes::Prefab)
    {
        // Sprites lay out flat; a prefab without them is drawn from its meshes, if it has any
        if (!ShowPrefab(Entry, View))
        {
            ShowDrawn(Entry, true, View);
        }
    }
    else if (Entry.Type == FAudioAssetTypes::Sound)
    {
        View.Waveform = FindWaveform(Entry);
    }
    else if (const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditorRegistry>().FindDesc(Entry.Type); Desc != nullptr && Desc->Describe.IsSet())
    {
        Desc->Describe(Editor, Entry, View);
        const FAssetEntry* const Other = View.PictureOf.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(View.PictureOf) : nullptr;
        if (Other != nullptr && Other->Type == FAssetsAssetTypes::Mesh)
        {
            ShowDrawn(*Other, false, View);
        }
    }
    return View;
}

TSharedPtr<ATextureAsset> MAssetThumbnailsTool::RequestPicture(FAssetId Id)
{
    if (!Id.IsValid())
    {
        return nullptr;
    }
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    Assets.RequestTexture(Id);
    return Assets.FindTexture(Id);
}

TSharedPtr<ATextureAsset> MAssetThumbnailsTool::FindPicture(FAssetId Id)
{
    if (const TSharedPtr<ATextureAsset>* const Found = Data.Pictures.Find(Id))
    {
        return *Found;
    }
    TResult<TSharedPtr<ATextureAsset>> Loaded = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().LoadTexture(Id);
    return Data.Pictures.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<ATextureAsset>());
}

TSharedPtr<ASoundAsset> MAssetThumbnailsTool::FindSound(FAssetId Id)
{
    if (const TSharedPtr<ASoundAsset>* const Found = Data.Sounds.Find(Id); Found != nullptr && !Found->IsValid())
    {
        return nullptr;
    }

    // One that is held costs nothing to load again, and fails once a worker found it damaged
    TResult<TSharedPtr<ASoundAsset>> Loaded = Editor.GetApplication().GetSubsystem<SAudioSubsystem>().LoadSound(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Id);
    return Data.Sounds.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<ASoundAsset>());
}

TArray<float> MAssetThumbnailsTool::FindWaveform(const FAssetEntry& Entry)
{
    if (const FAssetWaveform* const Found = Data.Waveforms.Find(Entry.Id))
    {
        return MJobSystem::IsDone(Found->Job) ? *Found->Bars : TArray<float>();
    }

    // The worker lets go of the sound itself, as a tile needs only its bars
    FAssetWaveform Waveform;
    Waveform.Bars = MakeShared<TArray<float>>();
    Waveform.Job = Editor.GetApplication().GetSubsystem<MJobSystem>().Start(1, 1, [Bars = Waveform.Bars, File = Entry.File](int32, int32, int32)
    {
        if (const TResult<TUniquePtr<ASoundAsset>> Sound = ASoundAsset::Load(File); Sound.IsOk())
        {
            *Bars = Sound.GetValue()->GetPeaks(WaveformBars);
        }
    });
    Data.Waveforms.Add(Entry.Id, MoveTemp(Waveform));
    return {};
}

bool MAssetThumbnailsTool::IsLoading() const
{
    for (const auto& [Id, Waveform] : Data.Waveforms)
    {
        if (!MJobSystem::IsDone(Waveform.Job))
        {
            return true;
        }
    }
    return false;
}

void MAssetThumbnailsTool::ForgetChanged()
{
    for (const FAssetId Id : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets())
    {
        Data.Sounds.Remove(Id);
        Data.Waveforms.Remove(Id);

        // A texture that loaded takes the new picture by itself
        if (const TSharedPtr<ATextureAsset>* const Found = Data.Pictures.Find(Id); Found != nullptr && !Found->IsValid())
        {
            Data.Pictures.Remove(Id);
        }
    }
}

void MAssetThumbnailsTool::ShowFlipbook(const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    const FFlipbook* const Flipbook = Editor.GetApplication().GetSubsystem<SFlipbookLibrarySubsystem>().FindFlipbook(Entry.Id);
    const TSharedPtr<ATextureAsset> Sheet = Flipbook != nullptr ? RequestPicture(Flipbook->Texture) : TSharedPtr<ATextureAsset>();
    if (!Sheet.IsValid())
    {
        return;
    }
    const int32 Frame = LFlipbooksLibrary::GetFrameAt(*Flipbook, static_cast<float>(Editor.GetApplication().GetRunSeconds()));
    const FSpritePiece* const Piece = Frame != IndexNone
        ? Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindPiece(Flipbook->Texture, Flipbook->Frames[Frame].Piece)
        : nullptr;
    if (Piece == nullptr)
    {
        return;
    }
    const FVector2 SheetSize = Sheet->GetSize();
    View.PictureId = Sheet->GetUITextureId();
    View.PictureSize = Piece->Size;
    View.bSharpPixels = Sheet->HasSharpPixels();
    View.PictureUvMin = FVector2(Piece->Position.X / SheetSize.X, Piece->Position.Y / SheetSize.Y);
    View.PictureUvMax = FVector2((Piece->Position.X + Piece->Size.X) / SheetSize.X, (Piece->Position.Y + Piece->Size.Y) / SheetSize.Y);
}

bool MAssetThumbnailsTool::ShowPrefab(const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    SPrefabLibrarySubsystem& Prefabs = Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>();
    if (MWorld* const World = Prefabs.GetWorld(Entry.Id))
    {
        World->RefreshTransforms();
    }

    // Each shown sprite's box on the plane; a prefab with all sprites hidden is shown anyway
    FVector2 Low = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    FVector2 High = FVector2(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
    TArray<FAssetPicturePart> Parts;
    bool bLoading = false;
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    const TArray<FString> Paths = Prefabs.GetPaths(Entry.Id);
    const bool bAnyShown = Paths.ContainsByPredicate([&Prefabs, &Entry](const FString& Path)
    {
        const FEntity Member = Prefabs.FindPath(Entry.Id, Path);
        return Member.IsValid() && Member.HasComponent<CSpriteComponent>() && Member.GetComponent<CSpriteComponent>().bVisible;
    });
    for (const FString& Path : Paths)
    {
        const FEntity Member = Prefabs.FindPath(Entry.Id, Path);
        const CSpriteComponent* const Sprite = Member.IsValid() ? Member.FindComponent<CSpriteComponent>() : nullptr;
        const CTransformComponent* const Transform = Member.IsValid() ? Member.FindComponent<CTransformComponent>() : nullptr;
        if (Sprite == nullptr || (!Sprite->bVisible && bAnyShown) || Transform == nullptr || !Sprite->Texture.IsValid())
        {
            continue;
        }
        bLoading = Assets.RequestTexture(Sprite->Texture) || bLoading;
        const TSharedPtr<ATextureAsset> Picture = Assets.FindTexture(Sprite->Texture);
        if (!Picture.IsValid())
        {
            continue;
        }
        const FSpriteShape Shape = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindShape(*Sprite, Transform->World.Scale);
        const FSpritePiece* const Piece = Shape.Piece;
        const FVector2 Center = FScenePlane::Of(*Member.GetWorld()).ToPlane(Transform->World.Location) + FVector2(Shape.Middle.X, -Shape.Middle.Y);
        const FVector2 Half = FVector2(LMathLibrary::Abs(Shape.Size.X) * 0.5f, LMathLibrary::Abs(Shape.Size.Y) * 0.5f);
        FAssetPicturePart Part;
        Part.PictureId = Picture->GetUITextureId();
        View.bSharpPixels |= Picture->HasSharpPixels();
        Part.Min = FVector2(Center.X - Half.X, -Center.Y - Half.Y);
        Part.Max = FVector2(Center.X + Half.X, -Center.Y + Half.Y);
        Part.Tint = Sprite->Tint;
        if (Piece != nullptr)
        {
            const FVector2 Whole = Picture->GetSize();
            Part.UvMin = FVector2(Piece->Position.X / Whole.X, Piece->Position.Y / Whole.Y);
            Part.UvMax = FVector2((Piece->Position.X + Piece->Size.X) / Whole.X, (Piece->Position.Y + Piece->Size.Y) / Whole.Y);
        }

        // A mirrored sprite reads its picture from the other side
        if (Shape.Size.X < 0.0f)
        {
            Swap(Part.UvMin.X, Part.UvMax.X);
        }
        if (Shape.Size.Y < 0.0f)
        {
            Swap(Part.UvMin.Y, Part.UvMax.Y);
        }
        Low = FVector2(LMathLibrary::Min(Low.X, Part.Min.X), LMathLibrary::Min(Low.Y, Part.Min.Y));
        High = FVector2(LMathLibrary::Max(High.X, Part.Max.X), LMathLibrary::Max(High.Y, Part.Max.Y));
        Parts.Add(Part);
    }
    if (Parts.IsEmpty() || bLoading)
    {
        return bLoading;
    }

    // From the plane to the picture's box, from 0 to 1, keeping the prefab's shape
    const float Span = LMathLibrary::Max(LMathLibrary::Max(High.X - Low.X, High.Y - Low.Y), 1.0f);
    const FVector2 Offset = FVector2((Span - (High.X - Low.X)) * 0.5f, (Span - (High.Y - Low.Y)) * 0.5f);
    for (FAssetPicturePart& Part : Parts)
    {
        Part.Min = (Part.Min - Low + Offset) * (1.0f / Span);
        Part.Max = (Part.Max - Low + Offset) * (1.0f / Span);
    }
    View.Parts = MoveTemp(Parts);
    return true;
}

void MAssetThumbnailsTool::ShowDrawn(const FAssetEntry& Entry, bool bPrefab, FAssetThumbnailView& View)
{
    if (const ATextureAsset* const Picture = Editor.GetTool<MAssetThumbnailsTool>().FindDrawn(Entry.Id, bPrefab, View.Background))
    {
        View.PictureId = Picture->GetUITextureId();
        View.PictureSize = Picture->GetSize();
        View.bPictureOnTint = true;
    }
}
