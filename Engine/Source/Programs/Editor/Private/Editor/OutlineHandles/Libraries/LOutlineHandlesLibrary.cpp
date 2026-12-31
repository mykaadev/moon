#include "Editor/OutlineHandles/Libraries/LOutlineHandlesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/OutlineHandles/Objects/MOutlineDrag.h"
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
        Data = FOutlineHandlesData();
        Data.Entity = Entity;
    }
    if (!Entity.IsValid() || Editor.IsPlaying() || !Editor.GetViewTool().IsEmpty())
    {
        return false;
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
        Editor.BeginDrag(Data.Hover.bSide ? "Add Point" : "Move Point", MakeUnique<MOutlineDrag>(Data, Editor));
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
            const FVector2 Next = Points[(Index + 1) % Points.Num()];
            Spot.bSide = true;
            Spot.Place = Points[Index] + (Next - Points[Index]) * Input.FindNearest(ToWorld(Entity, Points[Index]), ToWorld(Entity, Next));
            Compare(Side, NearestSide, Spot);
        }
    });
    return Point.Type != nullptr ? Point : Side;
}

TOptional<FVector2> LOutlineHandlesLibrary::FindPlace(FEntity Entity, const FToolViewInput& Input)
{
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform Place = Entity.ComputeWorldTransform();
    const TOptional<FVector> Mouse = Input.FindOnPlane(Place.Location, Plane.FromPlane(FVector2(), 1.0f));
    return Mouse.IsSet() ? (Plane.ToPlane(*Mouse) - Plane.ToPlane(Place.Location)).Rotated(-Plane.ToPlaneAngle(Place.Rotation)) : TOptional<FVector2>();
}

FVector LOutlineHandlesLibrary::ToWorld(FEntity Entity, FVector2 Point)
{
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform Place = Entity.ComputeWorldTransform();
    return Plane.FromPlane(Plane.ToPlane(Place.Location) + Point.Rotated(Plane.ToPlaneAngle(Place.Rotation)), Plane.GetDepth(Place.Location));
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
