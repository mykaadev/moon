#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

#include "Physics3D/Libraries/LBox3DLibrary.h"

#include <box3d/box3d.h>

void SPhysics3DSubsystem::AddImpulse(FEntity Entity, const FVector& Impulse)
{
    AddPush(Entity, Impulse, TOptional<FVector>(), false);
}

void SPhysics3DSubsystem::AddImpulseAt(FEntity Entity, const FVector& Impulse, const FVector& Point)
{
    AddPush(Entity, Impulse, Point, false);
}

void SPhysics3DSubsystem::AddForce(FEntity Entity, const FVector& Force)
{
    AddPush(Entity, Force, TOptional<FVector>(), true);
}

void SPhysics3DSubsystem::AddForceAt(FEntity Entity, const FVector& Force, const FVector& Point)
{
    AddPush(Entity, Force, Point, true);
}

void SPhysics3DSubsystem::AddPush(FEntity Entity, const FVector& Amount, const TOptional<FVector>& Point, bool bForce)
{
    FPush Push;
    Push.Entity = Entity;
    Push.Amount = Amount;
    Push.Point = Point;
    Push.bForce = bForce;
    Pushes.Add(Push);
}

void SPhysics3DSubsystem::ApplyPushes()
{
    // After the take, so a body made in this step is there
    for (const FPush& Push : Pushes)
    {
        const FBody* const Body = FindBody(Push.Entity);
        if (Body == nullptr)
        {
            continue;
        }
        const b3BodyId Id = b3LoadBodyId(Body->BodyId);
        const b3Vec3 Amount = LBox3DLibrary::ToMeters(Push.Amount);
        const b3Pos Point =
            Push.Point.IsSet() ? LBox3DLibrary::ToPosition(Origin, *Push.Point) : b3Body_GetWorldCenterOfMass(Id);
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
