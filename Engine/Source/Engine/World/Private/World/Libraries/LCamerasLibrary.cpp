#include "World/Libraries/LCamerasLibrary.h"

#include "World/Components/CCameraComponent.h"
#include "World/Objects/MWorld.h"

FDetailView LCamerasLibrary::GetDetailView(FEntity Camera, float Pixels, float Height)
{
    const CCameraComponent& Lens = Camera.GetComponent<CCameraComponent>();
    const float Rows = LMathLibrary::Max(Height, 1.0f);
    if (Lens.Projection == ECameraProjection::Orthographic)
    {
        return FDetailView::Orthographic(Lens.ViewSize / Rows, Pixels);
    }
    const float Half = LMathLibrary::DegreesToRadians(LMathLibrary::Clamp(Lens.FieldOfView, 1.0f, 170.0f)) * 0.5f;
    return FDetailView::Perspective(
        Camera.ComputeWorldTransform().Location, 2.0f * LMathLibrary::Tan(Half) / Rows, Pixels);
}
