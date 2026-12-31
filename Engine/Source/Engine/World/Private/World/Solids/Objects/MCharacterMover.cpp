#include "World/Solids/Objects/MCharacterMover.h"

/** How many times a move turns along what it meets before it ends */
static constexpr int32 MaxSlides = 5;

/** How many times the planes around it push it until they agree, and how far they may still be apart then, in centimeters */
static constexpr int32 MaxPushes = 20;
static constexpr float PushSlack = 0.5f;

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

MCharacterMover::MCharacterMover(const ICapsuleSpace& InSpace, const FCharacterMove& InMove)
    : Space(InSpace),
      Move(InMove),
      Location(InMove.Location),
      Velocity(InMove.Velocity)
{
    StandableUp = LMathLibrary::Cos(LMathLibrary::DegreesToRadians(Move.MaxSlope));
}

FCharacterMoved MCharacterMover::Run(float DeltaTime)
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
    return GetMoved();
}

FCharacterMoved MCharacterMover::RunWithoutGround(float DeltaTime)
{
    // Nothing pulls it off the plane
    Velocity.Z = 0.0f;
    Location = Slide(Location, Move.Carried + Velocity * DeltaTime, false);
    Velocity = Clip(Velocity);
    FCharacterMoved Moved = GetMoved();
    Moved.bOnGround = true;
    return Moved;
}

FCharacterMoved MCharacterMover::GetMoved() const
{
    FCharacterMoved Moved;
    Moved.Location = Location;
    Moved.Velocity = Velocity;
    Moved.bOnGround = Ground.Entity.IsValid();
    Moved.Ground = Ground;
    Moved.Touches = Touches;
    return Moved;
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
    const TArray<FCharacterTouch> Before = Touches;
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
        const FVector Allowed = Solve(Target - Place);
        KeepTouches();
        const FVector Moved = Allowed * Space.CastCapsule(Place, Allowed);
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
    const float Ball = LMathLibrary::Max(Move.Radius - Skin, Move.Radius * 0.5f);
    const FVector Foot = From - FVector::Up() * LMathLibrary::Max(Move.Height * 0.5f - Move.Radius, 0.0f);
    const float Reach = Distance + Skin;
    const TOptional<FCapsuleHit> Hit = Space.CastBall(Foot, FVector::Up() * -Reach, Ball);
    if (!Hit.IsSet())
    {
        return {};
    }
    FStand Stand;
    Stand.Ground = FCharacterTouch(Hit->Entity, Hit->Point, Hit->Normal);
    const float ContactUp = Hit->Normal.Z;
    const FVector Facing = GetFacing(Stand.Ground);
    const bool bFacesUp = Facing.Z >= StandableUp;
    if (ContactUp < LeastEdgeUp || (!bFacesUp && ContactUp < StandableUp))
    {
        return {};
    }
    Stand.Ground.Normal = bFacesUp ? Facing : Stand.Ground.Normal;

    // The capsule meets the surface before the ball does, the sooner the steeper it is
    const float Sooner = (Move.Radius - Ball) / ContactUp;
    Stand.Location = From - FVector::Up() * (Reach * Hit->Fraction - Sooner);
    return Stand;
}

FVector MCharacterMover::GetFacing(const FCharacterTouch& Met) const
{
    const FVector Outward = FVector(Met.Normal.X, Met.Normal.Y, 0.0f).GetSafeNormal();
    const FVector Above = Met.Point - Outward + FVector::Up() * Skin;
    const TOptional<FCapsuleHit> Face = Space.CastBall(Above, FVector::Up() * (-2.0f * Skin), 0.0f);
    return Face.IsSet() ? Face->Normal : Met.Normal;
}

bool MCharacterMover::IsWall(const FVector& Place, const FCapsulePlane& Plane) const
{
    if (Plane.Facing.Z < StandableUp)
    {
        return true;
    }
    const FCharacterTouch Met = FCharacterTouch(Plane.Entity, Place + Plane.Point, Plane.Facing);
    const float Feet = Place.Z - Move.Height * 0.5f;
    return Met.Point.Z > Feet + Move.StepHeight + LeastMove && FVector::DotProduct(GetFacing(Met), Met.Normal) < 0.99f;
}

void MCharacterMover::GatherPlanes(const FVector& Place, bool bWalking)
{
    Planes.SetNum(0);
    Space.GatherPlanes(Place, Planes);
    for (int32 Index = 0; Index < Planes.Num() && bWalking; ++Index)
    {
        FCapsulePlane& Plane = Planes[Index];
        const FVector Upright = FVector(Plane.Facing.X, Plane.Facing.Y, 0.0f);
        Plane.bStops = IsWall(Place, Plane);
        if (Plane.bStops && Upright.LengthSquared() > 0.01f)
        {
            Plane.Normal = Upright.GetSafeNormal();
        }
    }
}

void MCharacterMover::YieldCeilings(const FVector& Delta)
{
    for (FCapsulePlane& Plane : Planes)
    {
        if (Move.bOnGround && Plane.Normal.Z < -StandableUp)
        {
            Plane.MostPush = LMathLibrary::Max(-FVector::DotProduct(Delta, Plane.Normal), 0.0f);
        }
    }
}

void MCharacterMover::KeepTouches()
{
    for (const FCapsulePlane& Plane : Planes)
    {
        const bool bKnown = Touches.ContainsByPredicate([&Plane](const FCharacterTouch& Touch)
        {
            return Touch.Entity == Plane.Entity;
        });
        if (Plane.Push > 0.0f && !bKnown)
        {
            Touches.Add(FCharacterTouch(Plane.Entity, Location + Plane.Point, Plane.Facing));
        }
    }
}

FVector MCharacterMover::Solve(const FVector& Delta)
{
    FVector Solved = Delta;
    for (int32 Turn = 0; Turn < MaxPushes; ++Turn)
    {
        // Each plane pushes as far as it needs beyond what the others did, and takes back what it does not need any more
        float Changed = 0.0f;
        for (FCapsulePlane& Plane : Planes)
        {
            const float Needed = Plane.Depth - PushSlack - FVector::DotProduct(Solved, Plane.Normal);
            const float Push = LMathLibrary::Clamp(Plane.Push + Needed, 0.0f, Plane.MostPush);
            Solved += Plane.Normal * (Push - Plane.Push);
            Changed += LMathLibrary::Abs(Push - Plane.Push);
            Plane.Push = Push;
        }
        if (Changed < PushSlack)
        {
            break;
        }
    }
    return Solved;
}

FVector MCharacterMover::Clip(const FVector& Value) const
{
    FVector Clipped = Value;
    for (const FCapsulePlane& Plane : Planes)
    {
        if (Plane.Push > 0.0f && Plane.bStops)
        {
            Clipped -= Plane.Normal * LMathLibrary::Min(FVector::DotProduct(Clipped, Plane.Normal), 0.0f);
        }
    }
    return Clipped;
}
