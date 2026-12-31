#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "Physics3D/Objects/MCapsuleSpace3D.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Types/FDebugBodies.h"
#include "World/Solids/Objects/MCharacterMover.h"

#include <box3d/box3d.h>

FEntity SPhysics3DSubsystem::FindBodyEntity(uint64 BodyId) const
{
    const b3BodyId Id = b3LoadBodyId(BodyId);
    if (!b3Body_IsValid(Id))
    {
        return FEntity();
    }
    const int32* const Index = BodyIndices.Find(LBox3DLibrary::FromUserData(b3Body_GetUserData(Id)));
    return Index != nullptr && Bodies[*Index].BodyId == BodyId ? Bodies[*Index].Entity : FEntity();
}

FEntity SPhysics3DSubsystem::FindShapeEntity(uint64 ShapeId) const
{
    const b3ShapeId Shape = b3LoadShapeId(ShapeId);
    if (!b3Shape_IsValid(Shape))
    {
        return FEntity();
    }
    return FindBodyEntity(b3StoreBodyId(b3Shape_GetBody(Shape)));
}

void SPhysics3DSubsystem::AddDebugBodies(FDebugBodies& Out) const
{
    TArray<b3ContactData> Held;
    TArray<FEntity> Others;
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
        for (const FEntity Other : Others)
        {
            Out.Contacts.Add(FDebugContact(Body.Entity, Other));
        }
    }

    // A sensor has no contacts, so what is in it comes from the touches that games hear of
    for (const MTouchingPairs::FPair& Touch : Touches.GetPairs())
    {
        const CCollider3DComponent* const A = Touch.A.FindComponent<CCollider3DComponent>();
        const CCollider3DComponent* const B = Touch.B.FindComponent<CCollider3DComponent>();
        const bool bSecond = B != nullptr && B->bSensor;
        if (bSecond || (A != nullptr && A->bSensor))
        {
            Out.Contacts.Add(FDebugContact(bSecond ? Touch.B : Touch.A, bSecond ? Touch.A : Touch.B, true));
        }
    }
}

TOptional<FHit3D> SPhysics3DSubsystem::CastRay(const FVector& From, const FVector& To, FEntity Ignored, uint64 Layers) const
{
    return CastProxy(From, To, nullptr, Ignored, Layers);
}

TOptional<FHit3D> SPhysics3DSubsystem::CastSphere(
    const FVector& From, const FVector& To, float Radius, FEntity Ignored, uint64 Layers) const
{
    const b3Vec3 Center = b3Vec3(0.0f, 0.0f, 0.0f);
    b3ShapeProxy Ball;
    Ball.points = &Center;
    Ball.count = 1;
    Ball.radius = LBox3DLibrary::ToMeters(Radius);
    return CastProxy(From, To, &Ball, Ignored, Layers);
}

TOptional<FVector> SPhysics3DSubsystem::FindLastStill(const FVector& From, const FVector& To) const
{
    float Last = -1.0f;
    b3World_CastRay(b3LoadWorldId(WorldId), LBox3DLibrary::ToPosition(Origin, From), LBox3DLibrary::ToMeters(To - From),
        LBox3DLibrary::GetQueryFilter(AllLayers), [](b3ShapeId Shape, b3Pos, b3Vec3, float Fraction, uint64_t, int, int, void* Context)
    {
        // Goes on through all of them
        if (LBox3DLibrary::Stops(Shape, 0) && b3Body_GetType(b3Shape_GetBody(Shape)) != b3_dynamicBody)
        {
            float& Farthest = *static_cast<float*>(Context);
            Farthest = LMathLibrary::Max(Farthest, Fraction);
        }
        return 1.0f;
    }, &Last);
    return Last >= 0.0f ? TOptional<FVector>(From + (To - From) * Last) : TOptional<FVector>();
}

uint64 SPhysics3DSubsystem::GetStillNumber(const FVector& Min, const FVector& Max) const
{
    b3AABB Box;
    Box.lowerBound = b3ToVec3(LBox3DLibrary::ToPosition(Origin, Min));
    Box.upperBound = b3ToVec3(LBox3DLibrary::ToPosition(Origin, Max));
    uint64 Number = 0;
    b3World_OverlapAABB(b3LoadWorldId(WorldId), Box, LBox3DLibrary::GetQueryFilter(AllLayers), [](b3ShapeId Shape, void* Context)
    {
        const b3BodyId Body = b3Shape_GetBody(Shape);
        if (LBox3DLibrary::Stops(Shape, 0) && b3Body_GetType(Body) != b3_dynamicBody)
        {
            // They come in any order, so their hashes are added up
            const b3AABB Around = b3Shape_GetAABB(Shape);
            const b3Quat Turned = b3Body_GetRotation(Body);
            const float Place[] = {Around.lowerBound.x, Around.lowerBound.y, Around.lowerBound.z, Around.upperBound.x, Around.upperBound.y,
                Around.upperBound.z, Turned.v.x, Turned.v.y, Turned.v.z, Turned.s};
            *static_cast<uint64*>(Context) += LHashLibrary::Floats(b3StoreShapeId(Shape), Place);
        }
        return true;
    }, &Number);
    return Number;
}

bool SPhysics3DSubsystem::MayHaveSolid(const FVector& Min, const FVector& Max) const
{
    b3AABB Box;
    Box.lowerBound = b3ToVec3(LBox3DLibrary::ToPosition(Origin, Min));
    Box.upperBound = b3ToVec3(LBox3DLibrary::ToPosition(Origin, Max));
    bool bClear = true;
    b3World_OverlapAABB(b3LoadWorldId(WorldId), Box, LBox3DLibrary::GetQueryFilter(AllLayers), [](b3ShapeId Shape, void* Context)
    {
        // The first one that is no sensor says enough
        bool& bIsClear = *static_cast<bool*>(Context);
        bIsClear = b3Shape_IsSensor(Shape);
        return bIsClear;
    }, &bClear);
    return !bClear;
}

bool SPhysics3DSubsystem::HasSolid(const FVector& Min, const FVector& Max) const
{
    return MayHaveSolid(Min, Max) && !OverlapBox((Min + Max) * 0.5f, Max - Min, FQuat()).IsEmpty();
}

TOptional<FSolidHit> SPhysics3DSubsystem::FindSolid(const FVector& From, const FVector& To) const
{
    LBox3DLibrary::FCast Closest;
    b3World_CastRay(b3LoadWorldId(WorldId), LBox3DLibrary::ToPosition(Origin, From), LBox3DLibrary::ToMeters(To - From),
        LBox3DLibrary::GetQueryFilter(AllLayers), [](b3ShapeId Shape, b3Pos Point, b3Vec3 Normal, float Fraction, uint64_t Material, int Triangle, int Child, void* Context)
    {
        // The line goes on out of a shape that it starts in, such as the capsule of a character that listens
        return Fraction <= 0.0f ? -1.0f : LBox3DLibrary::OnCastHit(Shape, Point, Normal, Fraction, Material, Triangle, Child, Context);
    }, &Closest);
    const FEntity Entity = Closest.bHit ? FindShapeEntity(b3StoreShapeId(Closest.Shape)) : FEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    return FSolidHit(Entity, LBox3DLibrary::FromPosition(Origin, Closest.Point), LBox3DLibrary::FromDirection(Closest.Normal), (To - From).Length() * Closest.Fraction);
}

TArray<FEntity> SPhysics3DSubsystem::OverlapSphere(const FVector& Center, float Radius, uint64 Layers) const
{
    const b3Vec3 Middle = b3Vec3(0.0f, 0.0f, 0.0f);
    b3ShapeProxy Ball;
    Ball.points = &Middle;
    Ball.count = 1;
    Ball.radius = LBox3DLibrary::ToMeters(Radius);
    return OverlapProxy(Center, Ball, Layers);
}

TArray<FEntity> SPhysics3DSubsystem::OverlapBox(
    const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers) const
{
    // The box's eight corners, around its center
    TStaticArray<b3Vec3, 8> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = LBox3DLibrary::ToMeters(Rotation.RotateVector((Size * 0.5f).GetBoxCorner(Corner)));
    }
    b3ShapeProxy Box;
    Box.points = Corners.GetData();
    Box.count = Corners.Num();
    return OverlapProxy(Center, Box, Layers);
}

TOptional<FHit3D> SPhysics3DSubsystem::CastProxy(
    const FVector& From, const FVector& To, const b3ShapeProxy* Proxy, FEntity Ignored, uint64 Layers) const
{
    const FBody* const Skipped = FindBody(Ignored);
    const FVector Path = To - From;
    const LBox3DLibrary::FCast Cast = LBox3DLibrary::Cast(b3LoadWorldId(WorldId), Origin, From, Path, Proxy,
        LBox3DLibrary::GetQueryFilter(Layers), Skipped != nullptr ? Skipped->BodyId : 0);
    const FEntity Entity = Cast.bHit ? FindShapeEntity(b3StoreShapeId(Cast.Shape)) : FEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    FHit3D Hit;
    Hit.Entity = Entity;
    Hit.Point = LBox3DLibrary::FromPosition(Origin, Cast.Point);
    Hit.Normal = LBox3DLibrary::FromDirection(Cast.Normal);
    Hit.Distance = Path.Length() * Cast.Fraction;
    return Hit;
}

TArray<FEntity> SPhysics3DSubsystem::OverlapProxy(const FVector& Center, const b3ShapeProxy& Proxy, uint64 Layers) const
{
    TArray<uint64> Shapes;
    b3World_OverlapShape(b3LoadWorldId(WorldId), LBox3DLibrary::ToPosition(Origin, Center), &Proxy,
        LBox3DLibrary::GetQueryFilter(Layers), &LBox3DLibrary::OnOverlap, &Shapes);
    TArray<FEntity> Found;
    for (const uint64 Shape : Shapes)
    {
        if (const FEntity Entity = FindShapeEntity(Shape); Entity.IsValid())
        {
            Found.AddUnique(Entity);
        }
    }
    return Found;
}

TOptional<FCharacterBody> SPhysics3DSubsystem::FindCharacterBody(FEntity Entity) const
{
    const CCollider3DComponent* const Collider = Entity.FindComponent<CCollider3DComponent>();
    const CBody3DComponent* const Body = Entity.FindComponent<CBody3DComponent>();
    if (Collider == nullptr || Body == nullptr || Collider->Shape != ECollider3DShape::Capsule || Body->Type != EBody3DType::Kinematic)
    {
        return {};
    }
    const CCollider3DComponent Capsule = GetScaledCollider(*Collider, Entity.ComputeWorldTransform().Scale);
    return FCharacterBody(Capsule.Radius, Capsule.Height, Capsule.Offset, Body->GravityScale);
}

FCharacterMoved SPhysics3DSubsystem::MoveCharacter(const FCharacterMove& Move, float DeltaTime) const
{
    const FBody* const Own = FindBody(Move.Character);
    const MCapsuleSpace3D Space(*this, b3LoadWorldId(WorldId), Origin, Own != nullptr ? Own->BodyId : 0, Move);
    return MCharacterMover(Space, Move).Run(DeltaTime);
}

TOptional<float> SPhysics3DSubsystem::Push(FEntity Entity, const FVector& Direction, float Speed, float MostImpulse)
{
    const CBody3DComponent* const Body = Entity.FindComponent<CBody3DComponent>();
    if (Body == nullptr || Body->Type != EBody3DType::Dynamic)
    {
        return {};
    }
    const float Before = FVector::DotProduct(Body->Velocity, Direction);
    if (Speed > Before)
    {
        AddImpulse(Entity, Direction * LMathLibrary::Min((Speed - Before) * GetMass(Entity), MostImpulse));
    }
    return Before;
}

TOptional<FLooseBody> SPhysics3DSubsystem::FindLooseBody(FEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    const CBody3DComponent* const Settings = Entity.FindComponent<CBody3DComponent>();
    if (Body == nullptr || !Body->bEnabled || Settings == nullptr || Settings->Type != EBody3DType::Dynamic)
    {
        return {};
    }
    const b3BodyId Id = b3LoadBodyId(Body->BodyId);
    FLooseBody Found;
    Found.bRests = !b3Body_IsAwake(Id);
    Found.Place.Location = LBox3DLibrary::FromPosition(Origin, b3Body_GetPosition(Id));
    Found.Place.Rotation = LBox3DLibrary::FromQuat(b3Body_GetRotation(Id));
    Found.Middle = LBox3DLibrary::FromPosition(Origin, b3Body_GetWorldCenterOfMass(Id));
    Found.Mass = b3Body_GetMass(Id);
    Found.Velocity = Settings->Velocity;
    Found.Turning = Settings->AngularVelocity;
    Found.GravityScale = Settings->GravityScale;
    bool bFirst = true;
    for (const b3ShapeId Shape : LBox3DLibrary::GetShapes(Id))
    {
        // The other kinds are only for what never moves
        b3AABB Box;
        switch (b3Shape_GetType(Shape))
        {
        case b3_sphereShape:
        {
            const b3Sphere Sphere = b3Shape_GetSphere(Shape);
            Box = b3ComputeSphereAABB(&Sphere, b3Transform_identity);
            break;
        }
        case b3_capsuleShape:
        {
            const b3Capsule Capsule = b3Shape_GetCapsule(Shape);
            Box = b3ComputeCapsuleAABB(&Capsule, b3Transform_identity);
            break;
        }
        case b3_hullShape: Box = b3ComputeHullAABB(b3Shape_GetHull(Shape), b3Transform_identity); break;
        default:           continue;
        }
        const FVector Low = LBox3DLibrary::FromMeters(Box.lowerBound);
        const FVector High = LBox3DLibrary::FromMeters(Box.upperBound);
        Found.Min = bFirst ? Low : FVector::Min(Found.Min, Low);
        Found.Max = bFirst ? High : FVector::Max(Found.Max, High);
        bFirst = false;
    }
    return Found;
}

uint64 SPhysics3DSubsystem::GetLayerMask(FStringView Layer) const
{
    const int32 Index = LayerNames.Find(Layer);
    if (Index == IndexNone)
    {
        return 0;
    }
    return Index < MaxLayers ? uint64{1} << Index : uint64{1};
}

uint64 SPhysics3DSubsystem::AddLayer(FStringView Layer)
{
    // Past the last bit, a new name shares Default's, said once for each name
    if (!LayerNames.Contains(Layer))
    {
        if (LayerNames.Num() >= MaxLayers)
        {
            LLogLibrary::Error(LogPhysics3D,
                "The collider layer '{}' is one too many: there can be {} layers. It shares the layer Default.", Layer,
                MaxLayers);
        }
        LayerNames.Add(FString(Layer));
    }
    return GetLayerMask(Layer);
}

int32 SPhysics3DSubsystem::GetShapeCount(FEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetShapeCount(b3LoadBodyId(Body->BodyId)) : 0;
}

float SPhysics3DSubsystem::GetMass(FEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetMass(b3LoadBodyId(Body->BodyId)) : 0.0f;
}

void SPhysics3DSubsystem::AddBodies(MWorld&, const FVector& Min, const FVector& Max, TArray<FSolidBody>& Out) const
{
    for (const FEntity Entity : OverlapBox((Min + Max) * 0.5f, Max - Min, FQuat()))
    {
        const CCollider3DComponent* const Found = Entity.FindComponent<CCollider3DComponent>();
        const CTransformComponent* const Where = Entity.FindComponent<CTransformComponent>();
        if (Found == nullptr || Where == nullptr)
        {
            continue;
        }
        const CCollider3DComponent Collider = GetScaledCollider(*Found, Where->World.Scale);
        const auto GetPlace = [&Collider](const FTransform& Transform)
        {
            FTransform Place = Transform;
            Place.Scale = FVector::One();
            Place.Location = Place.TransformPosition(Collider.Offset);
            return Place;
        };
        FSolidBody Body;
        Body.Entity = Entity;
        Body.Now = GetPlace(Where->World);
        Body.Before = Where->bMoved ? GetPlace(Where->PreviousWorld) : Body.Now;
        switch (Collider.Shape)
        {
        case ECollider3DShape::Sphere: Body.Radius = Collider.Radius; break;
        case ECollider3DShape::Box:    Body.HalfSize = Collider.Size * 0.5f; break;
        case ECollider3DShape::Capsule:
            Body.Radius = Collider.Radius;
            Body.HalfLength = LMathLibrary::Max(Collider.Height * 0.5f - Collider.Radius, 0.0f);
            break;
        default: continue;
        }
        Out.Add(Body);
    }
}
