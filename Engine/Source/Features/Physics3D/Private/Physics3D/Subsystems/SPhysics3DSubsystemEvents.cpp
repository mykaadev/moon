#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "Physics3D/Types/FBody3DEvents.h"

#include <box3d/box3d.h>

void SPhysics3DSubsystem::ReadEvents()
{
    // Bodies that began or stopped touching, then sensors that a body went into or left
    Contacts.SetNum(0);
    Touches.StartStep();
    ReadContactEvents();
    ReadSensorEvents();
    Touches.FinishStep();
}

void SPhysics3DSubsystem::ReadContactEvents()
{
    const b3ContactEvents Reported = b3World_GetContactEvents(b3LoadWorldId(WorldId));
    for (int32 Index = 0; Index < Reported.beginCount; ++Index)
    {
        // A body of several shapes begins touching once, with its first pair of shapes
        const b3ContactBeginTouchEvent& Event = Reported.beginEvents[Index];
        const FEntity A = FindShapeEntity(b3StoreShapeId(Event.shapeIdA));
        const FEntity B = FindShapeEntity(b3StoreShapeId(Event.shapeIdB));
        if (!Touches.SetTouching(A, B, true))
        {
            continue;
        }
        b3Pos Point;
        b3Vec3 Normal;
        LBox3DLibrary::GetTouchPlace(Event, Point, Normal);
        Contacts.Add(FContact3D(A, B, LBox3DLibrary::FromPosition(Origin, Point), LBox3DLibrary::FromDirection(Normal)));
    }
    for (int32 Index = 0; Index < Reported.endCount; ++Index)
    {
        Touches.SetTouching(FindShapeEntity(b3StoreShapeId(Reported.endEvents[Index].shapeIdA)),
            FindShapeEntity(b3StoreShapeId(Reported.endEvents[Index].shapeIdB)), false);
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
        if (Touches.SetTouching(Sensor, Visitor, true))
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
        Touches.SetTouching(FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].sensorShapeId)),
            FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].visitorShapeId)), false);
    }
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
    const TArray<MTouchingPairs::FPair> Stopped(Touches.GetEnded());
    for (const MTouchingPairs::FPair& Pair : Stopped)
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
    return Touches.Contains(A, B);
}

TArray<FEntity> SPhysics3DSubsystem::GetTouching(FEntity Entity) const
{
    return Touches.GetTouching(Entity);
}
