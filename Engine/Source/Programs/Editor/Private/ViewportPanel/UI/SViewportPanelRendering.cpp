#include "Application/Library/FPhysicsShapes.h"
#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/MWorldRenderer.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportBadges.h"
#include "ViewportPanel/Library/FViewportDrawing.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "ViewportPanel/UI/SViewportPanel.h"
#include "World/FScenePlane.h"

// A badge's width, and a dot's side unselected and selected, in unscaled pixels
static constexpr float BadgePixels = 28.0f;
static constexpr float DotPixels = 5.0f;
static constexpr float SelectedDotPixels = 8.0f;

void SViewportPanel::Render(MRenderer& Renderer)
{
    // Each pane drawn this frame, into its own picture
    for (const int32 Index : DrawnPanes)
    {
        while (Pictures.Num() <= Index)
        {
            Pictures.Add(TUniquePtr<MTexture>());
            FrozenCulling.Add({});
        }
        FViewport::SelectPane(Data, Index);
        RenderPane(Renderer, Pictures[Index], FrozenCulling[Index]);
    }
    DrawnPanes.SetNum(0);
    FViewport::SelectPane(Data, Data.ActivePane);
}

void SViewportPanel::RenderPane(MRenderer& Renderer, TUniquePtr<MTexture>& Picture, TOptional<FFrozenCulling>& Frozen)
{
    // The picture follows the pane's size
    const FVector2 PictureSize{FMath::Floor(Data.PictureSize.X), FMath::Floor(Data.PictureSize.Y)};
    if (PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return;
    }
    if (!Picture.IsValid() || Picture->GetSize().X != PictureSize.X || Picture->GetSize().Y != PictureSize.Y)
    {
        TResult<TUniquePtr<MTexture>> Created = Renderer.CreateRenderTarget(PictureSize);
        if (Created.IsError())
        {
            return;
        }
        Picture = Created.StealValue();
    }
    Renderer.SetRenderTarget(Picture.Get());
    if (MGame* const Game = Editor.GetGame(); Game != nullptr && !Editor.IsEjected())
    {
        RenderGame(Renderer, *Game, PictureSize, Frozen);
    }
    else
    {
        RenderEditView(Renderer, Frozen);
    }
    Renderer.SetRenderTarget(nullptr);
}

void SViewportPanel::RenderGame(MRenderer& Renderer, MGame& Game, FVector2 PictureSize, TOptional<FFrozenCulling>& Frozen)
{
    // The game as it draws itself: its camera, its backdrop, the sprites and its overlay. While paused, edits in Details show at once
    MWorld& World = Editor.GetShownWorld();
    if (Editor.IsPaused())
    {
        World.RefreshTransforms();
    }
    const float Alpha = Editor.IsPaused() ? 1.0f : Editor.GetApplication().GetFixedStepAlpha();
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    FRenderFrame Frame = FRenderFrames::Build(World, Alpha, Debug);
    FPhysicsShapes::AddToFrame(Debug, World, Alpha, Frame);
    FRenderViews::FreezeCulling(Debug, World, PictureSize, Frame.Scene, Frozen);
    Renderer.Clear(FRenderViews::GetBackground(Frame.Scene.ViewMode, Renderer.GetClearColor()));
    Renderer.SetCamera(FCameraView());
    Data.DrawnSprites = Frame.Sprites.Num();
    WorldRenderer->ApplyCamera(Frame);
    UseMeshRules(false);
    WorldRenderer->DrawMeshes(World, Frame);
    FRenderViews::DrawFrozenCulling(Frozen, World, Renderer);
    if (Data.ProbePixel.IsSet())
    {
        Renderer.RequestLightProbe(Data.ProbePixel.GetValue());
    }
    Renderer.SetViewMode(Frame.Scene.ViewMode);
    Game.OnRenderBackground(Renderer);
    WorldRenderer->DrawSprites(Frame);
    Game.OnRender(Renderer);
    Renderer.SetViewMode(ESceneViewMode::Lit);
    WorldRenderer->DrawDebug(Frame);
    Data.PlayView = FRenderFrames::GetCameraView(Frame, PictureSize / Data.Density);
    Data.bPlayCameraShown = true;
    DrawPlaySelection(Renderer);
}

void SViewportPanel::RenderEditView(MRenderer& Renderer, TOptional<FFrozenCulling>& Frozen)
{
    // The edit world as the view sees it: a scene with its meshes, its debug drawing and the overlay, then the sprites over it
    Editor.GetShownWorld().RefreshTransforms();
    const ESceneViewMode Mode = FRenderViews::FindMode(FViewportMenus::GetMode(Editor));
    Renderer.Clear(FRenderViews::GetBackground(Mode, FViewportDrawing::GetBackground(Editor, SUI::GetStyle().Colors.Base)));
    Renderer.SetCamera(FCameraView());
    RenderScene(Renderer, Mode, Frozen);
    DrawSceneOverlay(Renderer);

    // The sprites, and what a dragged asset would place, faded, over the world
    const auto FindTexture = [this](FAssetId Id)
    {
        return WorldRenderer->FindTexture(Id);
    };
    TArray<FSpriteQuad> Quads = Data.bShowSprites ? FViewportDrawing::GatherSprites(Data, Editor, FindTexture) : TArray<FSpriteQuad>();
    Quads.Append(FViewportDrawing::GatherDropPreview(Data, Editor, FindTexture));
    Renderer.SetViewMode(Mode);
    DrawSpriteQuads(Renderer, Quads, Mode == ESceneViewMode::Wireframe);
    Renderer.SetViewMode(ESceneViewMode::Lit);
}

void SViewportPanel::DrawSpriteQuads(MRenderer& Renderer, const TArray<FSpriteQuad>& Quads, bool bWireframe)
{
    static constexpr int32 Indices[] = {0, 1, 2, 0, 2, 3};
    for (const FSpriteQuad& Quad : Quads)
    {
        if (Quad.bBehind)
        {
            continue;
        }
        if (bWireframe)
        {
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                Renderer.DrawLine(Quad.Corners[Corner], Quad.Corners[(Corner + 1) % 4], Quad.Tint.WithAlpha(255), 1.0f);
            }
            continue;
        }
        const FVector2 Coordinates[] = {Quad.TexelMin, {Quad.TexelMax.X, Quad.TexelMin.Y}, Quad.TexelMax, {Quad.TexelMin.X, Quad.TexelMax.Y}};
        FRenderVertex Vertices[4];
        for (int32 Corner = 0; Corner < 4; ++Corner)
        {
            Vertices[Corner] = {Quad.Corners[Corner], Quad.Tint, Coordinates[Corner]};
        }
        Renderer.DrawTriangles(Quad.Texture, Vertices, Indices);
    }
}

void SViewportPanel::RenderScene(MRenderer& Renderer, ESceneViewMode Mode, TOptional<FFrozenCulling>& Frozen)
{
    // The shown world's meshes and the drop preview's, kept from frame to frame in one scene that every pane shows
    MWorld& World = Editor.GetShownWorld();
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    FRenderFrame Frame = FViewportScene::MakeFrame(World, Data.View, Data.PictureSize, Mode);
    FRenderViews::FreezeCulling(Debug, World, Data.PictureSize, Frame.Scene, Frozen);

    // Lights of entities hidden in the editor give no light, as their meshes draw nothing
    FRenderFrames::AddLocalLights(World, 1.0f, Frame.Lights, [this](MEntity Entity)
    {
        return Editor.IsPlaying() || !Editor.IsHiddenInEditor(Entity);
    });
    Frame.bLightRanges = Debug != nullptr && Debug->IsShown(FRenderViews::RangesCategory);
    Frame.bPartBoxes = Debug != nullptr && Debug->IsShown(FRenderViews::PartsCategory);
    Frame.Scene.bCascadeVolumes = Debug != nullptr && Debug->IsShown(FRenderViews::VolumesCategory);
    Frame.Plane = FScenePlane::Of(World);
    if (Debug != nullptr)
    {
        FRenderFrames::AddDebugShapes(*Debug, World, Frame.DebugShapes);
        FPhysicsShapes::AddToFrame(Debug, World, 1.0f, Frame);
    }
    UseMeshRules(true);
    WorldRenderer->DrawMeshes(World, Frame, Data.DropPreview.Get());
    FRenderViews::DrawFrozenCulling(Frozen, World, Renderer);
    WorldRenderer->DrawDebug(Frame);
}

void SViewportPanel::UseMeshRules(bool bEdit)
{
    const uint64 Rules = bEdit ? (static_cast<uint64>(Editor.GetHiddenChanges()) * 2 + (Editor.IsPlaying() ? 1 : 0)) * 2 + 1 : 0;
    if (Rules == MeshRules)
    {
        return;
    }
    MeshRules = Rules;
    if (!bEdit)
    {
        WorldRenderer->SetEditRules(nullptr, false);
        return;
    }

    // While the game plays, nothing is hidden
    WorldRenderer->SetEditRules([this](MEntity Entity)
    {
        return !Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity);
    }, true);
}

void SViewportPanel::DrawPlaySelection(MRenderer& Renderer)
{
    // A ring around the selection on the 2D plane
    FVector2 Place;
    float Radius = 0.0f;
    if (FViewportDrawing::GetPlaySelection(Data, Editor, Place, Radius))
    {
        const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
        FDebugShapes::Draw(Renderer, Plane, {.Kind = EDebugShape::Circle, .From = Plane.FromPlane(Place, 0.0f), .Radius = Radius, .Color = SUI::GetStyle().Colors.Accent});
    }
}

void SViewportPanel::DrawSceneOverlay(MRenderer& Renderer)
{
    if (!Renderer.HasScene() || !Overlays.IsValidIndex(Data.CurrentPane))
    {
        return;
    }

    // The pane's lines and the marks every pane shares
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    for (const FViewportOverlayView* const View : {&Marks, &Overlays[Data.CurrentPane]})
    {
        for (const FDebugShape& Line : View->Lines)
        {
            FDebugShapes::Draw(Renderer, Plane, Line);
        }
    }
    DrawMarkers(Renderer);
}

void SViewportPanel::DrawMarkers(MRenderer& Renderer)
{
    // In perspective the scene hides the markers, and the main selection's badge shows through faintly; in the flat views they are always seen
    const int32 BadgeSize = MakeBadgeTextures(Renderer);
    const bool bPerspective = !Data.View.GetPose().IsOrthographic();
    for (const FOverlayMarker& Marker : Marks.Markers)
    {
        const EDepthTest Depth = Marker.bOnTop || !bPerspective ? EDepthTest::OnTop : EDepthTest::Tested;
        const MTexture* const Badge = Marker.Badge.IsSet() ? BadgeTextures[static_cast<int32>(Marker.Badge.GetValue())].Get() : nullptr;
        if (Badge == nullptr)
        {
            Renderer.DrawPoint3D(Marker.Location, Marker.Color, (Marker.bSelected ? SelectedDotPixels : DotPixels) * Data.Density, Depth);
            continue;
        }
        Renderer.DrawPoint3D(*Badge, Marker.Location, static_cast<float>(BadgeSize), Marker.Color, Depth);
        if (Marker.bSeeThrough && Depth == EDepthTest::Tested)
        {
            Renderer.DrawPoint3D(*Badge, Marker.Location, static_cast<float>(BadgeSize), FViewportScene::GetSeeThrough(Marker.Color), EDepthTest::OnTop);
        }
    }
}

int32 SViewportPanel::MakeBadgeTextures(MRenderer& Renderer)
{
    // Made again when the screen's density changes their size
    const int32 BadgeSize = static_cast<int32>(FMath::Round(BadgePixels * Data.Density));
    if (BadgeSize == BadgeTextureSize)
    {
        return BadgeSize;
    }
    BadgeTextureSize = BadgeSize;
    for (int32 Index = 0; Index < static_cast<int32>(EBadgePicture::Count); ++Index)
    {
        TResult<TUniquePtr<MTexture>> Created = Renderer.CreateTexture(FViewportBadges::MakeBadgeImage(static_cast<EBadgePicture>(Index), BadgeSize), "Viewport badge");
        BadgeTextures[Index] = Created.IsError() ? TUniquePtr<MTexture>() : Created.StealValue();
    }
    return BadgeSize;
}
