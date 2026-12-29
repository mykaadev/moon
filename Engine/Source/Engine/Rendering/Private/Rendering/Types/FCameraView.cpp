#include "Rendering/Types/FCameraView.h"

FCameraView FCameraView::FacingPlane(const FScenePlane& Plane, FVector2 Center, float PixelsPerCentimeter)
{
    // Top-down looks down with +X up; side looks along +X with +Z up; both have +Y right
    if (Plane.Plane == EScenePlane::Side)
    {
        return Orthographic(
            Plane.FromPlane(Center), FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f), PixelsPerCentimeter);
    }
    return Orthographic(
        Plane.FromPlane(Center), FVector(0.0f, 0.0f, -1.0f), FVector(0.0f, 1.0f, 0.0f), FVector(1.0f, 0.0f, 0.0f), PixelsPerCentimeter);
}

FCameraView FCameraView::Orthographic(
    const FVector& Center, const FVector& Forward, const FVector& Right, const FVector& Up, float PixelsPerCentimeter)
{
    FCameraView View;
    View.Location = Center;
    View.Forward = Forward;
    View.Right = Right;
    View.Up = Up;
    View.bOrthographic = true;
    View.PixelsPerCentimeter = PixelsPerCentimeter;
    return View;
}

FCameraView FCameraView::Perspective(
    const FVector& Eye, const FVector& Forward, const FVector& Right, const FVector& Up, float FocalPerHeight)
{
    FCameraView View;
    View.Location = Eye;
    View.Forward = Forward;
    View.Right = Right;
    View.Up = Up;
    View.bOrthographic = false;
    View.FocalPerHeight = FocalPerHeight;
    return View;
}

FCameraPoint FCameraView::Project(const FVector& Point, FVector2 PictureSize) const
{
    const FVector2 Center = PictureSize * 0.5f;
    const FVector Offset = Point - Location;
    if (bOrthographic)
    {
        return FCameraPoint(FVector2(Center.X + FVector::DotProduct(Offset, Right) * PixelsPerCentimeter,
                    Center.Y - FVector::DotProduct(Offset, Up) * PixelsPerCentimeter),
            FVector::DotProduct(Offset, Forward) + OrthographicDepth);
    }
    const float Depth = FVector::DotProduct(Offset, Forward);
    const float Focal = PictureSize.Y * FocalPerHeight;
    const float Safe = LMathLibrary::Max(Depth, 1.0f);
    return FCameraPoint(FVector2(Center.X + Focal * FVector::DotProduct(Offset, Right) / Safe,
                Center.Y - Focal * FVector::DotProduct(Offset, Up) / Safe),
        Depth);
}

FVector FCameraView::GetRayStart(FVector2 Screen, FVector2 PictureSize) const
{
    if (!bOrthographic)
    {
        return Location;
    }
    const FVector2 Offset = Screen - PictureSize * 0.5f;
    return Location + Right * (Offset.X / PixelsPerCentimeter) - Up * (Offset.Y / PixelsPerCentimeter);
}

FVector FCameraView::GetRayDirection(FVector2 Screen, FVector2 PictureSize) const
{
    if (bOrthographic)
    {
        return Forward;
    }
    const FVector2 Offset = Screen - PictureSize * 0.5f;
    const float Focal = PictureSize.Y * FocalPerHeight;
    return (Forward + Right * (Offset.X / Focal) - Up * (Offset.Y / Focal)).GetSafeNormal();
}

FVector2 FCameraView::GetPlaneCenter() const
{
    return FVector2(FVector::DotProduct(Location, Right), FVector::DotProduct(Location, Up));
}

FVector FCameraView::ToClip(const FVector& Point, FVector2 PictureSize) const
{
    const FVector Offset = Point - Location;
    const float Scale = bOrthographic ? PixelsPerCentimeter : PictureSize.Y * FocalPerHeight;
    return FVector(FVector::DotProduct(Offset, Right) * Scale * 2.0f / PictureSize.X, -FVector::DotProduct(Offset, Up) * Scale * 2.0f / PictureSize.Y,
        bOrthographic ? 1.0f : FVector::DotProduct(Offset, Forward));
}

FVector2 FCameraView::PlaneToScreen(FVector2 Position, FVector2 PictureSize) const
{
    const FVector2 Center = GetPlaneCenter();
    return FVector2((Position.X - Center.X) * PixelsPerCentimeter + PictureSize.X * 0.5f,
        (Center.Y - Position.Y) * PixelsPerCentimeter + PictureSize.Y * 0.5f);
}

FVector2 FCameraView::ScreenToPlane(FVector2 Screen, FVector2 PictureSize) const
{
    const FVector2 Center = GetPlaneCenter();
    return FVector2(Center.X + (Screen.X - PictureSize.X * 0.5f) / PixelsPerCentimeter,
        Center.Y - (Screen.Y - PictureSize.Y * 0.5f) / PixelsPerCentimeter);
}
