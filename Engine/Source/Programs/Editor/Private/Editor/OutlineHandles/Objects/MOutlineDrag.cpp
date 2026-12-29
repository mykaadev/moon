#include "Editor/OutlineHandles/Objects/MOutlineDrag.h"

#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Editor/OutlineHandles/Libraries/LOutlineHandlesLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

MOutlineDrag::MOutlineDrag(FOutlineHandlesData& InData, IEditorContext& InEditor)
    : Data(InData), Editor(InEditor), Entity(InData.Entity), Taken(InData.Hover)
{
    Data.Selected = Taken;
    if (Taken.bSide)
    {
        // The new point comes after the one that the side starts at
        Data.Selected.bSide = false;
        Data.Selected.Point += 1;
    }
}

void MOutlineDrag::Move(const FToolViewInput& Input)
{
    const TOptional<FVector2> Mouse = Entity.IsValid() ? LOutlineHandlesLibrary::FindPlace(Entity, Input) : TOptional<FVector2>();
    if (!Mouse.IsSet())
    {
        return;
    }
    if (!Grip.IsSet())
    {
        Grip = Taken.Place - *Mouse;
    }
    FVector2 Place = *Mouse + *Grip;
    if (!bChanged)
    {
        if (!Taken.bSide && (Place - Taken.Place).Length() < Input.PixelSize)
        {
            return;
        }
        Editor.GetTransactions().Modify(Entity);
        bChanged = true;
        if (TArray<FVector2>* const Points = Taken.bSide ? LOutlineHandlesLibrary::EditPoints(Entity, Taken) : nullptr)
        {
            Points->Insert(Taken.Place, Data.Selected.Point);
        }
    }
    if (Input.SnapStep > 0.0f)
    {
        // On the grid of the world, so the corners of two entities meet
        const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
        const FTransform World = Entity.ComputeWorldTransform();
        const FVector2 Shown = Plane.ToPlane(LOutlineHandlesLibrary::ToWorld(Entity, Place)) / Input.SnapStep;
        const FVector2 Snapped = FVector2(LMathLibrary::Round(Shown.X), LMathLibrary::Round(Shown.Y)) * Input.SnapStep;
        Place = (Snapped - Plane.ToPlane(World.Location)).Rotated(-Plane.ToPlaneAngle(World.Rotation));
    }
    TArray<FVector2>* const Points = LOutlineHandlesLibrary::EditPoints(Entity, Taken);
    if (Points != nullptr && Points->IsValidIndex(Data.Selected.Point))
    {
        (*Points)[Data.Selected.Point] = Place;
    }
}

void MOutlineDrag::TakeBack()
{
    Data.Selected = FOutlineSpot();
}
