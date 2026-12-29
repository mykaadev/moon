#include "Editor/OutlineHandles/Libraries/LOutlineHandlesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FComponentType.h"
#include "World/Types/FScenePlane.h"

/** How near the mouse must be to a point and to a side to take it, in pixels */
static constexpr float PointReach = 10.0f;
static constexpr float SideReach = 7.0f;

/** The sides of a point's mark, in pixels */
static constexpr float PointMark = 9.0f;
static constexpr float SelectedMark = 13.0f;

/** The fewest points that an outline keeps: a triangle */
static constexpr int32 FewestPoints = 3;

bool LOutlineHandlesLibrary::HandleInput(FOutlineHandlesData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    const FEntity Entity = Editor.GetSelection();
    if (Entity != Data.Entity || Editor.IsPlaying() || !Editor.GetViewTool().IsEmpty())
    {
        EndDrag(Data, Editor, false);
        Data = FOutlineHandlesData();
        Data.Entity = Entity;
    }
    if (!Entity.IsValid() || Editor.IsPlaying() || !Editor.GetViewTool().IsEmpty())
    {
        return false;
    }
    if (Data.bDragging)
    {
        LUILibrary::HoldShortcut("Esc");
        const bool bCancel = LUILibrary::IsShortcutPressed("Esc", true);
        if (bCancel || !Input.bHeld)
        {
            EndDrag(Data, Editor, bCancel);
            return true;
        }
        UpdateDrag(Data, Input);
        return true;
    }
    Data.Hover = Input.bOver ? FindSpot(Entity, Input) : FOutlineSpot();
    if (Input.bOver && Data.Selected.Type != nullptr)
    {
        // Over the picture, Delete takes the point away, not its entity
        LUILibrary::HoldShortcut("Del");
        if (LUILibrary::IsShortcutPressed("Del"))
        {
            RemoveSelected(Data, Editor);
            return true;
        }
    }
    if (Data.Hover.Type == nullptr || (Data.Hover.bSide && !Input.bCtrl))
    {
        // A plain click on a side selects what is there, as anywhere else
        Data.Hover = FOutlineSpot();
        return false;
    }
    if (Input.bPressed)
    {
        BeginDrag(Data, Editor, Input);
    }
    return true;
}

void LOutlineHandlesLibrary::AddShapes(const FOutlineHandlesData& Data, const IEditorContext& Editor, FColor Color, TArray<FDebugShape>& Out)
{
    // An undo, or another panel, can change the selection after the last look at the mouse
    const FEntity Entity = Editor.GetSelection();
    if (!Entity.IsValid() || Entity != Data.Entity || Editor.IsPlaying())
    {
        return;
    }
    const auto AddPoint = [&](FVector2 Place, bool bLarge, FColor PointColor)
    {
        FDebugShape& Mark = Out.Emplace();
        Mark.Type = EDebugShape::Point3D;
        Mark.From = ToWorld(Entity, Place);
        Mark.Thickness = bLarge ? SelectedMark : PointMark;
        Mark.bOnTop = true;
        Mark.Color = PointColor;
    };
    ForEachOutline(Entity, [&](const FComponentType&, const FPropertyInfo& Property, const TArray<FVector2>& Points)
    {
        for (int32 Index = 0; Index < Points.Num(); ++Index)
        {
            FDebugShape& Line = Out.Emplace();
            Line.Type = EDebugShape::Line3D;
            Line.From = ToWorld(Entity, Points[Index]);
            Line.To = ToWorld(Entity, Points[(Index + 1) % Points.Num()]);
            Line.Thickness = 2.0f;
            Line.bOnTop = true;
            Line.Color = Color;
        }
        for (int32 Index = 0; Index < Points.Num(); ++Index)
        {
            const bool bSelected = Data.Selected.IsPoint(&Property, Index);
            AddPoint(Points[Index], bSelected || Data.Hover.IsPoint(&Property, Index), bSelected ? FColor::White() : Color);
        }
    });
    if (Data.Hover.bSide)
    {
        AddPoint(Data.Hover.Place, true, FColor::White());
    }
}

void LOutlineHandlesLibrary::ForEachOutline(FEntity Entity, const TFunction<void(const FComponentType&, const FPropertyInfo&, const TArray<FVector2>&)>& Visit)
{
    static const TArray<FVector2> Beginning = {FVector2(-50.0f, -50.0f), FVector2(50.0f, -50.0f), FVector2(50.0f, 50.0f), FVector2(-50.0f, 50.0f)};
    for (const FComponentType& Type : Entity.GetWorld()->GetComponentTypes()->GetTypes())
    {
        void* const Component = Type.Find(Entity);
        if (Component == nullptr)
        {
            continue;
        }
        for (const FPropertyInfo& Property : Type.Struct->Properties)
        {
            if (Property.bOutline && Property.bEditable && LReflectionLibrary::IsConditionMet(*Type.Struct, Property, Component))
            {
                const TArray<FVector2>& Points = Property.GetValue<TArray<FVector2>>(Component);
                Visit(Type, Property, Points.IsEmpty() ? Beginning : Points);
            }
        }
    }
}

FOutlineSpot LOutlineHandlesLibrary::FindSpot(FEntity Entity, const FToolViewInput& Input)
{
    FOutlineSpot Point;
    FOutlineSpot Side;
    float NearestPoint = PointReach;
    float NearestSide = SideReach;
    const TOptional<FVector2> Mouse = FindPlace(Entity, Input);
    if (!Mouse.IsSet())
    {
        return Point;
    }
    const auto Compare = [&](FOutlineSpot& Best, float& Nearest, const FOutlineSpot& Spot)
    {
        const float Pixels = Input.GetPixels(ToWorld(Entity, Spot.Place));
        if (Pixels <= Nearest)
        {
            Nearest = Pixels;
            Best = Spot;
        }
    };
    ForEachOutline(Entity, [&](const FComponentType& Type, const FPropertyInfo& Property, const TArray<FVector2>& Points)
    {
        for (int32 Index = 0; Index < Points.Num(); ++Index)
        {
            FOutlineSpot Spot;
            Spot.Type = &Type;
            Spot.Property = &Property;
            Spot.Point = Index;
            Spot.Place = Points[Index];
            Compare(Point, NearestPoint, Spot);
            const FVector2 Way = Points[(Index + 1) % Points.Num()] - Points[Index];
            const float Share = FVector2::DotProduct(*Mouse - Points[Index], Way) / LMathLibrary::Max(FVector2::DotProduct(Way, Way), 1.0e-6f);
            Spot.bSide = true;
            Spot.Place = Points[Index] + Way * LMathLibrary::Clamp(Share, 0.0f, 1.0f);
            Compare(Side, NearestSide, Spot);
        }
    });
    return Point.Type != nullptr ? Point : Side;
}

TOptional<FVector2> LOutlineHandlesLibrary::FindPlace(FEntity Entity, const FToolViewInput& Input)
{
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform Place = Entity.ComputeWorldTransform();
    const float Toward = Plane.GetDepth(Input.RayDirection);
    const float Distance = LMathLibrary::Abs(Toward) > 1.0e-4f ? Plane.GetDepth(Place.Location - Input.RayStart) / Toward : -1.0f;
    if (Distance <= 0.0f)
    {
        return {};
    }
    return (Plane.ToPlane(Input.RayStart + Input.RayDirection * Distance) - Plane.ToPlane(Place.Location)).Rotated(-Plane.ToPlaneAngle(Place.Rotation));
}

FVector LOutlineHandlesLibrary::ToWorld(FEntity Entity, FVector2 Point)
{
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform Place = Entity.ComputeWorldTransform();
    return Plane.FromPlane(Plane.ToPlane(Place.Location) + Point.Rotated(Plane.ToPlaneAngle(Place.Rotation)), Plane.GetDepth(Place.Location));
}

void LOutlineHandlesLibrary::BeginDrag(FOutlineHandlesData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    const TOptional<FVector2> Mouse = FindPlace(Data.Entity, Input);
    if (!Mouse.IsSet())
    {
        return;
    }
    Editor.GetTransactions().Begin(Data.Hover.bSide ? "Add Point" : "Move Point", EChangeSource::Editor);
    Editor.GetTransactions().Modify(Data.Entity);
    Data.Selected = Data.Hover;
    if (Data.Hover.bSide)
    {
        // The new point is moved in the same step
        Data.Selected.bSide = false;
        Data.Selected.Point += 1;
        EditPoints(Data.Entity, Data.Hover)->Insert(Data.Hover.Place, Data.Selected.Point);
    }
    Data.Grip = Data.Selected.Place - *Mouse;
    Data.bDragging = true;
}

void LOutlineHandlesLibrary::UpdateDrag(const FOutlineHandlesData& Data, const FToolViewInput& Input)
{
    const TOptional<FVector2> Mouse = FindPlace(Data.Entity, Input);
    if (!Mouse.IsSet() || (*Mouse + Data.Grip - Data.Selected.Place).Length() < Input.PixelSize)
    {
        return;
    }
    FVector2 Place = *Mouse + Data.Grip;
    if (Input.SnapStep > 0.0f)
    {
        // On the grid of the world, so the corners of two entities meet
        const FScenePlane Plane = FScenePlane::Of(*Data.Entity.GetWorld());
        const FTransform World = Data.Entity.ComputeWorldTransform();
        const FVector2 Shown = Plane.ToPlane(ToWorld(Data.Entity, Place)) / Input.SnapStep;
        const FVector2 Snapped = FVector2(LMathLibrary::Round(Shown.X), LMathLibrary::Round(Shown.Y)) * Input.SnapStep;
        Place = (Snapped - Plane.ToPlane(World.Location)).Rotated(-Plane.ToPlaneAngle(World.Rotation));
    }
    TArray<FVector2>* const Points = EditPoints(Data.Entity, Data.Selected);
    if (Points != nullptr && Points->IsValidIndex(Data.Selected.Point))
    {
        (*Points)[Data.Selected.Point] = Place;
    }
}

void LOutlineHandlesLibrary::EndDrag(FOutlineHandlesData& Data, IEditorContext& Editor, bool bCancel)
{
    if (!Data.bDragging)
    {
        return;
    }
    Data.bDragging = false;
    if (!Editor.GetTransactions().IsOpen())
    {
        return;
    }
    if (bCancel)
    {
        (void)Editor.GetTransactions().Cancel();
        Data.Selected = FOutlineSpot();
        return;
    }

    // A click that moved nothing leaves no step
    Editor.GetTransactions().End();
}

void LOutlineHandlesLibrary::RemoveSelected(FOutlineHandlesData& Data, IEditorContext& Editor)
{
    Editor.GetTransactions().Begin("Delete Point", EChangeSource::Editor);
    Editor.GetTransactions().Modify(Data.Entity);
    TArray<FVector2>* const Points = EditPoints(Data.Entity, Data.Selected);
    if (Points != nullptr && Points->IsValidIndex(Data.Selected.Point) && Points->Num() > FewestPoints)
    {
        Points->RemoveAt(Data.Selected.Point);
    }
    Editor.GetTransactions().End();
    Data.Selected = FOutlineSpot();
    Data.Hover = FOutlineSpot();
}

TArray<FVector2>* LOutlineHandlesLibrary::EditPoints(FEntity Entity, const FOutlineSpot& Spot)
{
    void* const Component = Spot.Type->Find(Entity);
    if (Component == nullptr)
    {
        return nullptr;
    }
    TArray<FVector2>& Points = Spot.Property->GetValue<TArray<FVector2>>(Component);
    if (Points.IsEmpty())
    {
        // The square that was shown becomes its own
        ForEachOutline(Entity, [&](const FComponentType&, const FPropertyInfo& Property, const TArray<FVector2>& Shown)
        {
            if (&Property == Spot.Property)
            {
                Points = Shown;
            }
        });
    }
    Entity.MarkChanged();
    return &Points;
}
