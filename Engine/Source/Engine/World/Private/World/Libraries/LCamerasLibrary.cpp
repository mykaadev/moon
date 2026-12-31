#include "World/Libraries/LCamerasLibrary.h"

#include "World/Components/CCameraComponent.h"
#include "World/Objects/MWorld.h"

FWorldView LCamerasLibrary::GetView(FEntity Camera)
{
    const CCameraComponent& Lens = Camera.GetComponent<CCameraComponent>();
    const FTransform Place = Camera.ComputeWorldTransform();
    FWorldView View;
    View.Eye = Place.Location;
    View.Forward = Place.Rotation.RotateVector(FVector::Forward());
    if (Lens.Projection == ECameraProjection::Orthographic)
    {
        View.HalfHeight = LMathLibrary::Max(Lens.ViewSize, 1.0f) * 0.5f;
    }
    else
    {
        View.HalfHeightAway = LMathLibrary::Tan(LMathLibrary::DegreesToRadians(LMathLibrary::Clamp(Lens.FieldOfView, 1.0f, 170.0f)) * 0.5f);
    }
    return View;
}
