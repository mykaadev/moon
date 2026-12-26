#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Core/Math/Types/FQuat.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "EditorFramework/Views/Libraries/LEditorViewsLibrary.h"
#include "EditorFramework/Views/Objects/MEditorViewCamera.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Objects/MWorldRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FRenderFrame.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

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
    ForgetChanged();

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

void MAssetThumbnailsTool::ForgetChanged()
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
