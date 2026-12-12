#include "ViewportPanel/Library/FViewportDrawing.h"

#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "MEditor.h"
#include "Profiling/MTraceScope.h"
#include "Rendering/MTexture.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "World/FScenePlane.h"

// How many lines of the finer grid lie on each side of the eye's foot in perspective
static constexpr int32 GridLinesEachSide = 40;

// The most steps any grid level takes
static constexpr int64 MaxGridSteps = 2000;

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
        const TStaticArray<FVector2, 4> PlaneCorners = GetSpriteCorners(Plane, Sprite, Transform);
        // In the edit world, a flipbook plays on the drawn sprite only; the world keeps its authored frame
        FAssetId Texture = Sprite.Texture;
        FVector2 RegionPosition = Sprite.RegionPosition;
        FVector2 RegionSize = Sprite.RegionSize;
        if (const FFlipbookComponent* const Player = Editor.IsPlaying() ? nullptr : Entity.FindComponent<FFlipbookComponent>();
            Player != nullptr && Player->Flipbook.IsValid())
        {
            if (const FFlipbook* const Flipbook = Editor.GetApplication().GetSubsystem<MFlipbookLibrary>().FindFlipbook(Player->Flipbook))
            {
                const float Seconds = Player->Time
                    + (Player->bPlaying ? static_cast<float>(Editor.GetApplication().GetRunSeconds()) * Player->Speed
                                        : 0.0f);
                Texture = Flipbook->Texture;
                RegionPosition = FFlipbooks::GetFramePosition(*Flipbook, FFlipbooks::GetFrameAt(*Flipbook, Seconds));
                RegionSize = Flipbook->FrameSize;
            }
        }
        FSpriteQuad Quad{.Entity = Entity,
            .Texture = Texture.IsValid() && Find.IsSet() ? Find(Texture) : nullptr,
            .Tint = Sprite.Tint,
            .DrawOrder = Sprite.DrawOrder};
        if (Quad.Texture != nullptr && RegionSize.X > 0.0f && RegionSize.Y > 0.0f)
        {
            // A region shows part of the texture, as a flipbook frame does
            const FVector2 Whole = Quad.Texture->GetSize();
            Quad.TexelMin = {RegionPosition.X / Whole.X, RegionPosition.Y / Whole.Y};
            Quad.TexelMax = {(RegionPosition.X + RegionSize.X) / Whole.X, (RegionPosition.Y + RegionSize.Y) / Whole.Y};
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
    const FScenePlane& Plane, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
{
    // As the world renderer draws it: the texture's width along the entity's forward axis
    const FVector2 Center = Plane.ToPlane(Transform.World.Location);
    const float Angle = Plane.ToPlaneAngle(Transform.World.Rotation);
    const FVector2 U = FVector2::FromAngle(Angle) * (Sprite.Size.X * Transform.World.Scale.X * 0.5f);
    const FVector2 V = FVector2::FromAngle(Angle - FMath::Pi * 0.5f) * (Sprite.Size.Y * Transform.World.Scale.Y * 0.5f);
    TStaticArray<FVector2, 4> Corners;
    Corners[0] = Center - U - V;
    Corners[1] = Center + U - V;
    Corners[2] = Center + U + V;
    Corners[3] = Center - U + V;
    return Corners;
}

TArray<FDebugShape> FViewportDrawing::GetGridLines(const FViewportData& Data, const FScenePlane& Plane, FColor LineColor)
{
    const FViewportPane& Pane = Data.GetPane();
    TArray<FDebugShape> Lines;
    const FEditorViewPose& Pose = Pane.View.GetPose();
    float Fade = 0.0f;
    if (Pose.IsOrthographic())
    {
        // The view's own plane at the far end of what it sees, so everything draws over it, spaced by how much of the
        // world the picture shows
        const FVector Right = Pose.GetRight();
        const FVector Up = Pose.GetUp();
        const float PerCentimeter = FMath::Max(Pose.PixelsPerCentimeter, 1.0e-6f);
        const FVector2 Half{Pane.PictureSize.X * 0.5f / PerCentimeter, Pane.PictureSize.Y * 0.5f / PerCentimeter};
        const FVector2 Center{FVector::DotProduct(Pose.Target, Right), FVector::DotProduct(Pose.Target, Up)};
        const FVector Origin = Pose.GetEye() + Pose.GetForward() * (FCameraView::OrthographicDepth * 0.99f)
            - Right * Center.X - Up * Center.Y;
        const float Spacing = GetGridSpacing(Half.Y, Fade);
        AddGridLevel(Lines, Origin, Right, Up, Center, Half, Spacing, true,
            LineColor.WithAlpha(static_cast<uint8>(static_cast<float>(LineColor.A) * Fade)), Data.Density);
        AddGridLevel(Lines, Origin, Right, Up, Center, Half, Spacing * 10.0f, false, LineColor, Data.Density);
        return Lines;
    }

    // In perspective, the scene's plane around the eye's foot, spaced by the eye's height above it
    const FVector Eye = Pose.GetEye();
    const FVector Origin = Plane.FromPlane(FVector2::Zero(), 0.0f);
    const FVector AxisX = Plane.FromPlane({1.0f, 0.0f}, 0.0f) - Origin;
    const FVector AxisY = Plane.FromPlane({0.0f, 1.0f}, 0.0f) - Origin;
    const FVector2 Foot = Plane.ToPlane(Eye);
    const float Spacing = GetGridSpacing(FMath::Abs(Plane.GetDepth(Eye)), Fade);
    const float Reach = Spacing * static_cast<float>(GridLinesEachSide);
    AddGridLevel(Lines, Origin, AxisX, AxisY, Foot, {Reach, Reach}, Spacing, true,
        LineColor.WithAlpha(static_cast<uint8>(static_cast<float>(LineColor.A) * Fade)), Data.Density);
    AddGridLevel(Lines, Origin, AxisX, AxisY, Foot, {Reach * 10.0f, Reach * 10.0f}, Spacing * 10.0f, false, LineColor, Data.Density);
    return Lines;
}

float FViewportDrawing::GetGridSpacing(float Height, float& OutFade)
{
    // A tenth of the power of ten at or below the height; it fades out as the height nears the next power
    const float Level = static_cast<float>(FMath::Log10(static_cast<double>(FMath::Max(Height, 10.0f))));
    const float Whole = FMath::Floor(Level);
    OutFade = 1.0f - (Level - Whole);
    return FMath::Pow(10.0f, Whole - 1.0f);
}

void FViewportDrawing::AddGridLevel(TArray<FDebugShape>& Lines, const FVector& Origin, const FVector& AxisX,
    const FVector& AxisY, FVector2 Center, FVector2 Reach, float Spacing, bool bSkipTenths, FColor Color,
    float Thickness)
{
    if (Color.A == 0 || Spacing <= 0.0f)
    {
        return;
    }
    for (int32 Axis = 0; Axis < 2; ++Axis)
    {
        // Lines where one coordinate is a whole step, running along the other; a line through the origin takes its axis's color
        const FVector Across = Axis == 0 ? AxisX : AxisY;
        const FVector Along = Axis == 0 ? AxisY : AxisX;
        const float Middle = Axis == 0 ? Center.X : Center.Y;
        const float Width = Axis == 0 ? Reach.X : Reach.Y;
        const float OtherMiddle = Axis == 0 ? Center.Y : Center.X;
        const float OtherWidth = Axis == 0 ? Reach.Y : Reach.X;
        const int64 First = static_cast<int64>(FMath::Floor((Middle - Width) / Spacing));
        const int64 Last = FMath::Min(static_cast<int64>(FMath::Floor((Middle + Width) / Spacing)) + 1, First + MaxGridSteps);
        for (int64 Step = First; Step <= Last; ++Step)
        {
            if (bSkipTenths && Step % 10 == 0)
            {
                continue;
            }
            const FVector Base = Origin + Across * (static_cast<float>(Step) * Spacing);
            const FColor LineColor = Step == 0 ? GetAxisLineColor(Along) : Color;
            Lines.Add({.Type = EDebugShape::Line3D,
                .From = Base + Along * (OtherMiddle - OtherWidth),
                .To = Base + Along * (OtherMiddle + OtherWidth),
                .Thickness = Thickness,
                .Color = LineColor});
        }
    }
}

FColor FViewportDrawing::GetAxisLineColor(const FVector& Direction)
{
    const FVector Size{FMath::Abs(Direction.X), FMath::Abs(Direction.Y), FMath::Abs(Direction.Z)};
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
        Marks.Markers.Add({.Location = FVector{}, .bSelected = true, .bOnTop = true, .Color = Accent});
    }

    // A badge on every light and camera, and a dot on what shows nothing else; whether the editor
    // hides it is asked only of what is marked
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
            const bool bSelected = Editor.IsSelected(Entity);
            const FColor Color = Badge.IsSet() ? FColor::White() : (bSelected ? Accent : Faint);
            Marks.Markers.Add({.Location = Transform.World.Location,
                .Badge = Badge,
                .bSelected = bSelected,
                .bSeeThrough = Badge.IsSet() && Entity == Primary,
                .Color = Color});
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
        const TStaticArray<FVector2, 4> Corners = GetSpriteCorners(Plane, *Sprite, *Transform);
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Marks.Lines.Add({
                .Type = EDebugShape::Line3D,
                .From = Plane.FromPlane(Corners[Index], SpriteDepth),
                .To = Plane.FromPlane(Corners[(Index + 1) % 4], SpriteDepth),
                .Thickness = 1.5f * Data.Density,
                .bOnTop = true,
                .Color = Accent,
            });
        }
    }
    return Marks;
}

FViewportOverlayView FViewportDrawing::GetOverlay(
    const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint, FColor GridColor, FColor Muted)
{
    const FViewportPane& Pane = Data.GetPane();
    ENGINE_TRACE_SCOPE("Editor.Overlay");
    FViewportOverlayView Overlay;
    if (Data.bShowGrid)
    {
        Overlay.Lines = GetGridLines(Data, FScenePlane::Of(Editor.GetShownWorld()), GridColor);
    }

    // The debug drawing's words, just right of their point; its lines and the colliders the renderer draws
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
                Overlay.Texts.Add({.Position = At.Screen, .Text = Shape.Text, .Color = Shape.Color});
            }
        }
    }

    // The prefab's pivot says what it is
    if (Data.bShowPivot && !Editor.IsPlaying() && Editor.GetActiveFile().IsPrefab())
    {
        Overlay.Texts.Add(
            {.Position = ToCanvas(Data, FVector{}).Screen + FVector2{9.0f * Data.Density, 2.0f * Data.Density},
                .Text = "pivot",
                .Color = Faint});
    }

    // Camera frames on the plane, with the camera's name and the size it shows
    if (Data.bShowCameraFrames)
    {
        AddCameraFrames(Overlay, Data, Editor, Accent, Faint);
    }

    // What the selection shows in 3D: a camera's frustum, a sun's direction, a mesh's box with Bounds shown
    FViewportScene::AddSelectionLines(Overlay.Lines, Data, Editor, Accent, Muted);

    // The gizmo of the tool on the selection: arrows, rings, or boxes, with the handle under the mouse or dragged lit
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
        return "Ejected and paused \xC2\xB7 F8 gives the game its view and controls";
    }
    if (Editor.IsEjected())
    {
        return "Ejected \xC2\xB7 the game runs without its controls \xC2\xB7 F8 gives them back";
    }
    if (Editor.IsPaused())
    {
        return "Paused \xC2\xB7 step one frame at a time";
    }
    if (Editor.IsSimulatingPrefab())
    {
        return "Simulating the prefab \xC2\xB7 changes are discarded on Stop";
    }
    return "Playing in editor \xC2\xB7 changes are discarded on Stop";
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
    const auto AddFrame = [&Overlay, &Data, &Editor, &Plane, bOnTop, Accent, Faint](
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
        const FVector2 Offsets[] = {{-HalfWidth, HalfHeight}, {HalfWidth, HalfHeight}, {HalfWidth, -HalfHeight}, {-HalfWidth, -HalfHeight}};
        const FColor Color = Editor.IsSelected(Entity) ? Accent : Faint.WithAlpha(150);
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Overlay.Lines.Add({
                .Type = EDebugShape::Line3D,
                .From = Plane.FromPlane(Center + Offsets[Index], CameraDepth),
                .To = Plane.FromPlane(Center + Offsets[(Index + 1) % 4], CameraDepth),
                .Thickness = Data.Density,
                .bOnTop = bOnTop,
                .Color = Color,
            });
        }
        Overlay.Texts.Add({
            .Position = ToCanvas(Data, Plane.FromPlane(Center + Offsets[0], CameraDepth)).Screen,
            .Text = FString::Format("{} \xC2\xB7 {:.0f} \xC3\x97 {:.0f}", Entity.GetName(), HalfWidth * 2.0f, HalfHeight * 2.0f),
            .Color = Color,
        });
    };
    World.Each<FCameraComponent, FTransformComponent>(AddFrame);
}

FCameraPoint FViewportDrawing::ToCanvas(const FViewportData& Data, const FVector& Location)
{
    FCameraPoint Point = Data.GetPane().View.Project(Location, Data.GetPane().PictureSize);
    Point.Screen = Point.Screen / Data.Density;
    return Point;
}
