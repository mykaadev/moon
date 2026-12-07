#include "Physics3D/MPhysics3D.h"

#include "Physics3D/Library/FBox3D.h"

#include <box3d/box3d.h>

void MPhysics3D::ReadEvents()
{
    // Bodies that began or stopped touching, then sensors that a body went into or left
    Contacts.SetNum(0);
    Ended.SetNum(0);
    ReadContactEvents();
    ReadSensorEvents();
    EndForgottenTouches();
}

void MPhysics3D::ReadContactEvents()
{
    const b3ContactEvents Touches = b3World_GetContactEvents(b3LoadWorldId(WorldId));
    for (int32 Index = 0; Index < Touches.beginCount; ++Index)
    {
        // A body of several shapes begins touching once, with its first pair of shapes
        const b3ContactBeginTouchEvent& Event = Touches.beginEvents[Index];
        const MEntity A = FindShapeEntity(b3StoreShapeId(Event.shapeIdA));
        const MEntity B = FindShapeEntity(b3StoreShapeId(Event.shapeIdB));
        if (!SetTouching(A, B, true))
        {
            continue;
        }
        b3Pos Point{};
        b3Vec3 Normal{};
        FBox3D::GetTouchPlace(Event, Point, Normal);
        Contacts.Add({.A = A, .B = B, .Point = FBox3D::FromPosition(Origin, Point), .Normal = FBox3D::FromDirection(Normal)});
    }
    for (int32 Index = 0; Index < Touches.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(b3StoreShapeId(Touches.endEvents[Index].shapeIdA)), FindShapeEntity(b3StoreShapeId(Touches.endEvents[Index].shapeIdB)), false);
    }
}

void MPhysics3D::ReadSensorEvents()
{
    const b3SensorEvents Sensors = b3World_GetSensorEvents(b3LoadWorldId(WorldId));
    for (int32 Index = 0; Index < Sensors.beginCount; ++Index)
    {
        const b3SensorBeginTouchEvent& Event = Sensors.beginEvents[Index];
        const MEntity Sensor = FindShapeEntity(b3StoreShapeId(Event.sensorShapeId));
        const MEntity Visitor = FindShapeEntity(b3StoreShapeId(Event.visitorShapeId));
        if (SetTouching(Sensor, Visitor, true))
        {
            const b3Pos SensorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.sensorShapeId));
            const b3Pos VisitorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.visitorShapeId));
            Contacts.Add({.A = Sensor, .B = Visitor, .Point = FBox3D::FromPosition(Origin, VisitorCenter), .Normal = FBox3D::FromDirection(b3Normalize(b3SubPos(VisitorCenter, SensorCenter)))});
        }
    }
    for (int32 Index = 0; Index < Sensors.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].sensorShapeId)), FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].visitorShapeId)), false);
    }
}

void MPhysics3D::EndForgottenTouches()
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
        Ended.Add({.A = Touching[Index].A, .B = Touching[Index].B, .Point = FVector{}, .Normal = FVector{}});
        Touching.RemoveAt(Index);
    }
}

bool MPhysics3D::SetTouching(MEntity A, MEntity B, bool bTouching)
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
            Ended.Add({.A = Touch.A, .B = Touch.B, .Point = FVector{}, .Normal = FVector{}});
            Touching.RemoveAt(Index);
            return true;
        }
    }
    if (!bTouching)
    {
        return false;
    }
    Touching.Add({.A = A, .B = B, .ShapePairs = 1});
    return true;
}

void MPhysics3D::FireEvents(MWorld& World)
{
    // Each side of each pair, in the order the physics reported them; an entity a call destroyed hears nothing more
    const TArray<FContact3D> Began(Contacts);
    for (const FContact3D& Contact : Began)
    {
        if (const FBody3DEvents* const Events = Contact.A.Find<FBody3DEvents>(); Events != nullptr && Contact.B.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch3D{.Other = Contact.B, .Point = Contact.Point, .Normal = Contact.Normal});
        }
        if (const FBody3DEvents* const Events = Contact.B.Find<FBody3DEvents>(); Events != nullptr && Contact.A.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch3D{.Other = Contact.A, .Point = Contact.Point, .Normal = -Contact.Normal});
        }
    }
    const TArray<FContact3D> Stopped(Ended);
    for (const FContact3D& Pair : Stopped)
    {
        if (const FBody3DEvents* const Events = Pair.A.Find<FBody3DEvents>(); Events != nullptr && Pair.B.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.B);
        }
        if (const FBody3DEvents* const Events = Pair.B.Find<FBody3DEvents>(); Events != nullptr && Pair.A.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.A);
        }
    }
}

bool MPhysics3D::IsTouching(MEntity A, MEntity B) const
{
    return Touching.ContainsByPredicate([A, B](const FTouch& Touch)
    {
        return Touch.IsPair(A, B);
    });
}

TArray<MEntity> MPhysics3D::GetTouching(MEntity Entity) const
{
    TArray<MEntity> Found;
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

MEntity MPhysics3D::FindBodyEntity(uint64 BodyId) const
{
    const b3BodyId Id = b3LoadBodyId(BodyId);
    if (!b3Body_IsValid(Id))
    {
        return MEntity();
    }
    const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(b3Body_GetUserData(Id)));
    return Index != nullptr && Bodies[*Index].BodyId == BodyId ? Bodies[*Index].Entity : MEntity();
}

MEntity MPhysics3D::FindShapeEntity(uint64 ShapeId) const
{
    const b3ShapeId Shape = b3LoadShapeId(ShapeId);
    if (!b3Shape_IsValid(Shape))
    {
        return MEntity();
    }
    return FindBodyEntity(b3StoreBodyId(b3Shape_GetBody(Shape)));
}

TOptional<FHit3D> MPhysics3D::CastRay(const FVector& From, const FVector& To, MEntity Ignored, uint64 Layers) const
{
    return CastProxy(From, To, nullptr, Ignored, Layers);
}

TOptional<FHit3D> MPhysics3D::CastSphere(const FVector& From, const FVector& To, float Radius, MEntity Ignored, uint64 Layers) const
{
    const b3Vec3 Center{0.0f, 0.0f, 0.0f};
    const b3ShapeProxy Ball{.points = &Center, .count = 1, .radius = Radius / CentimetersPerMeter};
    return CastProxy(From, To, &Ball, Ignored, Layers);
}

TArray<MEntity> MPhysics3D::OverlapSphere(const FVector& Center, float Radius, uint64 Layers) const
{
    const b3Vec3 Middle{0.0f, 0.0f, 0.0f};
    return OverlapProxy(Center, b3ShapeProxy{.points = &Middle, .count = 1, .radius = Radius / CentimetersPerMeter}, Layers);
}

TArray<MEntity> MPhysics3D::OverlapBox(const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers) const
{
    // The box's eight corners, around its center
    b3Vec3 Corners[8];
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const FVector Half{(Corner & 1) != 0 ? Size.X * 0.5f : -Size.X * 0.5f, (Corner & 2) != 0 ? Size.Y * 0.5f : -Size.Y * 0.5f, (Corner & 4) != 0 ? Size.Z * 0.5f : -Size.Z * 0.5f};
        Corners[Corner] = FBox3D::ToMeters(Rotation.RotateVector(Half));
    }
    return OverlapProxy(Center, b3ShapeProxy{.points = Corners, .count = 8, .radius = 0.0f}, Layers);
}

TOptional<FHit3D> MPhysics3D::CastProxy(const FVector& From, const FVector& To, const b3ShapeProxy* Proxy, MEntity Ignored, uint64 Layers) const
{
    FBox3D::FCast Cast;
    const FBody* const Skipped = FindBody(Ignored);
    Cast.IgnoredBody = Skipped != nullptr ? Skipped->BodyId : 0;
    const FVector Path = To - From;
    const b3WorldId World = b3LoadWorldId(WorldId);
    if (Proxy == nullptr)
    {
        b3World_CastRay(World, FBox3D::ToPosition(Origin, From), FBox3D::ToMeters(Path), FBox3D::GetQueryFilter(Layers), &FBox3D::OnCastHit, &Cast);
    }
    else
    {
        b3World_CastShape(World, FBox3D::ToPosition(Origin, From), Proxy, FBox3D::ToMeters(Path), FBox3D::GetQueryFilter(Layers), &FBox3D::OnCastHit, &Cast);
    }
    const MEntity Entity = Cast.bHit ? FindShapeEntity(b3StoreShapeId(Cast.Shape)) : MEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    return FHit3D{.Entity = Entity, .Point = FBox3D::FromPosition(Origin, Cast.Point), .Normal = FBox3D::FromDirection(Cast.Normal), .Distance = Path.Length() * Cast.Fraction};
}

TArray<MEntity> MPhysics3D::OverlapProxy(const FVector& Center, const b3ShapeProxy& Proxy, uint64 Layers) const
{
    TArray<uint64> Shapes;
    b3World_OverlapShape(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, Center), &Proxy, FBox3D::GetQueryFilter(Layers), &FBox3D::OnOverlap, &Shapes);
    TArray<MEntity> Found;
    for (const uint64 Shape : Shapes)
    {
        if (const MEntity Entity = FindShapeEntity(Shape); Entity.IsValid())
        {
            Found.AddUnique(Entity);
        }
    }
    return Found;
}

uint64 MPhysics3D::GetLayerMask(FStringView Layer) const
{
    const int32 Index = LayerNames.IndexOfByPredicate([Layer](const FString& Name)
    { return Name == Layer; });
    if (Index == IndexNone)
    {
        return 0;
    }
    return Index < MaxLayers ? uint64{1} << Index : uint64{1};
}

uint64 MPhysics3D::AddLayer(FStringView Layer)
{
    // Past the last bit, a new name shares Default's, said once for each name
    if (!LayerNames.ContainsByPredicate([Layer](const FString& Name)
    { return Name == Layer; }))
    {
        if (LayerNames.Num() >= MaxLayers)
        {
            FLog::Error(LogPhysics3D, "The collider layer '{}' is one too many: there can be {} layers. It shares the layer Default.", Layer, MaxLayers);
        }
        LayerNames.Add(FString(Layer));
    }
    return GetLayerMask(Layer);
}

int32 MPhysics3D::GetShapeCount(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetShapeCount(b3LoadBodyId(Body->BodyId)) : 0;
}

float MPhysics3D::GetMass(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetMass(b3LoadBodyId(Body->BodyId)) : 0.0f;
}

void MPhysics3D::ShiftOrigin(const FVector& Offset)
{
    // The bodies stay where they are; only the measures from the engine's origin change
    Origin[0] += static_cast<double>(Offset.X) / static_cast<double>(CentimetersPerMeter);
    Origin[1] += static_cast<double>(Offset.Y) / static_cast<double>(CentimetersPerMeter);
    Origin[2] += static_cast<double>(Offset.Z) / static_cast<double>(CentimetersPerMeter);
    for (FBody& Body : Bodies)
    {
        Body.Transform.Location -= Offset;
    }
    for (FContact3D& Contact : Contacts)
    {
        Contact.Point -= Offset;
    }
    for (FRecentContact& Recent : RecentContacts)
    {
        Recent.Contact.Point -= Offset;
    }
}
