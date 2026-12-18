#include "ViewportPanel/Library/FViewportDrawing.h"

#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "Debug/Library/FDebugLines.h"
#include "Debug/MDebugDraw.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Input/MInput.h"
#include "MEditor.h"
#include "Profiling/MTraceScope.h"
#include "Rendering/MTexture.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Sprites/MSpriteSheets.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "World/FScenePlane.h"

// How strongly the grid's lines show, so they stay behind what the scene holds
static constexpr uint8 GridAlpha = 160;

TArray<FSpriteQuad> FViewportDrawing::GatherSprites(FViewportData& Data, MEditor& Editor, const TFunction<const MTexture*(FAssetId)>& Find)
{
    TArray<FSpriteQuad> Quads = GatherWorldSprites(Data, Editor, Editor.GetShownWorld(), true, Find);
    Data.DrawnSprites = Quads.Num();
    return Quads;
}

TArray<FSpriteQuad> FViewportDrawing::GatherDropPreview(
    FViewportData& Data, MEditor& Editor, const TFunction<const MTexture*(FAssetId)>& Find)
{
    if (!Data.DropPreview.IsValid())
    {
        return {};
    }
    TArray<FSpriteQuad> Quads = GatherWorldSprites(Data, Editor, *Data.DropPreview, false, Find);
    for (FSpriteQuad& Quad : Quads)
    {
        Quad.Tint.A = static_cast<uint8>(Quad.Tint.A * 3 / 5);
    }
    return Quads;
}

TArray<FSpriteQuad> FViewportDrawing::GatherWorldSprites(FViewportData& Data, MEditor& Editor, MWorld& World,
    bool bEditWorld, const TFunction<const MTexture*(FAssetId)>& Find)
{
    FViewportPane& Pane = Data.GetPane();
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    TArray<FSpriteQuad> Quads;
    const auto AddSprite = [&Pane, &Editor, &Plane, bEditWorld, &Find, &Quads](
                               MEntity Entity, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
    {
        if (!Sprite.bVisible || (bEditWorld && !Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
        {
            return;
        }

        // In the edit world, a flipbook plays on the drawn sprite only
        FAssetId Texture = Sprite.Texture;
        const FString* PieceName = &Sprite.Piece;
        if (const FFlipbookComponent* const Player = Editor.IsPlaying() ? nullptr : Entity.FindComponent<FFlipbookComponent>();
            Player != nullptr && Player->Flipbook.IsValid())
        {
            if (const FFlipbook* const Flipbook = Editor.GetApplication().GetSubsystem<MFlipbookLibrary>().FindFlipbook(Player->Flipbook))
            {
                const float Seconds = Player->Time
                    + (Player->bPlaying ? static_cast<float>(Editor.GetApplication().GetRunSeconds()) * Player->Speed
                                        : 0.0f);
                if (const int32 Frame = FFlipbooks::GetFrameAt(*Flipbook, Seconds); Frame != IndexNone)
                {
                    Texture = Flipbook->Texture;
                    PieceName = &Flipbook->Frames[Frame].Piece;
                }
            }
        }
        const FSpritePiece* const Piece = Editor.GetApplication().GetSubsystem<MSpriteSheets>().FindPiece(Texture, *PieceName);
        const TStaticArray<FVector2, 4> PlaneCorners = GetSpriteCorners(Plane, Sprite, Transform, Piece);
        FSpriteQuad Quad;
        Quad.Entity = Entity;
        Quad.Texture = Texture.IsValid() && Find.IsSet() ? Find(Texture) : nullptr;
        Quad.Tint = Sprite.Tint;
        Quad.DrawOrder = Sprite.DrawOrder;
        if (Quad.Texture != nullptr && Piece != nullptr)
        {
            const FVector2 Whole = Quad.Texture->GetSize();
            Quad.TexelMin = FVector2(Piece->Position.X / Whole.X, Piece->Position.Y / Whole.Y);
            Quad.TexelMax = FVector2((Piece->Position.X + Piece->Size.X) / Whole.X, (Piece->Position.Y + Piece->Size.Y) / Whole.Y);
        }
        if (!Entity.IsActive())
        {
            // An entity that is off shows faintly in the editor, so it can still be found
            Quad.Tint.A = static_cast<uint8>(Quad.Tint.A / 4);
        }
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const FCameraPoint Point = Pane.View.Project(
                Plane.FromPlane(PlaneCorners[Index], Plane.GetDepth(Transform.World.Location)), Pane.PictureSize);
            Quad.Corners[Index] = Point.Screen;
            Quad.bBehind = Quad.bBehind || Point.Depth <= 1.0f;
            Quad.Depth += Point.Depth * 0.25f;
        }
        Quads.Add(Quad);
    };
    World.Each<FSpriteComponent, FTransformComponent>(AddSprite);

    // Seen from above or below, the draw order decides; from the side, the farthest goes first
    const bool bFromAbove = Pane.View.GetPose().View == EEditorView::Top || Pane.View.GetPose().View == EEditorView::Bottom;
    Quads.Sort(
        [bFromAbove](const FSpriteQuad& Left, const FSpriteQuad& Right)
    {
        if (bFromAbove || FMath::Abs(Left.Depth - Right.Depth) < 0.5f)
        {
            return Left.DrawOrder != Right.DrawOrder ? Left.DrawOrder < Right.DrawOrder
                                                     : Left.Entity.GetNumber() < Right.Entity.GetNumber();
        }
        return Left.Depth > Right.Depth;
    });
    return Quads;
}

TStaticArray<FVector2, 4> FViewportDrawing::GetSpriteCorners(
    const FScenePlane& Plane, const FSpriteComponent& Sprite, const FTransformComponent& Transform, const FSpritePiece* Piece)
{
    // As the world renderer draws it: the texture's width along the entity's forward axis
    const float Angle = Plane.ToPlaneAngle(Transform.World.Rotation);
    const FVector2 Right = FVector2::FromAngle(Angle);
    const FVector2 Down = FVector2::FromAngle(Angle - FMath::Pi * 0.5f);
    const FVector2 Size = FVector2(Sprite.Size.X * Transform.World.Scale.X, Sprite.Size.Y * Transform.World.Scale.Y);
    const FVector2 Offset = MSpriteSheets::GetOffset(Piece, Size);
    const FVector2 Center = Plane.ToPlane(Transform.World.Location) + Right * Offset.X + Down * Offset.Y;
    const FVector2 U = Right * (Size.X * 0.5f);
    const FVector2 V = Down * (Size.Y * 0.5f);
    TStaticArray<FVector2, 4> Corners;
    Corners[0] = Center - U - V;
    Corners[1] = Center + U - V;
    Corners[2] = Center + U + V;
    Corners[3] = Center - U + V;
    return Corners;
}

FRenderGrid FViewportDrawing::MakeGrid(const FViewportData& Data, MWorld& World, FColor Color)
{
    // The world's true origin, seen from this world, which moves its own
    const FEditorViewPose& Pose = Data.GetPane().View.GetPose();
    const FScenePlane Plane = FScenePlane::Of(World);
    FRenderGrid Grid;
    Grid.Origin = FDoubleVector() - World.GetOrigin();
    Grid.AxisX = Plane.FromPlane(FVector2(1.0f, 0.0f), 0.0f);
    Grid.AxisY = Plane.FromPlane(FVector2(0.0f, 1.0f), 0.0f);
    Grid.Color = Color.WithAlpha(GridAlpha);
    Grid.Scale = Data.Density;
    if (Pose.IsOrthographic())
    {
        // Moved along the view to the far end of what it sees, so everything draws over it
        const FVector Forward = Pose.GetForward();
        const FVector ToEye = (FDoubleVector::From(Pose.GetEye()) - Grid.Origin).ToVector();
        const float Ahead = FVector::DotProduct(ToEye, Forward) + FCameraView::OrthographicDepth * 0.99f;
        Grid.Origin += FDoubleVector::From(Forward * Ahead);
        Grid.AxisX = Pose.GetRight();
        Grid.AxisY = Pose.GetUp();
    }
    Grid.ColorX = GetAxisLineColor(Grid.AxisX);
    Grid.ColorY = GetAxisLineColor(Grid.AxisY);
    return Grid;
}

FColor FViewportDrawing::GetAxisLineColor(const FVector& Direction)
{
    const FVector Size = FVector(FMath::Abs(Direction.X), FMath::Abs(Direction.Y), FMath::Abs(Direction.Z));
    const int32 Index = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
    return FViewportGizmo::GetAxisColor(Index).WithAlpha(150);
}

FColor FViewportDrawing::GetBackground(MEditor& Editor, FColor Base)
{
    const MEntity SceneSettings = FScene::FindSettings(Editor.GetShownWorld());
    return SceneSettings.IsValid() ? SceneSettings.GetComponent<FSceneSettingsComponent>().Background : Base;
}

bool FViewportDrawing::GetPlaySelection(const FViewportData& Data, MEditor& Editor, FVector2& OutPlace, float& OutRadius)
{
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    const MEntity Selected = Editor.GetSelection();
    if (!Selected.IsValid() || !Selected.HasComponent<FTransformComponent>() || !Data.PlayView.IsSet() || !Data.PlayView.GetValue().bOrthographic)
    {
        return false;
    }
    OutPlace = Plane.ToPlane(Selected.GetComponent<FTransformComponent>().World.Location);
    OutRadius = 9.0f / Data.PlayView.GetValue().PixelsPerCentimeter;
    return true;
}

FViewportOverlayView FViewportDrawing::GetMarks(const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint)
{
    ENGINE_TRACE_SCOPE("Editor.Marks");
    MWorld& World = Editor.GetShownWorld();
    FViewportOverlayView Marks;

    // A prefab's origin: where an instance's place is, which the prefab's root sits on
    if (Data.bShowPivot && !Editor.IsPlaying() && Editor.GetActiveFile().IsPrefab())
    {
        FOverlayMarker Pivot;
        Pivot.bSelected = true;
        Pivot.bOnTop = true;
        Pivot.Color = Accent;
        Marks.Markers.Add(MoveTemp(Pivot));
    }

    // A badge on every light and camera and a dot on what shows nothing else
    const MEntity Primary = Editor.GetSelection();
    if (Data.bShowIcons)
    {
        const auto AddMarker = [&Editor, &Marks, Primary, Accent, Faint](MEntity Entity, const FTransformComponent& Transform)
        {
            const TOptional<EBadgePicture> Badge = FViewportScene::GetBadge(Entity);
            if ((!Badge.IsSet() && !FViewportScene::NeedsDot(Entity)) || Editor.IsHiddenInEditor(Entity))
            {
                return;
            }
            FOverlayMarker Marker;
            Marker.Location = Transform.World.Location;
            Marker.Badge = Badge;
            Marker.bSelected = Editor.IsSelected(Entity);
            Marker.bSeeThrough = Badge.IsSet() && Entity == Primary;
            Marker.Color = Badge.IsSet() ? FColor::White() : (Marker.bSelected ? Accent : Faint);
            Marks.Markers.Add(MoveTemp(Marker));
        };
        World.Each<FTransformComponent>(AddMarker);
    }

    // The selected sprites' edges in the accent: a sprite is its own flat outline
    const FScenePlane Plane = FScenePlane::Of(World);
    for (const MEntity Entity : Editor.GetSelectedEntities())
    {
        const FSpriteComponent* const Sprite = Entity.FindComponent<FSpriteComponent>();
        const FTransformComponent* const Transform = Entity.FindComponent<FTransformComponent>();
        if (Sprite == nullptr || Transform == nullptr || Editor.IsHiddenInEditor(Entity))
        {
            continue;
        }
        const float SpriteDepth = Plane.GetDepth(Transform->World.Location);
        TStaticArray<FVector, 4> Edge;
        const FSpritePiece* const Piece = Editor.GetApplication().GetSubsystem<MSpriteSheets>().FindPiece(Sprite->Texture, Sprite->Piece);
        const TStaticArray<FVector2, 4> Corners = GetSpriteCorners(Plane, *Sprite, *Transform, Piece);
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Edge[Index] = Plane.FromPlane(Corners[Index], SpriteDepth);
        }
        AddFrame(Marks.Lines, Edge, Accent, 1.5f * Data.Density, true);
    }
    return Marks;
}

FViewportOverlayView FViewportDrawing::GetOverlay(
    const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint, FColor Muted)
{
    const FViewportPane& Pane = Data.GetPane();
    ENGINE_TRACE_SCOPE("Editor.Overlay");
    FViewportOverlayView Overlay;

    // The debug drawing's words, just right of their point; its lines and colliders
    if (const MDebugDraw* const Debug = Editor.GetDebugDraw())
    {
        for (const FDebugShape& Shape : Debug->GetShapes())
        {
            if (Shape.Type != EDebugShape::Text)
            {
                continue;
            }
            const FCameraPoint At = ToCanvas(Data, Shape.From);
            if (At.Depth > 0.0f)
            {
                FOverlayText Words;
                Words.Position = At.Screen;
                Words.Text = Shape.Text;
                Words.Color = Shape.Color;
                Overlay.Texts.Add(MoveTemp(Words));
            }
        }
    }

    // The prefab's pivot says what it is
    if (Data.bShowPivot && !Editor.IsPlaying() && Editor.GetActiveFile().IsPrefab())
    {
        FOverlayText Pivot;
        Pivot.Position = ToCanvas(Data, FVector()).Screen + FVector2(9.0f * Data.Density, 2.0f * Data.Density);
        Pivot.Text = "pivot";
        Pivot.Color = Faint;
        Overlay.Texts.Add(MoveTemp(Pivot));
    }

    // Camera frames on the plane, with the camera's name and the size it shows
    if (Data.bShowCameraFrames)
    {
        AddCameraFrames(Overlay, Data, Editor, Accent, Faint);
    }

    // What the selection shows in 3D: a camera's frustum, a sun's direction, a mesh's box
    FViewportScene::AddSelectionLines(Overlay.Lines, Data, Editor, Accent, Muted);

    // The gizmo of the tool on the selection, with the handle in use lit
    const MEntity Selection = Editor.GetSelection();
    const FTransformComponent* const Transform = Selection.IsValid() ? Selection.FindComponent<FTransformComponent>() : nullptr;
    if (Transform != nullptr && Data.Tool != EViewportTool::Select)
    {
        const FCameraView Camera = Pane.View.GetCameraView();
        const FGizmoFrame Frame = FViewportGizmo::MakeFrame(Camera, Pane.PictureSize, Transform->World, Data.Space,
            Data.Tool, FViewportGizmo::HandleLength * Data.Density);
        Overlay.GizmoShapes = FViewportGizmo::BuildShapes(Frame, Data.Tool, Camera, Pane.PictureSize, Data.Density,
            Data.Drag.Part != EGizmoPart::None ? Data.Drag.Part : Data.Hovered);
    }
    return Overlay;
}

FStringView FViewportDrawing::GetBanner(MEditor& Editor)
{
    if (Editor.IsEjected() && Editor.IsPaused())
    {
        return "View freed and paused \xC2\xB7 F8 returns to the game";
    }
    if (Editor.IsEjected())
    {
        return "View freed \xC2\xB7 the game runs without its controls \xC2\xB7 F8 returns to the game";
    }
    if (Editor.IsPaused())
    {
        return "Paused \xC2\xB7 step one frame at a time";
    }
    if (Editor.IsSimulatingPrefab())
    {
        return "Simulating the prefab \xC2\xB7 Stop offers to keep what you change";
    }
    if (Editor.GetApplication().GetSubsystem<MInput>().IsMouseFreed())
    {
        return "Mouse freed \xC2\xB7 click the game to give it back";
    }
    return "Playing in editor \xC2\xB7 Esc stops \xC2\xB7 Shift F1 frees the mouse";
}

FPlayOverlayView FViewportDrawing::GetPlayOverlay(const FViewportData& Data, MEditor& Editor)
{
    MApplication& Application = Editor.GetApplication();
    const float FrameRate = Application.GetFrameRate();
    FPlayOverlayView View;
    View.Banner = FString(GetBanner(Editor));
    View.Stats = {
        FString::Format("fps       {}",
            Editor.IsPaused() || FrameRate <= 0.0f ? FString("\xE2\x80\x94") : FString::Format("{:.0f}", FrameRate)),
        FString::Format("fixed     {:.0f} Hz", 1.0f / Application.GetFixedDeltaTime()),
        FString::Format("speed     {}\xC3\x97", Application.GetTimeScale()),
        FString::Format("frame     {}", Application.GetFrameCount()),
        FString::Format("entities  {}", Editor.GetShownWorld().GetEntityCount()),
        FString::Format("sprites   {}", Data.DrawnSprites),
    };
    return View;
}

void FViewportDrawing::AddCameraFrames(
    FViewportOverlayView& Overlay, const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint)
{
    // In the flat views the frames are always seen; in perspective the scene hides them
    MWorld& World = Editor.GetShownWorld();
    const FScenePlane Plane = FScenePlane::Of(World);
    const bool bOnTop = Data.GetPane().View.GetPose().IsOrthographic();
    const auto AddCamera = [&Overlay, &Data, &Editor, &Plane, bOnTop, Accent, Faint](
                               MEntity Entity, const FCameraComponent& Camera, const FTransformComponent& Transform)
    {
        // A camera with perspective shows its frustum when selected instead
        if (Camera.Projection == ECameraProjection::Perspective)
        {
            return;
        }
        const float HalfHeight = Camera.ViewSize * 0.5f;
        const float HalfWidth = HalfHeight * 16.0f / 9.0f;
        const FVector2 Center = Plane.ToPlane(Transform.World.Location);
        const float CameraDepth = Plane.GetDepth(Transform.World.Location);
        const FVector2 Offsets[] = {FVector2(-HalfWidth, HalfHeight), FVector2(HalfWidth, HalfHeight),
            FVector2(HalfWidth, -HalfHeight), FVector2(-HalfWidth, -HalfHeight)};
        const FColor Color = Editor.IsSelected(Entity) ? Accent : Faint.WithAlpha(150);
        TStaticArray<FVector, 4> Corners;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Corners[Index] = Plane.FromPlane(Center + Offsets[Index], CameraDepth);
        }
        AddFrame(Overlay.Lines, Corners, Color, Data.Density, bOnTop);

        FOverlayText Label;
        Label.Position = ToCanvas(Data, Corners[0]).Screen;
        Label.Text = FString::Format("{} \xC2\xB7 {:.0f} \xC3\x97 {:.0f}", Entity.GetName(), HalfWidth * 2.0f, HalfHeight * 2.0f);
        Label.Color = Color;
        Overlay.Texts.Add(MoveTemp(Label));
    };
    World.Each<FCameraComponent, FTransformComponent>(AddCamera);
}

void FViewportDrawing::AddFrame(
    TArray<FDebugShape>& Lines, TArrayView<const FVector> Corners, FColor Color, float Thickness, bool bOnTop)
{
    const int32 First = Lines.Num();
    FDebugLines::AddLoop(Lines, Color, Corners, Thickness);
    for (int32 Index = First; Index < Lines.Num(); ++Index)
    {
        Lines[Index].bOnTop = bOnTop;
    }
}

FCameraPoint FViewportDrawing::ToCanvas(const FViewportData& Data, const FVector& Location)
{
    FCameraPoint Point = Data.GetPane().View.Project(Location, Data.GetPane().PictureSize);
    Point.Screen = Point.Screen / Data.Density;
    return Point;
}
