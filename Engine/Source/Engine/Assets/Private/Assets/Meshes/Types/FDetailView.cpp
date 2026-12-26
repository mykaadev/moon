#include "Assets/Meshes/Types/FDetailView.h"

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
    const FVector Scale(LMathLibrary::Abs(Space.Scale.X), LMathLibrary::Abs(Space.Scale.Y), LMathLibrary::Abs(Space.Scale.Z));
    const float Largest = LMathLibrary::Max(LMathLibrary::Max(Scale.X, LMathLibrary::Max(Scale.Y, Scale.Z)), 1.0e-6f);
    const float Smallest = LMathLibrary::Min(Scale.X, LMathLibrary::Min(Scale.Y, Scale.Z));
    FDetailView View;
    View.Eye = Space.InverseTransformPosition(Eye);
    View.Base = Base / Largest;
    View.PerDistance = PerDistance * Smallest / Largest;
    return View;
}

float FDetailView::GetAllowedError(const FVector& Center, float Radius) const
{
    return Base + PerDistance * LMathLibrary::Max((Center - Eye).Length() - Radius, 0.0f);
}
