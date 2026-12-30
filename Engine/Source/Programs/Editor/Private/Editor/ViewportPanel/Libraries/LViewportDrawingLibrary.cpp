#include "Editor/ViewportPanel/Libraries/LViewportDrawingLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Sprites/Libraries/LSpriteOrdersLibrary.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FScenePlane.h"

// How strongly the grid's lines show, so they stay behind what the scene holds
static constexpr uint8 GridAlpha = 160;

TArray<FSpriteQuad> LViewportDrawingLibrary::GatherSprites(FViewportData& Data, MEditor& Editor, const TFunction<const ATextureAsset*(FAssetId)>& Find)
{
    TArray<FSpriteQuad> Quads = GatherWorldSprites(Data, Editor, Editor.GetShownWorld(), true, Find);
    Data.DrawnSprites = Quads.Num();
    return Quads;
}

TArray<FSpriteQuad> LViewportDrawingLibrary::GatherDropPreview(FViewportData& Data, MEditor& Editor, const TFunction<const ATextureAsset*(FAssetId)>& Find)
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

TArray<FSpriteQuad> LViewportDrawingLibrary::GatherWorldSprites(FViewportData& Data, MEditor& Editor, MWorld& World, bool bEditWorld, const TFunction<const ATextureAsset*(FAssetId)>& Find)
{
    FViewportPane& Pane = Data.GetPane();
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    TArray<FSpriteQuad> Quads;
    SSpriteSheetsSubsystem& Sheets = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>();
    const bool bByHeight = LSpriteOrdersLibrary::IsByHeight(Editor.GetShownWorld());
    const auto AddSprite = [&Pane, &Editor, &Sheets, &Plane, bEditWorld, bByHeight, &Find, &Quads](FEntity Entity, const CSpriteComponent& Sprite, const CTransformComponent& Transform)
    {
        if (!Sprite.bVisible || (bEditWorld && !Editor.IsPlaying() && Editor.GetMarks().IsHidden(Entity)))
        {
            return;
        }

        const CSpriteComponent Shown = LViewportSceneLibrary::GetShownSprite(Editor, Entity, Sprite);
        const FSpriteShape Shape = Sheets.FindShape(Shown, Transform.World.Scale);
        const FSpritePiece* const Piece = Shape.Piece;
        const TStaticArray<FVector2, 4> PlaneCorners = GetSpriteCorners(Plane, Shape, Transform);
        FSpriteQuad Quad;
        Quad.Entity = Entity;
        Quad.Texture = Shown.Texture.IsValid() && Find.IsSet() ? Find(Shown.Texture) : nullptr;
        Quad.Tint = Sprite.Tint;
        Quad.bLit = Sprite.bLit;
        Quad.OffPlane = Plane.GetDepth(Transform.World.Location);
        Quad.Order = LSpriteOrdersLibrary::Make(Entity, Shown);
        if (bByHeight)
        {
            const FEntity Lead = Quad.Order.Lead;
            const CTransformComponent* const Place = Lead != Entity ? Lead.FindComponent<CTransformComponent>() : nullptr;
            const TStaticArray<FVector2, 4> LeadCorners = Place != nullptr
                ? GetSpriteCorners(Plane, Sheets.FindShape(LViewportSceneLibrary::GetShownSprite(Editor, Lead, Lead.GetComponent<CSpriteComponent>()), Place->World.Scale), *Place)
                : PlaneCorners;
            Quad.Order.Height = (LeadCorners[0].Y + LeadCorners[2].Y) * 0.5f;
        }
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
                Plane.FromPlane(PlaneCorners[Index], Quad.OffPlane), Pane.PictureSize);
            Quad.Corners[Index] = Point.Screen;
            Quad.bBehind = Quad.bBehind || Point.Depth <= 1.0f;
            Quad.Depth += Point.Depth * 0.25f;
        }
        Quads.Add(Quad);
    };
    World.Each<CSpriteComponent, CTransformComponent>(AddSprite);

    // Seen from above or below, they lie as in the game; from the side, the farthest goes first
    const bool bFromAbove = Pane.View.GetPose().View == EEditorView::Top || Pane.View.GetPose().View == EEditorView::Bottom;
    Quads.Sort(
        [bFromAbove](const FSpriteQuad& Left, const FSpriteQuad& Right)
    {
        if (bFromAbove || LMathLibrary::Abs(Left.Depth - Right.Depth) < 0.5f)
        {
            return LSpriteOrdersLibrary::IsDrawnBefore(Left.Order, Right.Order);
        }
        return Left.Depth > Right.Depth;
    });
    return Quads;
}

TStaticArray<FVector2, 4> LViewportDrawingLibrary::GetSpriteCorners(const FScenePlane& Plane, const FSpriteShape& Shape, const CTransformComponent& Transform)
{
    // As the world renderer draws it: the texture's width along the entity's forward axis
    const float Angle = Plane.ToPlaneAngle(Transform.World.Rotation);
    const FVector2 Right = FVector2::FromAngle(Angle);
    const FVector2 Down = FVector2::FromAngle(Angle - LMathLibrary::Pi * 0.5f);
    const FVector2 Center = Plane.ToPlane(Transform.World.Location) + Right * Shape.Middle.X + Down * Shape.Middle.Y;
    const FVector2 U = Right * (Shape.Size.X * 0.5f);
    const FVector2 V = Down * (Shape.Size.Y * 0.5f);
    TStaticArray<FVector2, 4> Corners;
    Corners[0] = Center - U - V;
    Corners[1] = Center + U - V;
    Corners[2] = Center + U + V;
    Corners[3] = Center - U + V;
    return Corners;
}

FRenderGrid LViewportDrawingLibrary::MakeGrid(const FViewportData& Data, MWorld& World, FColor Color)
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

FColor LViewportDrawingLibrary::GetAxisLineColor(const FVector& Direction)
{
    const FVector Size = FVector(LMathLibrary::Abs(Direction.X), LMathLibrary::Abs(Direction.Y), LMathLibrary::Abs(Direction.Z));
    const int32 Index = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
    return LViewportGizmoLibrary::GetAxisColor(Index).WithAlpha(150);
}

FColor LViewportDrawingLibrary::GetBackground(MEditor& Editor, FColor Base)
{
    const FEntity SceneSettings = LSceneLibrary::FindSettings(Editor.GetShownWorld());
    return SceneSettings.IsValid() ? SceneSettings.GetComponent<CSceneSettingsComponent>().Background : Base;
}

FViewportOverlayView LViewportDrawingLibrary::GetMarks(const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint)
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

    // The badge of its kind, such as a light, or a dot on what shows nothing else
    const FEntity Primary = Editor.GetSelection();
    if (Data.bShowIcons)
    {
        const MEntityKindRegistry& Kinds = Editor.GetApplication().GetRegistries().GetRegistry<MEntityKindRegistry>();
        const auto AddMarker = [&Editor, &Marks, &Kinds, Primary, Accent, Faint](FEntity Entity, const CTransformComponent& Transform)
        {
            const FEntityKindDesc* const Kind = Kinds.FindKind(Entity);
            const bool bBadge = Kind != nullptr && Kind->PaintBadge.IsSet();
            if ((!bBadge && Kind != nullptr && Kind->bShows) || Editor.GetMarks().IsHidden(Entity))
            {
                return;
            }
            FOverlayMarker Marker;
            Marker.Location = Transform.World.Location;
            Marker.Badge = bBadge ? Kind : nullptr;
            Marker.bSelected = Editor.IsSelected(Entity);
            Marker.bSeeThrough = bBadge && Entity == Primary;
            Marker.Color = bBadge ? FColor::White() : (Marker.bSelected ? Accent : Faint);
            Marks.Markers.Add(MoveTemp(Marker));
        };
        World.Each<CTransformComponent>(AddMarker);
    }

    // The selected sprites' edges in the accent: a sprite is its own flat outline
    const FScenePlane Plane = FScenePlane::Of(World);
    for (const FEntity Entity : Editor.GetSelectedEntities())
    {
        const CSpriteComponent* const Sprite = Entity.FindComponent<CSpriteComponent>();
        const CTransformComponent* const Transform = Entity.FindComponent<CTransformComponent>();
        if (Sprite == nullptr || Transform == nullptr || Editor.GetMarks().IsHidden(Entity))
        {
            continue;
        }
        const float SpriteDepth = Plane.GetDepth(Transform->World.Location);
        TStaticArray<FVector, 4> Edge;
        const FSpriteShape Shape = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindShape(LViewportSceneLibrary::GetShownSprite(Editor, Entity, *Sprite), Transform->World.Scale);
        const TStaticArray<FVector2, 4> Corners = GetSpriteCorners(Plane, Shape, *Transform);
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Edge[Index] = Plane.FromPlane(Corners[Index], SpriteDepth);
        }
        AddFrame(Marks.Lines, Edge, Accent, 1.5f * Data.Density, true);
    }
    return Marks;
}

FViewportOverlayView LViewportDrawingLibrary::GetOverlay(const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint, FColor Muted)
{
    const FViewportPane& Pane = Data.GetPane();
    ENGINE_TRACE_SCOPE("Editor.Overlay");
    FViewportOverlayView Overlay;

    // The debug drawing's words, just right of their point; its lines and colliders
    if (const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw())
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
    LViewportSceneLibrary::AddSelectionLines(Overlay.Lines, Data, Editor, Accent, Muted);

    // The gizmo of the tool on the selection, with the handle in use lit. A tool that has the left button leaves it no use
    const FEntity Selection = Editor.GetSelection();
    const CTransformComponent* const Transform = Selection.IsValid() ? Selection.FindComponent<CTransformComponent>() : nullptr;
    if (Transform != nullptr && Data.Tool != EViewportTool::Select && Editor.GetViewTool().IsEmpty())
    {
        const FCameraView Camera = Pane.View.GetCameraView();
        const FGizmoFrame Frame = LViewportGizmoLibrary::MakeFrame(Camera, Pane.PictureSize, Transform->World, Data.Space,
            Data.Tool, LViewportGizmoLibrary::HandleLength * Data.Density);
        Overlay.GizmoShapes = LViewportGizmoLibrary::BuildShapes(Frame, Data.Tool, Camera, Pane.PictureSize, Data.Density,
            Data.Drag.Part != EGizmoPart::None ? Data.Drag.Part : Data.Hovered);
    }
    return Overlay;
}

void LViewportDrawingLibrary::AddCameraFrames(FViewportOverlayView& Overlay, const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint)
{
    // In the flat views the frames are always seen; in perspective the scene hides them
    MWorld& World = Editor.GetShownWorld();
    const FScenePlane Plane = FScenePlane::Of(World);
    const bool bOnTop = Data.GetPane().View.GetPose().IsOrthographic();
    const auto AddCamera = [&Overlay, &Data, &Editor, &Plane, bOnTop, Accent, Faint](FEntity Entity, const CCameraComponent& Camera, const CTransformComponent& Transform)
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
        const FVector2 Offsets[] = {FVector2(-HalfWidth, HalfHeight), FVector2(HalfWidth, HalfHeight), FVector2(HalfWidth, -HalfHeight), FVector2(-HalfWidth, -HalfHeight)};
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
    World.Each<CCameraComponent, CTransformComponent>(AddCamera);
}

void LViewportDrawingLibrary::AddFrame(TArray<FDebugShape>& Lines, TArrayView<const FVector> Corners, FColor Color, float Thickness, bool bOnTop)
{
    const int32 First = Lines.Num();
    LDebugLinesLibrary::AddLoop(Lines, Color, Corners, Thickness);
    for (int32 Index = First; Index < Lines.Num(); ++Index)
    {
        Lines[Index].bOnTop = bOnTop;
    }
}

FCameraPoint LViewportDrawingLibrary::ToCanvas(const FViewportData& Data, const FVector& Location)
{
    FCameraPoint Point = Data.GetPane().View.Project(Location, Data.GetPane().PictureSize);
    Point.Screen = Point.Screen / Data.Density;
    return Point;
}
