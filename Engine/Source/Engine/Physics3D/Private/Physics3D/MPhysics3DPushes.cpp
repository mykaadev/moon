#include "Physics3D/MPhysics3D.h"

#include "Physics3D/Library/FBox3D.h"

#include <box3d/box3d.h>

void MPhysics3D::AddImpulse(MEntity Entity, const FVector& Impulse)
{
    AddPush(Entity, Impulse, TOptional<FVector>(), false);
}

void MPhysics3D::AddImpulseAt(MEntity Entity, const FVector& Impulse, const FVector& Point)
{
    AddPush(Entity, Impulse, Point, false);
}

void MPhysics3D::AddForce(MEntity Entity, const FVector& Force)
{
    AddPush(Entity, Force, TOptional<FVector>(), true);
}

void MPhysics3D::AddForceAt(MEntity Entity, const FVector& Force, const FVector& Point)
{
    AddPush(Entity, Force, Point, true);
}

void MPhysics3D::AddPush(MEntity Entity, const FVector& Amount, const TOptional<FVector>& Point, bool bForce)
{
    FPush Push;
    Push.Entity = Entity;
    Push.Amount = Amount;
    Push.Point = Point;
    Push.bForce = bForce;
    Pushes.Add(Push);
}

void MPhysics3D::ApplyPushes()
{
    // After the take, so a body made in this step is there, and a velocity set in it does not wipe the push
    for (const FPush& Push : Pushes)
    {
        const FBody* const Body = FindBody(Push.Entity);
        if (Body == nullptr)
        {
            continue;
        }
        const b3BodyId Id = b3LoadBodyId(Body->BodyId);
        const b3Vec3 Amount = FBox3D::ToMeters(Push.Amount);
        const b3Pos Point =
            Push.Point.IsSet() ? FBox3D::ToPosition(Origin, *Push.Point) : b3Body_GetWorldCenterOfMass(Id);
        if (Push.bForce)
        {
            b3Body_ApplyForce(Id, Amount, Point, true);
        }
        else
        {
            b3Body_ApplyLinearImpulse(Id, Amount, Point, true);
        }
    }
    Pushes.SetNum(0);
}
