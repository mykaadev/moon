#include "Components/Library/FCameras.h"

#include "Components/Data/Components.h"
#include "World/MWorld.h"

FDetailView FCameras::GetDetailView(MEntity Camera, float Pixels, float Height)
{
    const FCameraComponent& Lens = Camera.GetComponent<FCameraComponent>();
    const float Rows = FMath::Max(Height, 1.0f);
    if (Lens.Projection == ECameraProjection::Orthographic)
    {
        return FDetailView::Orthographic(Lens.ViewSize / Rows, Pixels);
    }
    const float Half = FMath::DegreesToRadians(FMath::Clamp(Lens.FieldOfView, 1.0f, 170.0f)) * 0.5f;
    return FDetailView::Perspective(
        Camera.ComputeWorldTransform().Location, 2.0f * FMath::Tan(Half) / Rows, Pixels);
}
