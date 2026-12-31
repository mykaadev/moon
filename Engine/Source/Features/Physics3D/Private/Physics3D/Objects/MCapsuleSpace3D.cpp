#include "Physics3D/Objects/MCapsuleSpace3D.h"

#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "World/Solids/Types/FCharacterMove.h"

/** The most planes one place gathers: enough for any corner of a level */
static constexpr int32 MaxPlanes = 32;

/** How deep the physics lets what it casts sink into what it meets, in centimeters */
static constexpr float SinkDepth = 0.5f;

MCapsuleSpace3D::MCapsuleSpace3D(const SPhysics3DSubsystem& InPhysics, b3WorldId InWorld, const FDoubleVector& InOrigin, uint64 InIgnoredBody,
    const FCharacterMove& Move)
    : Physics(InPhysics),
      World(InWorld),
      Origin(InOrigin),
      IgnoredBody(InIgnoredBody),
      Filter(LBox3DLibrary::GetQueryFilter(Move.Layers))
{
    const float HalfLine = LMathLibrary::Max(Move.Height * 0.5f - Move.Radius, 0.1f);
    Capsule.center1 = LBox3DLibrary::ToMeters(FVector::Up() * -HalfLine);
    Capsule.center2 = LBox3DLibrary::ToMeters(FVector::Up() * HalfLine);
    Capsule.radius = LBox3DLibrary::ToMeters(Move.Radius);
}

void MCapsuleSpace3D::GatherPlanes(const FVector& Place, TArray<FCapsulePlane>& Out) const
{
    struct FGather
    {
        const MCapsuleSpace3D& Space;
        TArray<FCapsulePlane>& Out;
    };
    FGather Gather = FGather(*this, Out);
    b3World_CollideMover(World, LBox3DLibrary::ToPosition(Origin, Place), &Capsule, Filter,
        [](b3ShapeId Shape, const b3PlaneResult* Results, int Count, void* Context)
        {
            const FGather& To = *static_cast<const FGather*>(Context);
            const FEntity Entity = LBox3DLibrary::Stops(Shape, To.Space.IgnoredBody) ? To.Space.Physics.FindShapeEntity(b3StoreShapeId(Shape)) : FEntity();
            for (int32 Index = 0; Index < Count && Entity.IsValid() && To.Out.Num() < MaxPlanes; ++Index)
            {
                FCapsulePlane& Plane = To.Out.Emplace();
                Plane.Entity = Entity;
                Plane.Point = LBox3DLibrary::FromMeters(Results[Index].point);
                Plane.Normal = LBox3DLibrary::FromDirection(Results[Index].plane.normal);
                Plane.Facing = Plane.Normal;
                Plane.Depth = LBox3DLibrary::FromMeters(Results[Index].plane.offset);
            }
            return To.Out.Num() < MaxPlanes;
        }, &Gather);
}

float MCapsuleSpace3D::CastCapsule(const FVector& Place, const FVector& Delta) const
{
    uint64 Ignored = IgnoredBody;
    return b3World_CastMover(World, LBox3DLibrary::ToPosition(Origin, Place), &Capsule, LBox3DLibrary::ToMeters(Delta), Filter,
        [](b3ShapeId Shape, void* Context) { return LBox3DLibrary::Stops(Shape, *static_cast<const uint64*>(Context)); }, &Ignored);
}

TOptional<FCapsuleHit> MCapsuleSpace3D::CastBall(const FVector& From, const FVector& Delta, float Radius) const
{
    const b3Vec3 Center = b3Vec3(0.0f, 0.0f, 0.0f);
    b3ShapeProxy Ball;
    Ball.points = &Center;
    Ball.count = 1;
    Ball.radius = LBox3DLibrary::ToMeters(Radius + SinkDepth);
    const LBox3DLibrary::FCast Hit = LBox3DLibrary::Cast(World, Origin, From, Delta, Radius > 0.0f ? &Ball : nullptr, Filter, IgnoredBody);
    if (!Hit.bHit)
    {
        return {};
    }
    return FCapsuleHit(Physics.FindShapeEntity(b3StoreShapeId(Hit.Shape)), LBox3DLibrary::FromPosition(Origin, Hit.Point),
        LBox3DLibrary::FromDirection(Hit.Normal), Hit.Fraction);
}
