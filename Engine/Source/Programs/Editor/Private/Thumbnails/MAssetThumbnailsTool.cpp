#include "Thumbnails/MAssetThumbnailsTool.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Math/FQuat.h"
#include "Assets/MAssetLoader.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/MWorldRenderer.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "World/MWorld.h"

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

const MTexture* MAssetThumbnailsTool::FindDrawn(FAssetId Id, bool bPrefab, FColor Background)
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

    // One picture each frame: the oldest waiting whose meshes are loaded. Those still loading keep their place
    for (int32 Index = 0; Index < Queue.Num(); ++Index)
    {
        const FAssetId Id = Queue[Index];
        FDrawnAsset* const Asset = Drawn.Find(Id);
        MWorld* const World = Asset != nullptr ? FindWorld(Id, *Asset) : nullptr;
        if (World == nullptr || !FViewportScene::HasMeshes(*World))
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
        MWorld* const World = Editor.GetApplication().GetSubsystem<MPrefabLibrary>().GetWorld(Id);
        if (World != nullptr)
        {
            World->RefreshTransforms();
        }
        return World;
    }
    if (!Asset.Preview.IsValid())
    {
        Asset.Preview = FAssetViewer::MakePreview(Id, "Thumbnail");
    }
    return Asset.Preview.Get();
}

bool MAssetThumbnailsTool::AreMeshesLoaded(MWorld& World) const
{
    MRenderAssets& Assets = Editor.GetApplication().GetSubsystem<MRenderAssets>();
    bool bLoaded = true;
    const auto CheckMesh = [&Assets, &bLoaded](MEntity, const FStaticMeshComponent& Mesh)
    {
        if (Mesh.Mesh.IsValid() && !Assets.FindMesh(Mesh.Mesh).IsValid())
        {
            Assets.RequestMesh(Mesh.Mesh);
            bLoaded = false;
        }
    };
    World.Each<FStaticMeshComponent>(CheckMesh);
    return bLoaded;
}

void MAssetThumbnailsTool::Draw(MRenderer& Renderer, FDrawnAsset& Asset, MWorld& World)
{
    const FVector2 Size = FVector2(PictureSize, PictureSize);
    FVector Min;
    FVector Max;
    if (!FViewportScene::GetMeshBounds(Editor, World, Min, Max) || !Renderer.FitRenderTarget(Asset.Picture, Size))
    {
        Asset.bFailed = true;
        return;
    }
    if (!WorldRenderer.IsValid())
    {
        MApplication& Application = Editor.GetApplication();
        WorldRenderer = MakeUnique<MWorldRenderer>(
            Application.GetSubsystem<MRenderAssets>(), Application.GetSubsystem<MAssetLoader>(), Renderer);
    }

    // A little to the side and above, near enough that the asset fills the picture but for a small margin
    const FVector Center = (Min + Max) * 0.5f;
    const FVector Half = (Max - Min) * (0.5f * FramedShare);
    MEditorViewCamera View;
    FEditorViewPose Pose;
    Pose.View = EEditorView::Perspective;
    Pose.Yaw = -40.0f;
    Pose.Pitch = 25.0f;
    View.MoveTo(Pose);
    View.Frame(Center - Half, Center + Half, Size, false);

    // The editor's sky, and a sun from above the camera's left shoulder, so the faces toward the eye are lit and
    // turn into shade toward the right; at the exposure the sun wants, so the first frame already looks as the last
    const FQuat Look = View.GetPose().GetRotation();
    const FVector TowardSun = Look.RotateVector(FVector::Forward()) * -0.45f + Look.RotateVector(FVector::Right()) * -0.6f
        + FVector::Up() * 0.95f;
    const FRenderViewDesc& Mode = MRenderViews::Lit;
    FRenderFrame Frame = FViewportScene::MakeFrame(World, View, Size, Mode);
    Frame.Scene.Exposure.bAutomatic = false;
    const bool bSky = Frame.Scene.Sky.IsSet();
    if (bSky)
    {
        FViewportScene::SetDefaultLight(Frame.Scene);
    }
    bool bOwnSun = false;
    World.Each<FDirectionalLightComponent>([&bOwnSun](MEntity, const FDirectionalLightComponent&) { bOwnSun = true; });
    if (!bOwnSun || bSky)
    {
        Frame.Scene.SunDirection = (-TowardSun).GetSafeNormal();
    }
    Renderer.SetRenderTarget(Asset.Picture.Get());
    Renderer.Clear(FRenderViews::GetBackground(Mode.Output, Asset.Background));
    Renderer.SetCamera(FCameraView());
    WorldRenderer->DrawMeshes(World, Frame);
    Renderer.SetRenderTarget(nullptr);
}

void MAssetThumbnailsTool::ForgetChanged()
{
    const uint32 Reloads = Editor.GetApplication().GetSubsystem<MRenderAssets>().GetReloads();
    const uint64 Forgets = Editor.GetApplication().GetSubsystem<MPrefabLibrary>().GetForgetCount();
    if (Reloads == AssetReloads && Forgets == PrefabForgets)
    {
        return;
    }
    const bool bAssets = Reloads != AssetReloads;
    AssetReloads = Reloads;
    PrefabForgets = Forgets;

    // A changed mesh or material can show in any prefab, so a reload draws everything again; a forgotten prefab only the prefabs.
    // The pictures stay shown until they are drawn again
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
