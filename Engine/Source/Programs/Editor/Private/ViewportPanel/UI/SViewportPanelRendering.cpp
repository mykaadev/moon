#include "Application/Library/FGameDrawing.h"
#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MPostProcesses.h"
#include "Rendering/MRenderViews.h"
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
        if (PaneRenders.Num() <= Index)
        {
            PaneRenders.SetNum(Index + 1);
        }
        FViewport::SelectPane(Data, Index);
        RenderPane(Renderer, PaneRenders[Index]);
    }
    DrawnPanes.SetNum(0);
    FViewport::SelectPane(Data, Data.ActivePane);
}

void SViewportPanel::RenderPane(MRenderer& Renderer, FPaneRender& Pane)
{
    // The picture follows the pane's size
    const FVector2 PictureSize = FVector2(FMath::Floor(Data.GetPane().PictureSize.X), FMath::Floor(Data.GetPane().PictureSize.Y));
    if (PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return;
    }
    if (!Renderer.FitRenderTarget(Pane.Picture, PictureSize))
    {
        return;
    }
    Renderer.SetRenderTarget(Pane.Picture.Get());
    if (MGame* const Game = Editor.GetGame(); Game != nullptr && !Editor.IsEjected())
    {
        RenderGame(Renderer, *Game, PictureSize, Pane.Frozen);
    }
    else
    {
        RenderEditView(Renderer, Pane.Frozen);
    }
    Renderer.SetRenderTarget(nullptr);
}

void SViewportPanel::RenderGame(MRenderer& Renderer, MGame& Game, FVector2 PictureSize, TOptional<FFrozenCulling>& Frozen)
{
    // The game as it draws itself: camera, backdrop, sprites and overlay
    MWorld& World = Editor.GetShownWorld();
    if (Editor.IsPaused())
    {
        World.RefreshTransforms();
    }
    FGameDrawOptions Options;
    Options.Alpha = Editor.IsPaused() ? 1.0f : Editor.GetApplication().GetFixedStepAlpha();
    Options.PictureSize = PictureSize;
    Options.bEmptyCamera = true;
    Options.ProbePixel = Data.ProbePixel;
    Options.PostProcesses = &Editor.GetApplication().GetRegistries().GetRegistry<MPostProcesses>();
    UseMeshRules(false);
    const FRenderFrame Frame = FGameDrawing::Draw(Game, World, Editor.GetDebugDraw(),
        Editor.GetApplication().GetRegistries().GetRegistry<MRenderViews>(), Renderer, *WorldRenderer, Options, Frozen);
    FViewport::NoteGameFrame(Data, Frame, PictureSize);
    DrawPlaySelection(Renderer);
}

void SViewportPanel::RenderEditView(MRenderer& Renderer, TOptional<FFrozenCulling>& Frozen)
{
    // The edit world as the view sees it: scene meshes, debug drawing and overlay, then sprites
    Editor.GetShownWorld().RefreshTransforms();
    const FRenderViewDesc& Mode = Editor.GetApplication().GetRegistries().GetRegistry<MRenderViews>().FindMode(FViewportMenus::GetMode(Editor));
    Renderer.Clear(FRenderViews::GetBackground(Mode.Output, FViewportDrawing::GetBackground(Editor, SUI::GetStyle().Colors.Base)));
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
    Renderer.SetViewMode(Mode.Output);
    DrawSpriteQuads(Renderer, Quads, Mode.Output == ESceneViewMode::Wireframe);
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
        const FVector2 Coordinates[] = {
            Quad.TexelMin, FVector2(Quad.TexelMax.X, Quad.TexelMin.Y), Quad.TexelMax, FVector2(Quad.TexelMin.X, Quad.TexelMax.Y)};
        FRenderVertex Vertices[4];
        for (int32 Corner = 0; Corner < 4; ++Corner)
        {
            Vertices[Corner] = FRenderVertex(Quad.Corners[Corner], Quad.Tint, Coordinates[Corner]);
        }
        Renderer.DrawTriangles(Quad.Texture, Vertices, Indices);
    }
}

void SViewportPanel::RenderScene(MRenderer& Renderer, const FRenderViewDesc& Mode, TOptional<FFrozenCulling>& Frozen)
{
    // The shown world's meshes and the drop preview's, kept in one scene every pane shows
    MWorld& World = Editor.GetShownWorld();
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    const FViewportPane& Pane = Data.GetPane();
    FRenderFrame Frame = FViewportScene::MakeFrame(World, Pane.View, Pane.PictureSize, Mode);
    FRenderViews::FreezeCulling(Debug, World, Pane.PictureSize, Frame.Scene, Frozen);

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
        FRenderFrames::AddDebugShapes(*Debug, World, 1.0f, Frame);
    }
    Frame.Outline = FViewportScene::MakeOutline(Data, Editor, SUI::GetStyle().Colors.Accent);
    if (Data.bShowGrid)
    {
        Frame.Grid = FViewportDrawing::MakeGrid(Data, World, SUI::GetStyle().Colors.TextFaint);
    }
    UseMeshRules(true);
    WorldRenderer->DrawMeshes(World, Frame, Data.DropPreview.Get());
    FRenderViews::DrawFrozenCulling(Frozen, World, Renderer);
    if (Data.ProbePixel.IsSet())
    {
        Renderer.RequestLightProbe(Data.ProbePixel.GetValue());
    }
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
        FDebugShape Ring;
        Ring.Type = EDebugShape::Circle;
        Ring.From = Plane.FromPlane(Place, 0.0f);
        Ring.Radius = Radius;
        Ring.Color = SUI::GetStyle().Colors.Accent;
        FDebugShapes::Draw(Renderer, Plane, Ring);
    }
}

void SViewportPanel::DrawSceneOverlay(MRenderer& Renderer)
{
    if (!Renderer.HasScene() || !PaneRenders.IsValidIndex(Data.CurrentPane))
    {
        return;
    }

    // The pane's lines and the marks every pane shares
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    for (const FViewportOverlayView* const View : {&Marks, &PaneRenders[Data.CurrentPane].Overlay})
    {
        for (const FDebugShape& Line : View->Lines)
        {
            FDebugShapes::Draw(Renderer, Plane, Line);
        }
    }
    TArray<FDebugShape> ToolShapes;
    for (const TUniquePtr<MEditorTool>& Tool : Editor.GetTools())
    {
        Tool->AddViewShapes(ToolShapes);
    }
    for (const FDebugShape& Shape : ToolShapes)
    {
        FDebugShapes::Draw(Renderer, Plane, Shape);
    }
    DrawMarkers(Renderer);
}

void SViewportPanel::DrawMarkers(MRenderer& Renderer)
{
    // In perspective the scene hides the markers; in flat views markers always show
    const int32 BadgeSize = MakeBadgeTextures(Renderer);
    const bool bPerspective = !Data.GetPane().View.GetPose().IsOrthographic();
    const FColor Accent = SUI::GetStyle().Colors.Accent;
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
        const MTexture* const Ring = BadgeTextures[static_cast<int32>(EBadgePicture::Ring)].Get();
        if (Marker.bSelected && Ring != nullptr)
        {
            // The picture keeps its color; the selection shows as an accent ring around it
            Renderer.DrawPoint3D(*Ring, Marker.Location, static_cast<float>(BadgeSize), Accent, Depth);
        }
        if (Marker.bSeeThrough && Depth == EDepthTest::Tested)
        {
            Renderer.DrawPoint3D(*Badge, Marker.Location, static_cast<float>(BadgeSize),
                FViewportScene::GetSeeThrough(Marker.Color), EDepthTest::OnTop);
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
        TResult<TUniquePtr<MTexture>> Created = Renderer.CreateTexture(
            FViewportBadges::MakeBadgeImage(static_cast<EBadgePicture>(Index), BadgeSize), "Viewport badge");
        BadgeTextures[Index] = Created.IsError() ? TUniquePtr<MTexture>() : Created.StealValue();
    }
    return BadgeSize;
}
