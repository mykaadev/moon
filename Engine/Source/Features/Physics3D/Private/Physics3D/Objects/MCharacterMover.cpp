#include "Physics3D/Objects/MCharacterMover.h"

/** How many times a move turns along what it meets before it ends */
static constexpr int32 MaxSlides = 5;

/** The most planes one place gathers: enough for any corner of a level */
static constexpr int32 MaxPlanes = 32;

/** A move this short counts as none, in centimeters */
static constexpr float LeastMove = 0.05f;

/** How much smaller than the capsule the ground-finding ball is, so it never starts in a wall */
static constexpr float Skin = 2.0f;

/** How far below its feet the ground still holds a capsule that comes down, in centimeters */
static constexpr float LandingDistance = 2.0f;

/** How far it looks ahead for a step that it just touches, in centimeters */
static constexpr float LeastStride = 5.0f;

/** The least upward part of the direction from an edge to a capsule standing on it */
static constexpr float LeastEdgeUp = 0.2f;

MCharacterMover::MCharacterMover(
    b3WorldId InWorld, const FDoubleVector& InOrigin, uint64 InIgnoredBody, const FCharacterMove3D& InMove)
    : World(InWorld),
      Origin(InOrigin),
      IgnoredBody(InIgnoredBody),
      Move(InMove),
      Location(InMove.Location),
      Velocity(InMove.Velocity)
{
    const float HalfLine = LMathLibrary::Max(Move.Height * 0.5f - Move.Radius, 0.1f);
    Capsule.center1 = LBox3DLibrary::ToMeters(FVector::Up() * -HalfLine);
    Capsule.center2 = LBox3DLibrary::ToMeters(FVector::Up() * HalfLine);
    Capsule.radius = LBox3DLibrary::ToMeters(Move.Radius);
    Filter = LBox3DLibrary::GetQueryFilter(Move.Layers);
    StandableUp = LMathLibrary::Cos(LMathLibrary::DegreesToRadians(Move.MaxSlope));
}

void MCharacterMover::Run(float DeltaTime)
{
    if (Move.Carried != FVector::Zero())
    {
        Location = Slide(Location, Move.Carried, false);
    }
    if (Move.bOnGround)
    {
        Walk(DeltaTime);
    }
    else
    {
        Fly(DeltaTime);
    }
}

void MCharacterMover::Walk(float DeltaTime)
{
    Velocity.Z = 0.0f;
    const FVector Start = Location;
    const FVector Level = Velocity * DeltaTime;

    // Along the ground it stands on, so it keeps its speed uphill
    FVector Delta = Level;
    if (const TOptional<FStand> Stand = Drop(Start, LandingDistance); Stand.IsSet() && Stand->Ground.Normal.Z >= StandableUp)
    {
        const FVector& Facing = Stand->Ground.Normal;
        Delta.Z = -(Facing.X * Level.X + Facing.Y * Level.Y) / Facing.Z;
    }
    Location = Slide(Start, Delta, true);
    FVector Clipped = Clip(Velocity);

    // Stopped short: perhaps by a step low enough to walk up
    const float Wanted = Level.Length();
    const FVector Along = Level.GetSafeNormal();
    const float Reached = FVector::DotProduct(Location - Start, Along);
    if (Reached < Wanted - LeastMove)
    {
        TOptional<FStand> Step = StepUp(Start, Level);
        if (!Step.IsSet() && Wanted < LeastStride)
        {
            Step = StepUp(Start, Along * LeastStride);
        }
        if (Step.IsSet() && FVector::DotProduct(Step->Location - Start, Along) > Reached + LeastMove)
        {
            Location = Step->Location;
            Clipped = Velocity;
        }
    }
    Velocity = FVector(Clipped.X, Clipped.Y, 0.0f);

    // Down with the ground where it falls away, such as a slope or a stair
    if (const TOptional<FStand> Stand = Drop(Location, LMathLibrary::Max(Move.StepHeight, LandingDistance)); Stand.IsSet())
    {
        Location = Stand->Location;
        Ground = Stand->Ground;
    }
}

void MCharacterMover::Fly(float DeltaTime)
{
    // Sideways first, where a slope too steep to stand on is a wall
    const FVector Level = FVector(Velocity.X, Velocity.Y, 0.0f);
    Location = Slide(Location, Level * DeltaTime, true);
    const FVector Along = Clip(Level);

    // It stands on the first ground below; going up, only ground it runs into
    const bool bRising = Velocity.Z > 0.0f;
    const float Fallen = bRising ? 0.0f : -Velocity.Z * DeltaTime;
    if (const TOptional<FStand> Stand = Drop(Location, Fallen + LandingDistance);
        Stand.IsSet() && (!bRising || FVector::DotProduct(Along + FVector::Up() * Velocity.Z, Stand->Ground.Normal) < 0.0f))
    {
        Location = Stand->Location;
        Ground = Stand->Ground;
        Velocity = FVector(Along.X, Along.Y, 0.0f);
        return;
    }
    const FVector Upward = FVector::Up() * Velocity.Z;
    Location = Slide(Location, Upward * DeltaTime, false);
    Velocity = FVector(Along.X, Along.Y, 0.0f) + Clip(Upward);
}

TOptional<MCharacterMover::FStand> MCharacterMover::StepUp(const FVector& From, const FVector& Delta)
{
    // Up as far as there is room, over, then down onto the step
    const TArray<FMet> Before = Touches;
    const FVector Raised = Slide(From, FVector::Up() * Move.StepHeight, false);
    const float Rise = Raised.Z - From.Z;
    const FVector Over = Slide(FVector(From.X, From.Y, Raised.Z), Delta, true);
    Touches = Before;
    const TOptional<FStand> Stand = Rise > LeastMove ? Drop(Over, Rise + LandingDistance) : TOptional<FStand>();

    // The round foot could roll onto a step a little too tall: the place it touches decides
    const float Feet = From.Z - Move.Height * 0.5f;
    return Stand.IsSet() && Stand->Ground.Point.Z <= Feet + Move.StepHeight + LeastMove ? Stand : TOptional<FStand>();
}

FVector MCharacterMover::Slide(const FVector& From, const FVector& Delta, bool bWalking)
{
    const FVector Target = From + Delta;
    FVector Place = From;
    for (int32 Turn = 0; Turn < MaxSlides; ++Turn)
    {
        GatherPlanes(Place, bWalking);
        YieldCeilings(Target - Place);
        const b3Vec3 Wanted = LBox3DLibrary::ToMeters(Target - Place);
        const b3Vec3 Allowed = b3SolvePlanes(Wanted, Planes.GetData(), Planes.Num()).delta;
        const float Fraction = b3World_CastMover(
            World, LBox3DLibrary::ToPosition(Origin, Place), &Capsule, Allowed, Filter,
            [](b3ShapeId Shape, void* Context)
            {
                return LBox3DLibrary::Stops(Shape, static_cast<const MCharacterMover*>(Context)->IgnoredBody);
            },
            this);
        KeepTouches();
        const FVector Moved = LBox3DLibrary::FromMeters(Allowed) * Fraction;
        Place += Moved;
        if (Moved.LengthSquared() < LeastMove * LeastMove)
        {
            break;
        }
    }
    return Place;
}

TOptional<MCharacterMover::FStand> MCharacterMover::Drop(const FVector& From, float Distance) const
{
    // A ball a little smaller than the capsule's foot goes down to the first surface
    const b3Vec3 Center = b3Vec3(0.0f, 0.0f, 0.0f);
    b3ShapeProxy Ball;
    Ball.points = &Center;
    Ball.count = 1;
    Ball.radius = LBox3DLibrary::ToMeters(LMathLibrary::Max(Move.Radius - Skin, Move.Radius * 0.5f));
    const FVector Foot = From + LBox3DLibrary::FromMeters(Capsule.center1);
    const float Reach = Distance + Skin;
    const LBox3DLibrary::FCast Hit = LBox3DLibrary::Cast(World, Origin, Foot, FVector::Up() * -Reach, &Ball, Filter, IgnoredBody);
    if (!Hit.bHit)
    {
        return {};
    }
    FStand Stand;
    Stand.Ground.Shape = b3StoreShapeId(Hit.Shape);
    Stand.Ground.Point = LBox3DLibrary::FromPosition(Origin, Hit.Point);
    Stand.Ground.Normal = LBox3DLibrary::FromDirection(Hit.Normal);
    const float ContactUp = Stand.Ground.Normal.Z;
    const FVector Facing = GetFacing(Stand.Ground);
    const bool bFacesUp = Facing.Z >= StandableUp;
    if (ContactUp < LeastEdgeUp || (!bFacesUp && ContactUp < StandableUp))
    {
        return {};
    }
    Stand.Ground.Normal = bFacesUp ? Facing : Stand.Ground.Normal;

    // The capsule meets the surface before the ball does, the sooner the steeper it is
    const float Sooner = (Move.Radius - LBox3DLibrary::FromMeters(Ball.radius)) / ContactUp;
    Stand.Location = From - FVector::Up() * (Reach * Hit.Fraction - Sooner);
    return Stand;
}

FVector MCharacterMover::GetFacing(const FMet& Met) const
{
    const FVector Outward = FVector(Met.Normal.X, Met.Normal.Y, 0.0f).GetSafeNormal();
    const FVector Above = Met.Point - Outward + FVector::Up() * Skin;
    const LBox3DLibrary::FCast Face =
        LBox3DLibrary::Cast(World, Origin, Above, FVector::Up() * (-2.0f * Skin), nullptr, Filter, IgnoredBody);
    return Face.bHit ? LBox3DLibrary::FromDirection(Face.Normal) : Met.Normal;
}

bool MCharacterMover::IsWall(const FVector& Place, const FMet& Met) const
{
    if (Met.Normal.Z < StandableUp)
    {
        return true;
    }
    const float Feet = Place.Z - Move.Height * 0.5f;
    return Met.Point.Z > Feet + Move.StepHeight + LeastMove && FVector::DotProduct(GetFacing(Met), Met.Normal) < 0.99f;
}

void MCharacterMover::GatherPlanes(const FVector& Place, bool bWalking)
{
    Planes.SetNum(0);
    PlaneSources.SetNum(0);
    b3World_CollideMover(World, LBox3DLibrary::ToPosition(Origin, Place), &Capsule, Filter, &OnPlanes, this);
    for (int32 Index = 0; Index < Planes.Num(); ++Index)
    {
        FMet& Source = PlaneSources[Index];
        Source.Point += Place;
        if (!bWalking)
        {
            continue;
        }
        const FVector Upright = FVector(Source.Normal.X, Source.Normal.Y, 0.0f);
        const bool bWall = IsWall(Place, Source);
        Planes[Index].clipVelocity = bWall;
        if (bWall && Upright.LengthSquared() > 0.01f)
        {
            Planes[Index].plane.normal = LBox3DLibrary::ToDirection(Upright.GetSafeNormal());
        }
    }
}

void MCharacterMover::YieldCeilings(const FVector& Delta)
{
    for (b3CollisionPlane& Plane : Planes)
    {
        const FVector Normal = LBox3DLibrary::FromDirection(Plane.plane.normal);
        if (Move.bOnGround && Normal.Z < -StandableUp)
        {
            Plane.pushLimit = LBox3DLibrary::ToMeters(LMathLibrary::Max(-FVector::DotProduct(Delta, Normal), 0.0f));
        }
    }
}

bool MCharacterMover::OnPlanes(b3ShapeId Shape, const b3PlaneResult* Results, int Count, void* Context)
{
    MCharacterMover& Mover = *static_cast<MCharacterMover*>(Context);
    if (!LBox3DLibrary::Stops(Shape, Mover.IgnoredBody))
    {
        return true;
    }
    for (int32 Index = 0; Index < Count && Mover.Planes.Num() < MaxPlanes; ++Index)
    {
        FMet Source;
        Source.Shape = b3StoreShapeId(Shape);
        Source.Point = LBox3DLibrary::FromMeters(Results[Index].point);
        Source.Normal = LBox3DLibrary::FromDirection(Results[Index].plane.normal);

        b3CollisionPlane Plane;
        Plane.plane = Results[Index].plane;
        Plane.pushLimit = FLT_MAX;
        Plane.clipVelocity = true;
        Mover.Planes.Add(Plane);
        Mover.PlaneSources.Add(Source);
    }
    return Mover.Planes.Num() < MaxPlanes;
}

void MCharacterMover::KeepTouches()
{
    for (int32 Index = 0; Index < Planes.Num(); ++Index)
    {
        const FMet& Source = PlaneSources[Index];
        const bool bKnown = Touches.ContainsByPredicate([&Source](const FMet& Touch)
        {
            return Touch.Shape == Source.Shape;
        });
        if (Planes[Index].push > 0.0f && !bKnown)
        {
            Touches.Add(Source);
        }
    }
}

FVector MCharacterMover::Clip(const FVector& Value) const
{
    return LBox3DLibrary::FromMeters(b3ClipVector(LBox3DLibrary::ToMeters(Value), Planes.GetData(), Planes.Num()));
}
