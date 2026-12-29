#include "SplineEditor/SplinePanel/Objects/MSplineDrag.h"

#include "Authoring/Transactions/Objects/MTransactions.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "SplineEditor/SplinePanel/Libraries/LSplineEditsLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Types/FSplinePoint.h"

/** How near the ground a point must be to slide along it, in pixels */
static constexpr float GroundReach = 24.0f;

MSplineDrag::MSplineDrag(FSplinePanelData& InData, IEditorContext& InEditor)
    : Data(InData), Editor(InEditor), Entity(InData.Entity), Spot(InData.Hover)
{
}

void MSplineDrag::Move(const FToolViewInput& Input)
{
    if (!Entity.IsValid() || !Entity.HasComponent<CSplineComponent>())
    {
        return;
    }
    if (RayDirection == FVector())
    {
        Take(Input);
    }
    const bool bStill = RayStart == Input.RayStart && RayDirection == Input.RayDirection;
    RayStart = Input.RayStart;
    RayDirection = Input.RayDirection;
    if (bStill || !Entity.GetComponent<CSplineComponent>().Points.IsValidIndex(Spot.Point))
    {
        return;
    }
    if (Spot.Handle == ESplineHandle::Width)
    {
        SetWidth(Input);
        return;
    }
    if (const TOptional<FVector> Location = FindTarget(Input))
    {
        const FVector Local = Entity.ComputeWorldTransform().InverseTransformPosition(*Location);
        if ((Local - Entity.GetComponent<CSplineComponent>().Points[Spot.Point].Location).Length() > 0.01f)
        {
            Entity.EditComponent<CSplineComponent>().Points[Spot.Point].Location = Local;
        }
    }
}

void MSplineDrag::Take(const FToolViewInput& Input)
{
    Editor.GetTransactions().Modify(Entity);
    if (Spot.Handle == ESplineHandle::Curve)
    {
        // The new point is moved in the same step
        Spot.Point += 1;
        Spot.Handle = ESplineHandle::Point;
        Entity.EditComponent<CSplineComponent>().Points.Insert(
            FSplinePoint(Entity.ComputeWorldTransform().InverseTransformPosition(Spot.Location), Spot.Width), Spot.Point);
    }
    Data.Point = Spot.Point;
    const TOptional<FVector> Ground =
        Spot.Handle == ESplineHandle::Point ? LSplineEditsLibrary::FindPlace(Editor, Entity, Input) : TOptional<FVector>();
    const float Pixel = Input.PixelSize + Input.PixelGrowth * (Spot.Location - Input.RayStart).Length();
    bOnGround = Ground.IsSet() && Input.GetPixels(Spot.Location) < GroundReach
        && (*Ground - Spot.Location).Length() < GroundReach * LMathLibrary::Max(Pixel, 1.0e-6f) + 1.0f;
    Start = bOnGround ? *Ground : Input.FindOnPlane(Spot.Location, FVector::Up()).Get(Spot.Location);
    RayStart = Input.RayStart;
    RayDirection = Input.RayDirection;
}

void MSplineDrag::SetWidth(const FToolViewInput& Input)
{
    // As far from the point as the mouse is, whichever way the line goes
    FVector Left;
    FVector Right;
    LSplineEditsLibrary::GetWidthEnds(Entity, Spot.Point, Left, Right);
    const FVector Middle = (Left + Right) * 0.5f;
    const TOptional<FVector> Place = Input.FindOnPlane(Middle, FVector::Up());
    if (!Place.IsSet() || (*Place - Start).Length() <= Input.PixelSize)
    {
        return;
    }
    const FVector Scale = Entity.ComputeWorldTransform().Scale;
    const float Larger = LMathLibrary::Max(LMathLibrary::Max(LMathLibrary::Abs(Scale.X), LMathLibrary::Abs(Scale.Y)), 1.0e-6f);
    const float Shown = LMathLibrary::Abs(FVector::DotProduct(*Place - Middle, (Right - Left).GetSafeNormal()));
    Entity.EditComponent<CSplineComponent>().Points[Spot.Point].Width = LMathLibrary::Max(Shown * 2.0f / Larger, 1.0f);
}

TOptional<FVector> MSplineDrag::FindTarget(const FToolViewInput& Input)
{
    if (Input.bShift)
    {
        // Straight up and down, to where the sight line passes the line through the point
        const FVector Side = FVector::CrossProduct(FVector::Up(), Input.RayDirection);
        const FVector Normal = FVector::CrossProduct(Side, FVector::Up());
        const float Along = FVector::DotProduct(Input.RayDirection, Normal);
        if (LMathLibrary::Abs(Along) < 1.0e-4f)
        {
            return {};
        }
        const FVector Shown = Entity.ComputeWorldTransform().TransformPosition(Entity.GetComponent<CSplineComponent>().Points[Spot.Point].Location);
        const float Distance = FVector::DotProduct(Shown - Input.RayStart, Normal) / Along;

        // From here on it hangs at the height it was given
        bOnGround = false;
        Spot.Location = FVector(Shown.X, Shown.Y, (Input.RayStart + Input.RayDirection * Distance).Z);
        Start = Spot.Location;
        return Spot.Location;
    }
    const TOptional<FVector> Place = bOnGround ? LSplineEditsLibrary::FindPlace(Editor, Entity, Input) : Input.FindOnPlane(Spot.Location, FVector::Up());
    return Place.IsSet() ? Spot.Location + (*Place - Start) : TOptional<FVector>();
}
