#include "Physics3D/MPhysics3D.h"

#include "Debug/Data/FDebugBodies.h"
#include "Physics3D/Library/FBox3D.h"
#include "Physics3D/MCharacterMover.h"

#include <box3d/box3d.h>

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

void MPhysics3D::AddDebugBodies(FDebugBodies& Out) const
{
    TArray<b3ContactData> Held;
    TArray<MEntity> Others;
    for (const FBody& Body : Bodies)
    {
        const b3BodyId Id = b3LoadBodyId(Body.BodyId);
        FDebugBody Found;
        Found.Entity = Body.Entity;
        Found.bAwake = b3Body_GetType(Id) != b3_staticBody && b3Body_IsAwake(Id);
        Found.b3D = true;
        Out.Bodies.Add(Found);

        // Both bodies of a contact have it, so the body of its first shape adds the pair, once
        Others.SetNum(0);
        Held.SetNum(b3Body_GetContactCapacity(Id));
        const int32 Count = b3Body_GetContactData(Id, Held.GetData(), Held.Num());
        for (int32 Index = 0; Index < Count; ++Index)
        {
            if (Held[Index].manifoldCount > 0 && FindShapeEntity(b3StoreShapeId(Held[Index].shapeIdA)) == Body.Entity)
            {
                Others.AddUnique(FindShapeEntity(b3StoreShapeId(Held[Index].shapeIdB)));
            }
        }
        for (const MEntity Other : Others)
        {
            Out.Contacts.Add(FDebugContact(Body.Entity, Other));
        }
    }

    // A sensor has no contacts, so what is in it comes from the touches that games hear of
    for (const FTouch& Touch : Touching)
    {
        const FCollider3DComponent* const A = Touch.A.FindComponent<FCollider3DComponent>();
        const FCollider3DComponent* const B = Touch.B.FindComponent<FCollider3DComponent>();
        const bool bSecond = B != nullptr && B->bSensor;
        if (bSecond || (A != nullptr && A->bSensor))
        {
            Out.Contacts.Add(FDebugContact(bSecond ? Touch.B : Touch.A, bSecond ? Touch.A : Touch.B, true));
        }
    }
}

TOptional<FHit3D> MPhysics3D::CastRay(const FVector& From, const FVector& To, MEntity Ignored, uint64 Layers) const
{
    return CastProxy(From, To, nullptr, Ignored, Layers);
}

TOptional<FHit3D> MPhysics3D::CastSphere(
    const FVector& From, const FVector& To, float Radius, MEntity Ignored, uint64 Layers) const
{
    const b3Vec3 Center = b3Vec3(0.0f, 0.0f, 0.0f);
    b3ShapeProxy Ball;
    Ball.points = &Center;
    Ball.count = 1;
    Ball.radius = FBox3D::ToMeters(Radius);
    return CastProxy(From, To, &Ball, Ignored, Layers);
}

TArray<MEntity> MPhysics3D::OverlapSphere(const FVector& Center, float Radius, uint64 Layers) const
{
    const b3Vec3 Middle = b3Vec3(0.0f, 0.0f, 0.0f);
    b3ShapeProxy Ball;
    Ball.points = &Middle;
    Ball.count = 1;
    Ball.radius = FBox3D::ToMeters(Radius);
    return OverlapProxy(Center, Ball, Layers);
}

TArray<MEntity> MPhysics3D::OverlapBox(
    const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers) const
{
    // The box's eight corners, around its center
    TStaticArray<b3Vec3, 8> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = FBox3D::ToMeters(Rotation.RotateVector((Size * 0.5f).GetBoxCorner(Corner)));
    }
    b3ShapeProxy Box;
    Box.points = Corners.GetData();
    Box.count = Corners.Num();
    return OverlapProxy(Center, Box, Layers);
}

TOptional<FHit3D> MPhysics3D::CastProxy(
    const FVector& From, const FVector& To, const b3ShapeProxy* Proxy, MEntity Ignored, uint64 Layers) const
{
    const FBody* const Skipped = FindBody(Ignored);
    const FVector Path = To - From;
    const FBox3D::FCast Cast = FBox3D::Cast(b3LoadWorldId(WorldId), Origin, From, Path, Proxy,
        FBox3D::GetQueryFilter(Layers), Skipped != nullptr ? Skipped->BodyId : 0);
    const MEntity Entity = Cast.bHit ? FindShapeEntity(b3StoreShapeId(Cast.Shape)) : MEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    FHit3D Hit;
    Hit.Entity = Entity;
    Hit.Point = FBox3D::FromPosition(Origin, Cast.Point);
    Hit.Normal = FBox3D::FromDirection(Cast.Normal);
    Hit.Distance = Path.Length() * Cast.Fraction;
    return Hit;
}

TArray<MEntity> MPhysics3D::OverlapProxy(const FVector& Center, const b3ShapeProxy& Proxy, uint64 Layers) const
{
    TArray<uint64> Shapes;
    b3World_OverlapShape(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, Center), &Proxy,
        FBox3D::GetQueryFilter(Layers), &FBox3D::OnOverlap, &Shapes);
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

FCharacterMoved3D MPhysics3D::MoveCharacter(const FCharacterMove3D& Move, float DeltaTime) const
{
    const FBody* const Own = FindBody(Move.Character);
    MCharacterMover Mover(b3LoadWorldId(WorldId), Origin, Own != nullptr ? Own->BodyId : 0, Move);
    Mover.Run(DeltaTime);

    FCharacterMoved3D Moved;
    Moved.Location = Mover.GetLocation();
    Moved.Velocity = Mover.GetVelocity();
    Moved.Ground = Mover.GetGround().Shape != 0 ? FindShapeEntity(Mover.GetGround().Shape) : MEntity();
    Moved.GroundNormal = Mover.GetGround().Normal;
    for (const MCharacterMover::FMet& Met : Mover.GetTouches())
    {
        FHit3D Touch;
        Touch.Entity = FindShapeEntity(Met.Shape);
        Touch.Point = Met.Point;
        Touch.Normal = Met.Normal;
        const bool bKnown = Moved.Touches.ContainsByPredicate([&Touch](const FHit3D& Other)
        {
            return Other.Entity == Touch.Entity;
        });
        if (Touch.Entity.IsValid() && !bKnown)
        {
            Moved.Touches.Add(Touch);
        }
    }
    return Moved;
}

uint64 MPhysics3D::GetLayerMask(FStringView Layer) const
{
    const int32 Index = LayerNames.Find(FString(Layer));
    if (Index == IndexNone)
    {
        return 0;
    }
    return Index < MaxLayers ? uint64{1} << Index : uint64{1};
}

uint64 MPhysics3D::AddLayer(FStringView Layer)
{
    // Past the last bit, a new name shares Default's, said once for each name
    if (!LayerNames.Contains(FString(Layer)))
    {
        if (LayerNames.Num() >= MaxLayers)
        {
            FLog::Error(LogPhysics3D,
                "The collider layer '{}' is one too many: there can be {} layers. It shares the layer Default.", Layer,
                MaxLayers);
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
