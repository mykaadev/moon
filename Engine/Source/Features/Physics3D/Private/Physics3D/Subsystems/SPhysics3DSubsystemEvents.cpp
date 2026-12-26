#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "Physics3D/Types/FBody3DEvents.h"

#include <box3d/box3d.h>

void SPhysics3DSubsystem::ReadEvents()
{
    // Bodies that began or stopped touching, then sensors that a body went into or left
    Contacts.SetNum(0);
    Ended.SetNum(0);
    ReadContactEvents();
    ReadSensorEvents();
    EndForgottenTouches();
}

void SPhysics3DSubsystem::ReadContactEvents()
{
    const b3ContactEvents Touches = b3World_GetContactEvents(b3LoadWorldId(WorldId));
    for (int32 Index = 0; Index < Touches.beginCount; ++Index)
    {
        // A body of several shapes begins touching once, with its first pair of shapes
        const b3ContactBeginTouchEvent& Event = Touches.beginEvents[Index];
        const FEntity A = FindShapeEntity(b3StoreShapeId(Event.shapeIdA));
        const FEntity B = FindShapeEntity(b3StoreShapeId(Event.shapeIdB));
        if (!SetTouching(A, B, true))
        {
            continue;
        }
        b3Pos Point;
        b3Vec3 Normal;
        LBox3DLibrary::GetTouchPlace(Event, Point, Normal);
        Contacts.Add(FContact3D(A, B, LBox3DLibrary::FromPosition(Origin, Point), LBox3DLibrary::FromDirection(Normal)));
    }
    for (int32 Index = 0; Index < Touches.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(b3StoreShapeId(Touches.endEvents[Index].shapeIdA)),
            FindShapeEntity(b3StoreShapeId(Touches.endEvents[Index].shapeIdB)), false);
    }
}

void SPhysics3DSubsystem::ReadSensorEvents()
{
    const b3SensorEvents Sensors = b3World_GetSensorEvents(b3LoadWorldId(WorldId));
    for (int32 Index = 0; Index < Sensors.beginCount; ++Index)
    {
        const b3SensorBeginTouchEvent& Event = Sensors.beginEvents[Index];
        const FEntity Sensor = FindShapeEntity(b3StoreShapeId(Event.sensorShapeId));
        const FEntity Visitor = FindShapeEntity(b3StoreShapeId(Event.visitorShapeId));
        if (SetTouching(Sensor, Visitor, true))
        {
            const b3Pos SensorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.sensorShapeId));
            const b3Pos VisitorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.visitorShapeId));
            const b3Vec3 Normal = b3Normalize(b3SubPos(VisitorCenter, SensorCenter));
            Contacts.Add(FContact3D(
                Sensor, Visitor, LBox3DLibrary::FromPosition(Origin, VisitorCenter), LBox3DLibrary::FromDirection(Normal)));
        }
    }
    for (int32 Index = 0; Index < Sensors.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].sensorShapeId)),
            FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].visitorShapeId)), false);
    }
}

void SPhysics3DSubsystem::EndForgottenTouches()
{
    // Its entity was switched off, or its shapes were made again apart
    int32 Index = 0;
    while (Index < Touching.Num())
    {
        if (Touching[Index].ShapePairs > 0)
        {
            ++Index;
            continue;
        }
        Ended.Add(Touching[Index]);
        Touching.RemoveAt(Index);
    }
}

bool SPhysics3DSubsystem::SetTouching(FEntity A, FEntity B, bool bTouching)
{
    if (!A.IsValid() || !B.IsValid())
    {
        return false;
    }
    for (int32 Index = 0; Index < Touching.Num(); ++Index)
    {
        FTouch& Touch = Touching[Index];
        if (Touch.IsPair(A, B))
        {
            Touch.ShapePairs += bTouching ? 1 : -1;
            if (Touch.ShapePairs > 0)
            {
                return false;
            }
            Ended.Add(Touch);
            Touching.RemoveAt(Index);
            return true;
        }
    }
    if (!bTouching)
    {
        return false;
    }
    FTouch Began;
    Began.A = A;
    Began.B = B;
    Began.ShapePairs = 1;
    Touching.Add(Began);
    return true;
}

void SPhysics3DSubsystem::FireEvents(MWorld& World)
{
    // Each side of each pair, in the order the physics reported them
    const TArray<FContact3D> Began(Contacts);
    for (const FContact3D& Contact : Began)
    {
        FireTouchBegin(World, Contact.A, FTouch3D(Contact.B, Contact.Point, Contact.Normal));
        FireTouchBegin(World, Contact.B, FTouch3D(Contact.A, Contact.Point, -Contact.Normal));
    }
    const TArray<FTouch> Stopped(Ended);
    for (const FTouch& Pair : Stopped)
    {
        FireTouchEnd(World, Pair.A, Pair.B);
        FireTouchEnd(World, Pair.B, Pair.A);
    }
}

void SPhysics3DSubsystem::FireTouchBegin(MWorld& World, FEntity Entity, const FTouch3D& Touch)
{
    if (const FBody3DEvents* const Events = Entity.FindComponent<FBody3DEvents>(); Events != nullptr && Touch.Other.IsValid())
    {
        Events->OnTouchBegin.Broadcast(World, Touch);
    }
}

void SPhysics3DSubsystem::FireTouchEnd(MWorld& World, FEntity Entity, FEntity Other)
{
    if (const FBody3DEvents* const Events = Entity.FindComponent<FBody3DEvents>(); Events != nullptr && Other.IsValid())
    {
        Events->OnTouchEnd.Broadcast(World, Other);
    }
}

bool SPhysics3DSubsystem::IsTouching(FEntity A, FEntity B) const
{
    return Touching.ContainsByPredicate([A, B](const FTouch& Touch)
    {
        return Touch.IsPair(A, B);
    });
}

TArray<FEntity> SPhysics3DSubsystem::GetTouching(FEntity Entity) const
{
    TArray<FEntity> Found;
    for (const FTouch& Touch : Touching)
    {
        if (Touch.A == Entity)
        {
            Found.Add(Touch.B);
        }
        else if (Touch.B == Entity)
        {
            Found.Add(Touch.A);
        }
    }
    return Found;
}
