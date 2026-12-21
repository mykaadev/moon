#include "Meshes/Data/FDetailView.h"

FDetailView FDetailView::Perspective(const FVector& InEye, float PixelSize, float Pixels)
{
    FDetailView View;
    View.Eye = InEye;
    View.PerDistance = PixelSize * Pixels;
    return View;
}

FDetailView FDetailView::Orthographic(float PixelSize, float Pixels)
{
    FDetailView View;
    View.Base = PixelSize * Pixels;
    return View;
}

FDetailView FDetailView::ToLocal(const FTransform& Space) const
{
    // With uneven scale, the side that shows an error largest and the one that is nearest count
    const FVector Scale(FMath::Abs(Space.Scale.X), FMath::Abs(Space.Scale.Y), FMath::Abs(Space.Scale.Z));
    const float Largest = FMath::Max(FMath::Max(Scale.X, FMath::Max(Scale.Y, Scale.Z)), 1.0e-6f);
    const float Smallest = FMath::Min(Scale.X, FMath::Min(Scale.Y, Scale.Z));
    FDetailView View;
    View.Eye = Space.InverseTransformPosition(Eye);
    View.Base = Base / Largest;
    View.PerDistance = PerDistance * Smallest / Largest;
    return View;
}

float FDetailView::GetAllowedError(const FVector& Center, float Radius) const
{
    return Base + PerDistance * FMath::Max((Center - Eye).Length() - Radius, 0.0f);
}
