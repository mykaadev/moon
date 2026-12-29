#include "Physics2D/Objects/MCapsuleSpace2D.h"

#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "World/Solids/Types/FCharacterMove.h"

/** The most planes one place gathers: enough for any corner of a level */
static constexpr int32 MaxPlanes = 32;

/** How deep the physics lets what it casts sink into what it meets, in centimeters */
static constexpr float SinkDepth = 0.5f;

MCapsuleSpace2D::MCapsuleSpace2D(const SPhysics2DSubsystem& InPhysics, b2WorldId InWorld, const FScenePlane& InPlane, uint64 InIgnoredBody,
    const FCharacterMove& Move)
    : Physics(InPhysics),
      World(InWorld),
      Plane(InPlane),
      IgnoredBody(InIgnoredBody),
      bDropsThrough(Move.bDropsThrough)
{
    // The physics wants two ends, so those of a circle are a millimeter apart
    const float HalfLine = Plane.Plane == EScenePlane::Side ? LMathLibrary::Max(Move.Height * 0.5f - Move.Radius, 0.1f) : 0.1f;
    Capsule.center1 = LBox2DLibrary::ToMeters(FVector2(0.0f, -HalfLine));
    Capsule.center2 = LBox2DLibrary::ToMeters(FVector2(0.0f, HalfLine));
    Capsule.radius = LBox2DLibrary::ToMeters(Move.Radius);
}

void MCapsuleSpace2D::GatherPlanes(const FVector& Place, TArray<FCapsulePlane>& Out) const
{
    struct FGather
    {
        const MCapsuleSpace2D& Space;
        TArray<FCapsulePlane>& Out;
    };
    FGather Gather = FGather(*this, Out);
    b2World_CollideMover(World, LBox2DLibrary::ToMeters(Plane.ToPlane(Place)), &Capsule, LBox2DLibrary::GetSolidFilter(),
        [](b2ShapeId Shape, const b2PlaneResult* Result, void* Context)
        {
            const FGather& To = *static_cast<const FGather*>(Context);
            const bool bStops = Result->hit && LBox2DLibrary::Stops(Shape, To.Space.IgnoredBody)
                && (!LBox2DLibrary::IsOneWay(Shape)
                    || (!To.Space.bDropsThrough
                        && LBox2DLibrary::StopsOneWay(LBox2DLibrary::FromDirection(Result->plane.normal), LBox2DLibrary::FromMeters(Result->plane.offset))));
            const FEntity Entity = bStops ? To.Space.Physics.FindShapeEntity(b2StoreShapeId(Shape)) : FEntity();
            if (Entity.IsValid())
            {
                const FScenePlane& On = To.Space.Plane;
                FCapsulePlane& Met = To.Out.Emplace();
                Met.Entity = Entity;
                Met.Point = On.FromPlane(LBox2DLibrary::FromMeters(Result->point));
                Met.Normal = On.FromPlane(LBox2DLibrary::FromDirection(Result->plane.normal));
                Met.Facing = Met.Normal;
                Met.Depth = LBox2DLibrary::FromMeters(Result->plane.offset);
            }
            return To.Out.Num() < MaxPlanes;
        }, &Gather);
}

float MCapsuleSpace2D::CastCapsule(const FVector& Place, const FVector& Delta) const
{
    // It leaves out what the capsule is in already, and so its own body; the planes hold it out of the rest
    const b2Pos Start = LBox2DLibrary::ToMeters(Plane.ToPlane(Place));
    const b2Vec2 Way = LBox2DLibrary::ToMeters(Plane.ToPlane(Delta));
    float Free = b2World_CastMover(World, Start, &Capsule, Way, LBox2DLibrary::GetSolidFilter(false));
    if (Way.y < 0.0f && !bDropsThrough)
    {
        // Only on the way down can something that is one way stop it
        const b2Vec2 Ends[] = {Capsule.center1, Capsule.center2};
        const b2ShapeProxy Shape = b2MakeProxy(Ends, 2, Capsule.radius);
        b2World_CastShape(World, Start, &Shape, Way, LBox2DLibrary::GetSolidFilter(true),
            [](b2ShapeId, b2Pos, b2Vec2 Normal, float Fraction, void* Context)
            {
                float& Kept = *static_cast<float*>(Context);
                Kept = Fraction > 0.0f && LBox2DLibrary::StopsOneWay(LBox2DLibrary::FromDirection(Normal), 0.0f) ? LMathLibrary::Min(Kept, Fraction) : Kept;
                return Kept;
            }, &Free);
    }
    return Free;
}

TOptional<FCapsuleHit> MCapsuleSpace2D::CastBall(const FVector& From, const FVector& Delta, float Radius) const
{
    struct FCast
    {
        uint64 IgnoredBody = 0;
        bool bDropsThrough = false;
        b2RayResult Closest = b2RayResult();
    };
    FCast Cast;
    Cast.IgnoredBody = IgnoredBody;
    Cast.bDropsThrough = bDropsThrough;
    Cast.Closest.fraction = 1.0f;
    const auto OnHit = [](b2ShapeId Shape, b2Pos Point, b2Vec2 Normal, float Fraction, void* Context)
    {
        FCast& Kept = *static_cast<FCast*>(Context);
        if (!LBox2DLibrary::Stops(Shape, Kept.IgnoredBody)
            || (LBox2DLibrary::IsOneWay(Shape) && (Kept.bDropsThrough || Fraction <= 0.0f || !LBox2DLibrary::StopsOneWay(LBox2DLibrary::FromDirection(Normal), 0.0f))))
        {
            return -1.0f;
        }

        // Shapes come in any order: the closest stays, and the way ends there
        if (!Kept.Closest.hit || Fraction < Kept.Closest.fraction)
        {
            Kept.Closest.shapeId = Shape;
            Kept.Closest.point = Point;
            Kept.Closest.normal = Normal;
            Kept.Closest.fraction = Fraction;
            Kept.Closest.hit = true;
        }
        return Kept.Closest.fraction;
    };
    const b2Pos Start = LBox2DLibrary::ToMeters(Plane.ToPlane(From));
    const b2Vec2 Way = LBox2DLibrary::ToMeters(Plane.ToPlane(Delta));
    if (Radius > 0.0f)
    {
        const b2Vec2 Center = b2Vec2(0.0f, 0.0f);
        const b2ShapeProxy Ball = b2MakeProxy(&Center, 1, LBox2DLibrary::ToMeters(Radius + SinkDepth));
        b2World_CastShape(World, Start, &Ball, Way, LBox2DLibrary::GetSolidFilter(), OnHit, &Cast);
    }
    else
    {
        b2World_CastRay(World, Start, Way, LBox2DLibrary::GetSolidFilter(), OnHit, &Cast);
    }
    if (!Cast.Closest.hit)
    {
        return {};
    }
    return FCapsuleHit(Physics.FindShapeEntity(b2StoreShapeId(Cast.Closest.shapeId)), Plane.FromPlane(LBox2DLibrary::FromMeters(Cast.Closest.point), Plane.GetDepth(From)),
        Plane.FromPlane(LBox2DLibrary::FromDirection(Cast.Closest.normal)), Cast.Closest.fraction);
}
