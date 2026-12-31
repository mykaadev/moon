#include "World/Actions/Types/FActionRun.h"

#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

TResult<FTransform> FActionRun::FindPlace(FStringView Who, const FVector& Offset) const
{
    const FEntity Found = FindEntity(Who);
    if (!Found.IsValid())
    {
        return Who.IsEmpty() ? MakeError("It is about no entity, so it needs the name of one.") : MakeError("There is no entity called '{}'.", Who);
    }
    FTransform Place = Found.ComputeWorldTransform();
    Place.Scale = FVector::One();
    if (const FScenePlane Plane = FScenePlane::Of(*Found.GetWorld()); Plane.bFlat)
    {
        Place.Location += Plane.FromPlane(FVector2(bMirror ? -Offset.Y : Offset.Y, Offset.Z).Rotated(Plane.ToPlaneAngle(Place.Rotation)));
    }
    else
    {
        Place.Location += Place.Rotation.RotateVector(Offset);
    }
    return Place;
}
