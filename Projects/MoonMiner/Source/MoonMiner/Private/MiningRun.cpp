#include "MiningRun.h"

void FMiningRun::Reset(uint64 Seed)
{
    Random = FRandomStream(Seed);

    Ship = FShip();
    Ship.Angle = FMath::Pi / 2.0f;
    Ship.PreviousAngle = Ship.Angle;

    Rocks.Clear();
    Debris.Clear();
    SpawnRocks();
    SpawnDebris();

    MiningRockIndex.Reset();
    MiningTimer = 0.0f;
    Oxygen = MaxOxygen;
    TimeLeft = RunLength;
    CarriedOre = 0;
    BankedOre = 0;
    End = ERunEnd::None;
    HitCooldownLeft = 0.0f;
    HitFlashTime = 0.0f;
    BankFlashTime = 0.0f;
    LastBankedOre = 0;
}

void FMiningRun::Step(const FShipControls& Controls, float DeltaTime)
{
    if (End != ERunEnd::None)
    {
        return;
    }

    HitCooldownLeft = FMath::Max(0.0f, HitCooldownLeft - DeltaTime);
    HitFlashTime = FMath::Max(0.0f, HitFlashTime - DeltaTime);
    BankFlashTime = FMath::Max(0.0f, BankFlashTime - DeltaTime);

    StepShip(Controls, DeltaTime);
    StepRocks(DeltaTime);
    StepDebris(DeltaTime);
    CollideShip();
    StepMining(Controls.bMine, DeltaTime);
    StepOxygenAndTime(DeltaTime);
}

const FOreRock* FMiningRun::GetMiningTarget() const
{
    return MiningRockIndex.IsSet() ? &Rocks[MiningRockIndex.GetValue()] : nullptr;
}

const FOreRock* FMiningRun::GetRockInRange() const
{
    const TOptional<int32> Index = FindRockInRange();
    return Index.IsSet() ? &Rocks[Index.GetValue()] : nullptr;
}

bool FMiningRun::IsShipInBase() const
{
    return Ship.Position.LengthSquared() <= BaseRadius * BaseRadius;
}

void FMiningRun::StepShip(const FShipControls& Controls, float DeltaTime)
{
    Ship.PreviousPosition = Ship.Position;
    Ship.PreviousAngle = Ship.Angle;

    Ship.Angle += FMath::Clamp(Controls.Turn, -1.0f, 1.0f) * FMath::DegreesToRadians(ShipTurnRateDegrees) * DeltaTime;

    Ship.bThrusting = Controls.bThrust;
    if (Controls.bThrust)
    {
        Ship.Velocity += FVector2::FromAngle(Ship.Angle) * (ShipThrust * DeltaTime);
    }
    else
    {
        Ship.Velocity *= FMath::Exp(-ShipDrag * DeltaTime);
    }

    if (Controls.bBrake)
    {
        const float Speed = Ship.Velocity.Length();
        const float NewSpeed = FMath::Max(0.0f, Speed - ShipBrake * DeltaTime);
        Ship.Velocity = Ship.Velocity.GetSafeNormal() * NewSpeed;
    }

    const float Speed = Ship.Velocity.Length();
    if (Speed > ShipTopSpeed)
    {
        Ship.Velocity *= ShipTopSpeed / Speed;
    }

    Ship.Position += Ship.Velocity * DeltaTime;

    // The world edge is a wall
    const float Limit = WorldHalfSize - ShipRadius;
    if (FMath::Abs(Ship.Position.X) > Limit)
    {
        Ship.Position.X = FMath::Clamp(Ship.Position.X, -Limit, Limit);
        Ship.Velocity.X = -Ship.Velocity.X * ShipBounce;
    }
    if (FMath::Abs(Ship.Position.Y) > Limit)
    {
        Ship.Position.Y = FMath::Clamp(Ship.Position.Y, -Limit, Limit);
        Ship.Velocity.Y = -Ship.Velocity.Y * ShipBounce;
    }
}

void FMiningRun::StepRocks(float DeltaTime)
{
    for (FOreRock& Rock : Rocks)
    {
        Rock.PreviousPosition = Rock.Position;
        Rock.PreviousAngle = Rock.Angle;
        Rock.Position += Rock.Velocity * DeltaTime;
        Rock.Angle += Rock.SpinRate * DeltaTime;

        // Rocks turn back before they reach the base, so the way home stays open
        const float ClearDistance = BaseRadius + Rock.Radius + 150.0f;
        if (Rock.Position.LengthSquared() < ClearDistance * ClearDistance && FVector2::DotProduct(Rock.Velocity, Rock.Position) < 0.0f)
        {
            const FVector2 Outward = Rock.Position.GetSafeNormal();
            Rock.Velocity -= Outward * (2.0f * FVector2::DotProduct(Rock.Velocity, Outward));
        }

        const float Limit = WorldHalfSize - Rock.Radius;
        if (FMath::Abs(Rock.Position.X) > Limit)
        {
            Rock.Position.X = FMath::Clamp(Rock.Position.X, -Limit, Limit);
            Rock.Velocity.X = -Rock.Velocity.X;
        }
        if (FMath::Abs(Rock.Position.Y) > Limit)
        {
            Rock.Position.Y = FMath::Clamp(Rock.Position.Y, -Limit, Limit);
            Rock.Velocity.Y = -Rock.Velocity.Y;
        }
    }
}

void FMiningRun::StepDebris(float DeltaTime)
{
    for (FDebris& Piece : Debris)
    {
        Piece.PreviousPosition = Piece.Position;
        Piece.PreviousAngle = Piece.Angle;
        Piece.Position += Piece.Velocity * DeltaTime;
        Piece.Angle += Piece.SpinRate * DeltaTime;

        bool bWrapped = false;
        if (FMath::Abs(Piece.Position.X) > WorldHalfSize)
        {
            Piece.Position.X -= 2.0f * WorldHalfSize * (Piece.Position.X > 0.0f ? 1.0f : -1.0f);
            bWrapped = true;
        }
        if (FMath::Abs(Piece.Position.Y) > WorldHalfSize)
        {
            Piece.Position.Y -= 2.0f * WorldHalfSize * (Piece.Position.Y > 0.0f ? 1.0f : -1.0f);
            bWrapped = true;
        }

        // A wrapped piece jumps; blending across the world would draw it in between
        if (bWrapped)
        {
            Piece.PreviousPosition = Piece.Position;
        }
    }
}

void FMiningRun::CollideShip()
{
    for (const FOreRock& Rock : Rocks)
    {
        const FVector2 Offset = Ship.Position - Rock.Position;
        const float MinDistance = ShipRadius + Rock.Radius;
        if (Offset.LengthSquared() >= MinDistance * MinDistance)
        {
            continue;
        }

        const FVector2 Normal = Offset.IsNearlyZero() ? FVector2{0.0f, 1.0f} : Offset.GetSafeNormal();
        Ship.Position = Rock.Position + Normal * MinDistance;
        const float Approach = FVector2::DotProduct(Ship.Velocity - Rock.Velocity, Normal);
        if (Approach < 0.0f)
        {
            Ship.Velocity -= Normal * ((1.0f + ShipBounce) * Approach);
        }
    }

    for (FDebris& Piece : Debris)
    {
        const FVector2 Offset = Ship.Position - Piece.Position;
        const float MinDistance = ShipRadius + DebrisRadius;
        if (HitCooldownLeft > 0.0f || Offset.LengthSquared() >= MinDistance * MinDistance)
        {
            continue;
        }

        const FVector2 Normal = Offset.IsNearlyZero() ? FVector2{0.0f, 1.0f} : Offset.GetSafeNormal();
        Ship.Velocity += Normal * DebrisPush;
        Piece.Velocity -= Normal * (2.0f * FVector2::DotProduct(Piece.Velocity, Normal));
        Oxygen = FMath::Max(0.0f, Oxygen - DebrisHitOxygen);
        HitCooldownLeft = HitCooldown;
        HitFlashTime = HitFlashLength;
    }
}

void FMiningRun::StepMining(bool bMining, float DeltaTime)
{
    const TOptional<int32> InRange = bMining ? FindRockInRange() : TOptional<int32>();
    if (!InRange.IsSet())
    {
        MiningRockIndex.Reset();
        MiningTimer = 0.0f;
        return;
    }

    if (!MiningRockIndex.IsSet() || MiningRockIndex.GetValue() != InRange.GetValue())
    {
        MiningTimer = 0.0f;
    }
    MiningRockIndex = InRange;

    MiningTimer += DeltaTime;
    FOreRock& Rock = Rocks[InRange.GetValue()];
    while (MiningTimer >= MiningInterval && Rock.Ore > 0)
    {
        MiningTimer -= MiningInterval;
        --Rock.Ore;
        ++CarriedOre;
    }

    if (Rock.Ore == 0)
    {
        Rocks.RemoveAtSwap(InRange.GetValue());
        MiningRockIndex.Reset();
        MiningTimer = 0.0f;
    }
}

void FMiningRun::StepOxygenAndTime(float DeltaTime)
{
    if (IsShipInBase())
    {
        Oxygen = FMath::Min(MaxOxygen, Oxygen + OxygenRefill * DeltaTime);
        if (CarriedOre > 0)
        {
            BankedOre += CarriedOre;
            LastBankedOre = CarriedOre;
            CarriedOre = 0;
            BankFlashTime = BankFlashLength;
        }
    }
    else
    {
        const float Use = OxygenUse + (Ship.bThrusting ? ThrustOxygenUse : 0.0f);
        Oxygen = FMath::Max(0.0f, Oxygen - Use * DeltaTime);
    }

    TimeLeft = FMath::Max(0.0f, TimeLeft - DeltaTime);

    // Ore still in the ship is lost; only banked ore counts
    if (Oxygen <= 0.0f)
    {
        End = ERunEnd::OutOfOxygen;
        CarriedOre = 0;
    }
    else if (TimeLeft <= 0.0f)
    {
        End = ERunEnd::OutOfTime;
        CarriedOre = 0;
    }
}

TOptional<int32> FMiningRun::FindRockInRange() const
{
    TOptional<int32> Closest;
    float ClosestGap = MiningRange;
    for (int32 Index = 0; Index < Rocks.Num(); ++Index)
    {
        const float Gap = FVector2::Distance(Ship.Position, Rocks[Index].Position) - Rocks[Index].Radius;
        if (Gap <= ClosestGap)
        {
            ClosestGap = Gap;
            Closest = Index;
        }
    }
    return Closest;
}

void FMiningRun::SpawnRocks()
{
    // Base ore of a small, medium and large rock. Rocks at the world edge hold three times as much
    static constexpr int32 BaseOre[] = {2, 4, 6};
    static constexpr float Radii[] = {45.0f, 75.0f, 105.0f};

    for (int32 Count = 0; Count < RockCount; ++Count)
    {
        FOreRock Rock;
        Rock.Size = static_cast<ERockSize>(Random.IntInRange(0, 2));
        Rock.Radius = Radii[static_cast<int32>(Rock.Size)];

        // A few tries to keep a gap to the other rocks; a crowded spot is fine after that
        for (int32 Attempt = 0; Attempt < 20; ++Attempt)
        {
            Rock.Position = RandomPointAwayFromBase(RockClearRadius);
            bool bTooClose = false;
            for (const FOreRock& Other : Rocks)
            {
                const float Gap = Rock.Radius + Other.Radius + RockSpacing;
                bTooClose = bTooClose || FVector2::DistanceSquared(Rock.Position, Other.Position) < Gap * Gap;
            }
            if (!bTooClose)
            {
                break;
            }
        }

        const float Distance = Rock.Position.Length();
        const float DistanceFraction = FMath::Clamp((Distance - RockClearRadius) / (WorldHalfSize - RockClearRadius), 0.0f, 1.0f);
        const int32 Ore = BaseOre[static_cast<int32>(Rock.Size)];
        Rock.StartOre = Ore + static_cast<int32>(FMath::Floor(static_cast<float>(Ore) * 2.0f * DistanceFraction + 0.5f));
        Rock.Ore = Rock.StartOre;

        Rock.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(0.0f, RockMaxDrift);
        Rock.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        Rock.SpinRate = Random.FloatInRange(-0.4f, 0.4f);
        Rock.PreviousPosition = Rock.Position;
        Rock.PreviousAngle = Rock.Angle;
        Rocks.Add(Rock);
    }
}

void FMiningRun::SpawnDebris()
{
    for (int32 Count = 0; Count < DebrisCount; ++Count)
    {
        FDebris Piece;
        Piece.Position = RandomPointAwayFromBase(RockClearRadius + 300.0f);
        Piece.PreviousPosition = Piece.Position;
        Piece.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(DebrisMinSpeed, DebrisMaxSpeed);
        Piece.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        Piece.PreviousAngle = Piece.Angle;
        Piece.SpinRate = Random.FloatInRange(-3.0f, 3.0f);
        Debris.Add(Piece);
    }
}

FVector2 FMiningRun::RandomPointAwayFromBase(float MinDistance)
{
    const float Edge = WorldHalfSize - 150.0f;
    while (true)
    {
        const FVector2 Point{Random.FloatInRange(-Edge, Edge), Random.FloatInRange(-Edge, Edge)};
        if (Point.LengthSquared() >= MinDistance * MinDistance)
        {
            return Point;
        }
    }
}
