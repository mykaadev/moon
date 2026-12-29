#include "Application/Libraries/LGameDrawingLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Application/Objects/MGame.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Editor/ViewportPanel/Libraries/LViewportDrawingLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "Editor/ViewportPanel/Tools/MViewportTool.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "EditorFramework/Views/Libraries/LBadgesLibrary.h"
#include "EditorFramework/Views/Libraries/LEditorViewsLibrary.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Types/FRenderFrame.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Modes/MEditorMode.h"
#include "Rendering/Objects/MWorldRenderer.h"

// A badge's width, and a dot's side unselected and selected, in unscaled pixels
static constexpr float BadgePixels = 28.0f;
static constexpr float DotPixels = 5.0f;
static constexpr float SelectedDotPixels = 8.0f;

void MViewportTool::Render(MRenderer& Renderer)
{
    // Each pane drawn this frame, into its own picture
    for (const int32 Index : DrawnPanes)
    {
        if (PaneRenders.Num() <= Index)
        {
            PaneRenders.SetNum(Index + 1);
        }
        LViewportLibrary::SelectPane(Data, Index);
        RenderPane(Renderer, PaneRenders[Index]);
    }
    DrawnPanes.SetNum(0);
    LViewportLibrary::SelectPane(Data, Data.ActivePane);
}

void MViewportTool::RenderPane(MRenderer& Renderer, FViewportPaneRender& Pane)
{
    // The picture follows the pane's size
    const FVector2 PictureSize = FVector2(LMathLibrary::Floor(Data.GetPane().PictureSize.X), LMathLibrary::Floor(Data.GetPane().PictureSize.Y));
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

void MViewportTool::RenderGame(MRenderer& Renderer, MGame& Game, FVector2 PictureSize, TOptional<FFrozenCulling>& Frozen)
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
    Options.PostProcesses = &Editor.GetApplication().GetRegistries().GetRegistry<MPostProcessRegistry>();
    UseMeshRules(false);
    const FRenderFrame Frame = LGameDrawingLibrary::Draw(Game, World, Editor.GetDebugDraw(),
        Editor.GetApplication().GetRegistries().GetRegistry<MRenderViewRegistry>(), Renderer, *WorldRenderer, Options, Frozen);
    LViewportLibrary::NoteGameFrame(Data, Frame, PictureSize);
}

void MViewportTool::RenderEditView(MRenderer& Renderer, TOptional<FFrozenCulling>& Frozen)
{
    // The edit world as the view sees it: scene meshes, debug drawing and overlay, then sprites
    Editor.GetShownWorld().RefreshTransforms();
    const FRenderViewDesc& Mode = Editor.GetApplication().GetRegistries().GetRegistry<MRenderViewRegistry>().FindMode(LViewportMenusLibrary::GetMode(Editor));
    Renderer.Clear(LRenderViewsLibrary::GetBackground(Mode.Look, LViewportDrawingLibrary::GetBackground(Editor, LUILibrary::GetStyle().Colors.Base)));
    Renderer.SetCamera(FCameraView());
    FRenderFrame Frame = RenderScene(Renderer, Mode, Frozen);
    TArray<FRenderTiles>& Tiles = Frame.Scene.Tiles;
    DrawSceneOverlay(Renderer);

    // The tiles and sprites, and what a dragged asset would place, faded, over the world
    const auto FindTexture = [this](FAssetId Id)
    {
        return WorldRenderer->FindTexture(Id);
    };
    TArray<FSpriteQuad> Quads = Data.bShowSprites ? LViewportDrawingLibrary::GatherSprites(Data, Editor, FindTexture) : TArray<FSpriteQuad>();
    Quads.Append(LViewportDrawingLibrary::GatherDropPreview(Data, Editor, FindTexture));
    Tiles.RemoveAll([this](const FRenderTiles& Each) { return !Data.bShowSprites || (!Editor.IsPlaying() && Editor.IsHiddenInEditor(Each.Entity)); });
    MWorldRenderer::SortTiles(Tiles);
    if (Frame.FlatFog.IsSet())
    {
        for (FSpriteQuad& Quad : Quads)
        {
            Quad.Fog = Frame.FlatFog.GetValue().GetThickness(Quad.OffPlane);
        }
    }
    Renderer.SetLook(Mode.Look);
    const TArrayView<const FSpriteQuad> Sprites = Quads;
    const bool bWireframe = Mode.Look.Surfaces == EViewSurfaces::Edges;
    int32 Drawn = 0;
    for (const FRenderTiles& Each : Tiles)
    {
        // Before the first sprite of their order, as in the game
        int32 End = Drawn;
        while (End < Sprites.Num() && Sprites[End].Order.DrawOrder < Each.DrawOrder)
        {
            ++End;
        }
        DrawSpriteQuads(Renderer, Sprites.Slice(Drawn, End - Drawn), bWireframe);
        WorldRenderer->DrawTiles(Each, Data.GetPane().View.GetCameraView());
        Drawn = End;
    }
    DrawSpriteQuads(Renderer, Sprites.Slice(Drawn, Sprites.Num() - Drawn), bWireframe);
    Renderer.SetLook(FViewLook());
}

void MViewportTool::DrawSpriteQuads(MRenderer& Renderer, TArrayView<const FSpriteQuad> Quads, bool bWireframe)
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
        Renderer.DrawTriangles(Quad.Texture, Vertices, Indices, Quad.Texture != nullptr ? WorldRenderer->MakeLook(*Quad.Texture, Quad.bLit, Quad.Fog) : FFlatLook());
    }
}

FRenderFrame MViewportTool::RenderScene(MRenderer& Renderer, const FRenderViewDesc& Mode, TOptional<FFrozenCulling>& Frozen)
{
    // The shown world's meshes and the drop preview's, kept in one scene every pane shows
    MWorld& World = Editor.GetShownWorld();
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    const FViewportPane& Pane = Data.GetPane();
    FRenderFrame Frame = LEditorViewsLibrary::MakeFrame(World, Pane.View, Pane.PictureSize, Mode);
    LRenderViewsLibrary::FreezeCulling(Debug, World, Pane.PictureSize, Frame.Scene, Frozen);

    // Lights of entities hidden in the editor give no light, as their meshes draw nothing
    LRenderFramesLibrary::AddLocalLights(World, 1.0f, Frame.Lights, [this](FEntity Entity)
    {
        return Editor.IsPlaying() || !Editor.IsHiddenInEditor(Entity);
    });
    LRenderFramesLibrary::AddDebugViews(Debug, World, 1.0f, Frame);
    Frame.Outline = LViewportSceneLibrary::MakeOutline(Data, Editor, LUILibrary::GetStyle().Colors.Accent);
    if (Data.bShowGrid)
    {
        Frame.Grid = LViewportDrawingLibrary::MakeGrid(Data, World, LUILibrary::GetStyle().Colors.TextFaint);
    }
    UseMeshRules(true);
    WorldRenderer->DrawMeshes(World, Frame, Data.DropPreview.Get());
    LRenderViewsLibrary::DrawFrozenCulling(Frozen, World, Renderer);
    if (Data.ProbePixel.IsSet())
    {
        Renderer.RequestLightProbe(Data.ProbePixel.GetValue());
    }
    WorldRenderer->DrawDebug(Frame);
    WorldRenderer->LightSprites(World, Frame, Pane.View.GetCameraView());
    return Frame;
}

void MViewportTool::UseMeshRules(bool bEdit)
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
    WorldRenderer->SetEditRules([this](FEntity Entity)
    {
        return !Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity);
    }, true);
}

void MViewportTool::DrawSceneOverlay(MRenderer& Renderer)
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
            LDebugShapesLibrary::Draw(Renderer, Plane, Line);
        }
    }
    TArray<FDebugShape> ToolShapes;
    for (const TUniquePtr<MEditorTool>& Tool : Editor.GetTools())
    {
        Tool->AddViewShapes(ToolShapes);
        if (const MEditorMode* const Active = Editor.FindActiveMode(*Tool))
        {
            Active->AddViewShapes(ToolShapes);
        }
    }
    for (const FDebugShape& Shape : ToolShapes)
    {
        LDebugShapesLibrary::Draw(Renderer, Plane, Shape);
    }
    DrawMarkers(Renderer);
}

void MViewportTool::DrawMarkers(MRenderer& Renderer)
{
    // In perspective the scene hides the markers; in flat views markers always show
    const int32 BadgeSize = MakeBadgeTextures(Renderer);
    const bool bPerspective = !Data.GetPane().View.GetPose().IsOrthographic();
    const FColor Accent = LUILibrary::GetStyle().Colors.Accent;
    for (const FOverlayMarker& Marker : Marks.Markers)
    {
        const EDepthTest Depth = Marker.bOnTop || !bPerspective ? EDepthTest::OnTop : EDepthTest::Tested;
        const TUniquePtr<ATextureAsset>* const Made = Marker.Badge != nullptr ? BadgeTextures.Find(Marker.Badge->Component) : nullptr;
        const ATextureAsset* const Badge = Made != nullptr ? Made->Get() : nullptr;
        if (Badge == nullptr)
        {
            Renderer.DrawPoint3D(Marker.Location, Marker.Color, (Marker.bSelected ? SelectedDotPixels : DotPixels) * Data.Density, Depth);
            continue;
        }
        Renderer.DrawPoint3D(*Badge, Marker.Location, static_cast<float>(BadgeSize), Marker.Color, Depth);
        if (Marker.bSelected && RingTexture.IsValid())
        {
            // The picture keeps its color; the selection shows as an accent ring around it
            Renderer.DrawPoint3D(*RingTexture, Marker.Location, static_cast<float>(BadgeSize), Accent, Depth);
        }
        if (Marker.bSeeThrough && Depth == EDepthTest::Tested)
        {
            Renderer.DrawPoint3D(*Badge, Marker.Location, static_cast<float>(BadgeSize),
                LViewportSceneLibrary::GetSeeThrough(Marker.Color), EDepthTest::OnTop);
        }
    }
}

int32 MViewportTool::MakeBadgeTextures(MRenderer& Renderer)
{
    // Made again when the screen's density changes their size
    const int32 BadgeSize = static_cast<int32>(LMathLibrary::Round(BadgePixels * Data.Density));
    if (BadgeSize == BadgeTextureSize)
    {
        return BadgeSize;
    }
    BadgeTextureSize = BadgeSize;
    const auto MakeTexture = [&Renderer](const FImage& Image)
    {
        TResult<TUniquePtr<ATextureAsset>> Created = Renderer.CreateTexture(Image, "Viewport badge");
        return Created.IsError() ? TUniquePtr<ATextureAsset>() : Created.StealValue();
    };
    RingTexture = MakeTexture(LBadgesLibrary::MakeRing(BadgeSize));
    for (const FEntityKindDesc& Kind : Editor.GetApplication().GetRegistries().GetRegistry<MEntityKindRegistry>().GetAll())
    {
        if (Kind.PaintBadge.IsSet())
        {
            BadgeTextures.Add(Kind.Component, MakeTexture(LBadgesLibrary::MakeBadge(BadgeSize, Kind.PaintBadge)));
        }
    }
    return BadgeSize;
}
