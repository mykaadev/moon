#include "MiningRun.h"

#include "World/Components.h"
#include "World/TopDownPlane.h"

// The rules of a run, step by step. Each system below runs one of these, in a fixed order;
// together they are one step of the run. Rocks and debris are handled in the run's order
class FMiningRules final
{
public: // Functions
    FMiningRules() = delete;

    /** The state of the world's run, or null when the world has none */
    [[nodiscard]] static FMiningRunComponent* FindRun(MWorld& World)
    {
        FMiningRunComponent* Found = nullptr;
        World.Each<FMiningRunComponent>([&Found](FEntity, FMiningRunComponent& Run)
        {
            Found = &Run;
        });
        return Found;
    }

    /** The world's run while it goes on, or null */
    [[nodiscard]] static FMiningRunComponent* FindActiveRun(MWorld& World)
    {
        FMiningRunComponent* const Run = FindRun(World);
        return Run != nullptr && Run->End == ERunEnd::None ? Run : nullptr;
    }

    /** Counts down the hit cooldown and the flashes */
    static void StepClocks(FMiningRunComponent& Run, float DeltaTime)
    {
        Run.HitCooldownLeft = FMath::Max(0.0f, Run.HitCooldownLeft - DeltaTime);
        Run.HitFlashTime = FMath::Max(0.0f, Run.HitFlashTime - DeltaTime);
        Run.BankFlashTime = FMath::Max(0.0f, Run.BankFlashTime - DeltaTime);
    }

    /** Turns, thrusts, brakes and moves the ship, and bounces it off the world edge */
    static void StepShip(FShip& Ship, const FShipControls& Controls, float DeltaTime)
    {
        Ship.PreviousPosition = Ship.Position;
        Ship.PreviousAngle = Ship.Angle;

        Ship.Angle += FMath::Clamp(Controls.Turn, -1.0f, 1.0f) * FMath::DegreesToRadians(FMiningRun::ShipTurnRateDegrees) * DeltaTime;

        Ship.bThrusting = Controls.bThrust;
        if (Controls.bThrust)
        {
            Ship.Velocity += FVector2::FromAngle(Ship.Angle) * (FMiningRun::ShipThrust * DeltaTime);
        }
        else
        {
            Ship.Velocity *= FMath::Exp(-FMiningRun::ShipDrag * DeltaTime);
        }

        if (Controls.bBrake)
        {
            const float Speed = Ship.Velocity.Length();
            const float NewSpeed = FMath::Max(0.0f, Speed - FMiningRun::ShipBrake * DeltaTime);
            Ship.Velocity = Ship.Velocity.GetSafeNormal() * NewSpeed;
        }

        const float Speed = Ship.Velocity.Length();
        if (Speed > FMiningRun::ShipTopSpeed)
        {
            Ship.Velocity *= FMiningRun::ShipTopSpeed / Speed;
        }

        Ship.Position += Ship.Velocity * DeltaTime;

        // The world edge is a wall
        const float Limit = FMiningRun::WorldHalfSize - FMiningRun::ShipRadius;
        if (FMath::Abs(Ship.Position.X) > Limit)
        {
            Ship.Position.X = FMath::Clamp(Ship.Position.X, -Limit, Limit);
            Ship.Velocity.X = -Ship.Velocity.X * FMiningRun::ShipBounce;
        }
        if (FMath::Abs(Ship.Position.Y) > Limit)
        {
            Ship.Position.Y = FMath::Clamp(Ship.Position.Y, -Limit, Limit);
            Ship.Velocity.Y = -Ship.Velocity.Y * FMiningRun::ShipBounce;
        }
    }

    /** Drifts and spins a rock, turns it back before the base, and bounces it off the world edge */
    static void StepRock(FOreRock& Rock, float DeltaTime)
    {
        Rock.PreviousPosition = Rock.Position;
        Rock.PreviousAngle = Rock.Angle;
        Rock.Position += Rock.Velocity * DeltaTime;
        Rock.Angle += Rock.SpinRate * DeltaTime;

        // Rocks turn back before they reach the base, so the way home stays open
        const float ClearDistance = FMiningRun::BaseRadius + Rock.Radius + 150.0f;
        if (Rock.Position.LengthSquared() < ClearDistance * ClearDistance && FVector2::DotProduct(Rock.Velocity, Rock.Position) < 0.0f)
        {
            const FVector2 Outward = Rock.Position.GetSafeNormal();
            Rock.Velocity -= Outward * (2.0f * FVector2::DotProduct(Rock.Velocity, Outward));
        }

        const float Limit = FMiningRun::WorldHalfSize - Rock.Radius;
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

    /** Moves and spins a piece of debris, and wraps it around the world edge. Returns true when it wrapped */
    static bool StepDebris(FDebris& Piece, float DeltaTime)
    {
        Piece.PreviousPosition = Piece.Position;
        Piece.PreviousAngle = Piece.Angle;
        Piece.Position += Piece.Velocity * DeltaTime;
        Piece.Angle += Piece.SpinRate * DeltaTime;

        bool bWrapped = false;
        if (FMath::Abs(Piece.Position.X) > FMiningRun::WorldHalfSize)
        {
            Piece.Position.X -= 2.0f * FMiningRun::WorldHalfSize * (Piece.Position.X > 0.0f ? 1.0f : -1.0f);
            bWrapped = true;
        }
        if (FMath::Abs(Piece.Position.Y) > FMiningRun::WorldHalfSize)
        {
            Piece.Position.Y -= 2.0f * FMiningRun::WorldHalfSize * (Piece.Position.Y > 0.0f ? 1.0f : -1.0f);
            bWrapped = true;
        }

        // A wrapped piece jumps; blending across the world would draw it in between
        if (bWrapped)
        {
            Piece.PreviousPosition = Piece.Position;
        }
        return bWrapped;
    }

    /** Pushes the ship out of rocks, and lets debris hit it */
    static void CollideShip(FMiningRunComponent& Run)
    {
        FShip& Ship = Run.Ship.Get<FShipComponent>().Ship;
        for (const FEntity RockEntity : Run.Rocks)
        {
            const FOreRock& Rock = RockEntity.Get<FRockComponent>().Rock;
            const FVector2 Offset = Ship.Position - Rock.Position;
            const float MinDistance = FMiningRun::ShipRadius + Rock.Radius;
            if (Offset.LengthSquared() >= MinDistance * MinDistance)
            {
                continue;
            }

            const FVector2 Normal = Offset.IsNearlyZero() ? FVector2{0.0f, 1.0f} : Offset.GetSafeNormal();
            Ship.Position = Rock.Position + Normal * MinDistance;
            const float Approach = FVector2::DotProduct(Ship.Velocity - Rock.Velocity, Normal);
            if (Approach < 0.0f)
            {
                Ship.Velocity -= Normal * ((1.0f + FMiningRun::ShipBounce) * Approach);
            }
        }

        for (const FEntity DebrisEntity : Run.Debris)
        {
            FDebris& Piece = DebrisEntity.Get<FDebrisComponent>().Piece;
            const FVector2 Offset = Ship.Position - Piece.Position;
            const float MinDistance = FMiningRun::ShipRadius + FMiningRun::DebrisRadius;
            if (Run.HitCooldownLeft > 0.0f || Offset.LengthSquared() >= MinDistance * MinDistance)
            {
                continue;
            }

            const FVector2 Normal = Offset.IsNearlyZero() ? FVector2{0.0f, 1.0f} : Offset.GetSafeNormal();
            Ship.Velocity += Normal * FMiningRun::DebrisPush;
            Piece.Velocity -= Normal * (2.0f * FVector2::DotProduct(Piece.Velocity, Normal));
            Run.Oxygen = FMath::Max(0.0f, Run.Oxygen - FMiningRun::DebrisHitOxygen);
            Run.HitCooldownLeft = FMiningRun::HitCooldown;
            Run.HitFlashTime = FMiningRun::HitFlashLength;
        }
    }

    /** Takes ore from the rock in range while the laser is on, and removes rocks that run out */
    static void StepMining(FMiningRunComponent& Run, bool bMining, float DeltaTime)
    {
        const TOptional<int32> InRange = bMining ? FindRockInRange(Run) : TOptional<int32>();
        if (!InRange.IsSet())
        {
            Run.MiningRock = FEntity();
            Run.MiningTimer = 0.0f;
            return;
        }

        const FEntity RockEntity = Run.Rocks[InRange.GetValue()];
        if (Run.MiningRock != RockEntity)
        {
            Run.MiningTimer = 0.0f;
        }
        Run.MiningRock = RockEntity;

        Run.MiningTimer += DeltaTime;
        FOreRock& Rock = RockEntity.Get<FRockComponent>().Rock;
        while (Run.MiningTimer >= FMiningRun::MiningInterval && Rock.Ore > 0)
        {
            Run.MiningTimer -= FMiningRun::MiningInterval;
            --Rock.Ore;
            ++Run.CarriedOre;
        }

        if (Rock.Ore == 0)
        {
            Run.Rocks.RemoveAtSwap(InRange.GetValue());
            RockEntity.Destroy();
            Run.MiningRock = FEntity();
            Run.MiningTimer = 0.0f;
        }
    }

    /** Uses or refills oxygen, banks ore at the base, counts the time down, and ends the run */
    static void StepOxygenAndTime(FMiningRunComponent& Run, float DeltaTime)
    {
        const FShip& Ship = Run.Ship.Get<FShipComponent>().Ship;
        if (IsInBase(Ship))
        {
            Run.Oxygen = FMath::Min(FMiningRun::MaxOxygen, Run.Oxygen + FMiningRun::OxygenRefill * DeltaTime);
            if (Run.CarriedOre > 0)
            {
                Run.BankedOre += Run.CarriedOre;
                Run.LastBankedOre = Run.CarriedOre;
                Run.CarriedOre = 0;
                Run.BankFlashTime = FMiningRun::BankFlashLength;
            }
        }
        else
        {
            const float Use = FMiningRun::OxygenUse + (Ship.bThrusting ? FMiningRun::ThrustOxygenUse : 0.0f);
            Run.Oxygen = FMath::Max(0.0f, Run.Oxygen - Use * DeltaTime);
        }

        Run.TimeLeft = FMath::Max(0.0f, Run.TimeLeft - DeltaTime);

        // Ore still in the ship is lost; only banked ore counts
        if (Run.Oxygen <= 0.0f)
        {
            Run.End = ERunEnd::OutOfOxygen;
            Run.CarriedOre = 0;
        }
        else if (Run.TimeLeft <= 0.0f)
        {
            Run.End = ERunEnd::OutOfTime;
            Run.CarriedOre = 0;
        }
    }

    /** The index in the run's rocks of the rock that the laser would mine: the nearest within range, the later one of two equally near */
    [[nodiscard]] static TOptional<int32> FindRockInRange(const FMiningRunComponent& Run)
    {
        const FShip& Ship = Run.Ship.Get<FShipComponent>().Ship;
        TOptional<int32> Closest;
        float ClosestGap = FMiningRun::MiningRange;
        for (int32 Index = 0; Index < Run.Rocks.Num(); ++Index)
        {
            const FOreRock& Rock = Run.Rocks[Index].Get<FRockComponent>().Rock;
            const float Gap = FVector2::Distance(Ship.Position, Rock.Position) - Rock.Radius;
            if (Gap <= ClosestGap)
            {
                ClosestGap = Gap;
                Closest = Index;
            }
        }
        return Closest;
    }

    /** True when Ship is inside the base ring */
    [[nodiscard]] static bool IsInBase(const FShip& Ship)
    {
        return Ship.Position.LengthSquared() <= FMiningRun::BaseRadius * FMiningRun::BaseRadius;
    }

    /** A random point at least MinDistance from the base and away from the world edge */
    [[nodiscard]] static FVector2 RandomPointAwayFromBase(FRandomStream& Random, float MinDistance)
    {
        const float Edge = FMiningRun::WorldHalfSize - 150.0f;
        while (true)
        {
            const FVector2 Point{Random.FloatInRange(-Edge, Edge), Random.FloatInRange(-Edge, Edge)};
            if (Point.LengthSquared() >= MinDistance * MinDistance)
            {
                return Point;
            }
        }
    }

    /** The rocks of a new run, in order, from Random */
    [[nodiscard]] static TArray<FOreRock> MakeRocks(FRandomStream& Random)
    {
        // Base ore of a small, medium and large rock. Rocks at the world edge hold three times as much
        static constexpr int32 BaseOre[] = {2, 4, 6};
        static constexpr float Radii[] = {45.0f, 75.0f, 105.0f};

        TArray<FOreRock> Rocks;
        for (int32 Count = 0; Count < FMiningRun::RockCount; ++Count)
        {
            FOreRock Rock;
            Rock.Size = static_cast<ERockSize>(Random.IntInRange(0, 2));
            Rock.Radius = Radii[static_cast<int32>(Rock.Size)];

            // A few tries to keep a gap to the other rocks; a crowded spot is fine after that
            for (int32 Attempt = 0; Attempt < 20; ++Attempt)
            {
                Rock.Position = RandomPointAwayFromBase(Random, FMiningRun::RockClearRadius);
                bool bTooClose = false;
                for (const FOreRock& Other : Rocks)
                {
                    const float Gap = Rock.Radius + Other.Radius + FMiningRun::RockSpacing;
                    bTooClose = bTooClose || FVector2::DistanceSquared(Rock.Position, Other.Position) < Gap * Gap;
                }
                if (!bTooClose)
                {
                    break;
                }
            }

            const float Distance = Rock.Position.Length();
            const float DistanceFraction = FMath::Clamp((Distance - FMiningRun::RockClearRadius) / (FMiningRun::WorldHalfSize - FMiningRun::RockClearRadius), 0.0f, 1.0f);
            const int32 Ore = BaseOre[static_cast<int32>(Rock.Size)];
            Rock.StartOre = Ore + static_cast<int32>(FMath::Floor(static_cast<float>(Ore) * 2.0f * DistanceFraction + 0.5f));
            Rock.Ore = Rock.StartOre;

            Rock.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(0.0f, FMiningRun::RockMaxDrift);
            Rock.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
            Rock.SpinRate = Random.FloatInRange(-0.4f, 0.4f);
            Rock.PreviousPosition = Rock.Position;
            Rock.PreviousAngle = Rock.Angle;
            Rocks.Add(Rock);
        }
        return Rocks;
    }

    /** The debris of a new run, in order, from Random */
    [[nodiscard]] static TArray<FDebris> MakeDebris(FRandomStream& Random)
    {
        TArray<FDebris> Debris;
        for (int32 Count = 0; Count < FMiningRun::DebrisCount; ++Count)
        {
            FDebris Piece;
            Piece.Position = RandomPointAwayFromBase(Random, FMiningRun::RockClearRadius + 300.0f);
            Piece.PreviousPosition = Piece.Position;
            Piece.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(FMiningRun::DebrisMinSpeed, FMiningRun::DebrisMaxSpeed);
            Piece.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
            Piece.PreviousAngle = Piece.Angle;
            Piece.SpinRate = Random.FloatInRange(-3.0f, 3.0f);
            Debris.Add(Piece);
        }
        return Debris;
    }

    /** A transform at a 2D position, facing a 2D angle */
    [[nodiscard]] static FTransform MakeTransform(FVector2 Position, float Angle)
    {
        return {FTopDownPlane::FromPlane(Position), FTopDownPlane::FromPlaneAngle(Angle), FVector::One()};
    }
};

// Counts down the hit cooldown and the flashes: the first part of a step
class MMiningClockSystem final : public MSystem
{
public: // Functions
    /** Runs the first part of a step */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        if (FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World))
        {
            FMiningRules::StepClocks(*Run, FixedDeltaTime);
        }
    }
};

// Moves the ship from its controls
class MMiningShipSystem final : public MSystem
{
public: // Functions
    /** Moves the ship */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        if (FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World))
        {
            FShipComponent& Ship = Run->Ship.Get<FShipComponent>();
            FMiningRules::StepShip(Ship.Ship, Ship.Controls, FixedDeltaTime);
        }
    }
};

// Drifts the rocks and moves the debris, in the run's order
class MMiningFieldSystem final : public MSystem
{
public: // Functions
    /** Moves the rocks, then the debris */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World);
        if (Run == nullptr)
        {
            return;
        }
        for (const FEntity Rock : Run->Rocks)
        {
            FMiningRules::StepRock(Rock.Get<FRockComponent>().Rock, FixedDeltaTime);
        }
        for (const FEntity Piece : Run->Debris)
        {
            if (FMiningRules::StepDebris(Piece.Get<FDebrisComponent>().Piece, FixedDeltaTime))
            {
                Piece.Get<FTransformComponent>().bTeleport = true;
            }
        }
    }
};

// Pushes the ship out of rocks and lets debris hit it
class MMiningCollisionSystem final : public MSystem
{
public: // Functions
    /** Collides the ship with the rocks and the debris */
    void OnFixedUpdate(MWorld& World, float) override
    {
        if (FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World))
        {
            FMiningRules::CollideShip(*Run);
        }
    }
};

// Mines the rock in range while the laser is on
class MMiningLaserSystem final : public MSystem
{
public: // Functions
    /** Takes ore from the rock in range */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        if (FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World))
        {
            FMiningRules::StepMining(*Run, Run->Ship.Get<FShipComponent>().Controls.bMine, FixedDeltaTime);
        }
    }
};

// Uses and refills oxygen, banks ore, counts the time, and ends the run: the last part of a step
class MMiningOxygenSystem final : public MSystem
{
public: // Functions
    /** Runs the last part of a step */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        if (FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World))
        {
            FMiningRules::StepOxygenAndTime(*Run, FixedDeltaTime);
        }
    }
};

// Places the entities where the rules put them: their transforms follow their 2D positions
// and angles, so the world draws them there. The rules never read the transforms back
class MMiningPlacementSystem final : public MSystem
{
public: // Functions
    /** Writes the transforms of the ship, the rocks and the debris */
    void OnFixedUpdate(MWorld& World, float) override
    {
        World.Each<FShipComponent, FTransformComponent>([](FEntity, const FShipComponent& Ship, FTransformComponent& Transform)
        {
            Transform.Local = FMiningRules::MakeTransform(Ship.Ship.Position, Ship.Ship.Angle);
        });
        World.Each<FRockComponent, FTransformComponent>([](FEntity, const FRockComponent& Rock, FTransformComponent& Transform)
        {
            Transform.Local = FMiningRules::MakeTransform(Rock.Rock.Position, Rock.Rock.Angle);
        });
        World.Each<FDebrisComponent, FTransformComponent>([](FEntity, const FDebrisComponent& Piece, FTransformComponent& Transform)
        {
            Transform.Local = FMiningRules::MakeTransform(Piece.Piece.Position, Piece.Piece.Angle);
        });
    }
};

FMiningRun::FMiningRun(MWorld& InWorld)
    : World(InWorld)
{
}

void FMiningRun::AddSystems(MWorld& World)
{
    // The same order as one step of the rules: clocks, ship, field, collisions, laser, oxygen and time
    World.AddSystem<MMiningClockSystem>(ETickGroup::PrePhysics);
    World.AddSystem<MMiningShipSystem>(ETickGroup::PrePhysics);
    World.AddSystem<MMiningFieldSystem>(ETickGroup::PrePhysics);
    World.AddSystem<MMiningCollisionSystem>(ETickGroup::PrePhysics);
    World.AddSystem<MMiningLaserSystem>(ETickGroup::PrePhysics);
    World.AddSystem<MMiningOxygenSystem>(ETickGroup::PrePhysics);
    World.AddSystem<MMiningPlacementSystem>(ETickGroup::PostPhysics);
}

void FMiningRun::Reset(uint64 Seed)
{
    // The last run's entities go first, with their children
    if (RunEntity.IsValid())
    {
        const FMiningRunComponent& Old = RunEntity.Get<FMiningRunComponent>();
        Old.Ship.Destroy();
        for (const FEntity Rock : Old.Rocks)
        {
            Rock.Destroy();
        }
        for (const FEntity Piece : Old.Debris)
        {
            Piece.Destroy();
        }
        Base.Destroy();
        RunEntity.Destroy();
    }

    RunEntity = World.CreateEntity("Run");
    FMiningRunComponent& Run = RunEntity.Add<FMiningRunComponent>();
    Run.Random = FRandomStream(Seed);

    FShip Ship;
    Ship.Angle = FMath::Pi / 2.0f;
    Ship.PreviousAngle = Ship.Angle;
    Run.Ship = World.CreateEntity("Ship");
    Run.Ship.Add<FShipComponent>({.Ship = Ship, .Controls = {}});
    Run.Ship.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Ship.Position, Ship.Angle)});

    for (const FOreRock& Rock : FMiningRules::MakeRocks(Run.Random))
    {
        const FEntity Entity = World.CreateEntity("Rock");
        Entity.Add<FRockComponent>({.Rock = Rock});
        Entity.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Rock.Position, Rock.Angle)});
        Run.Rocks.Add(Entity);
    }
    for (const FDebris& Piece : FMiningRules::MakeDebris(Run.Random))
    {
        const FEntity Entity = World.CreateEntity("Debris");
        Entity.Add<FDebrisComponent>({.Piece = Piece});
        Entity.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Piece.Position, Piece.Angle)});
        Run.Debris.Add(Entity);
    }

    Base = World.CreateEntity("Base");
    Base.Add<FTransformComponent>();

    Run.Oxygen = MaxOxygen;
    Run.TimeLeft = RunLength;
}

void FMiningRun::SetControls(const FShipControls& Controls)
{
    GetState().Ship.Get<FShipComponent>().Controls = Controls;
}

const FShip& FMiningRun::GetShip() const
{
    return GetState().Ship.Get<FShipComponent>().Ship;
}

TArray<FOreRock> FMiningRun::GetRocks() const
{
    TArray<FOreRock> Rocks;
    for (const FEntity Rock : GetState().Rocks)
    {
        Rocks.Add(Rock.Get<FRockComponent>().Rock);
    }
    return Rocks;
}

TArray<FDebris> FMiningRun::GetDebris() const
{
    TArray<FDebris> Debris;
    for (const FEntity Piece : GetState().Debris)
    {
        Debris.Add(Piece.Get<FDebrisComponent>().Piece);
    }
    return Debris;
}

const FMiningRunComponent& FMiningRun::GetState() const
{
    ENGINE_CHECKF(RunEntity.IsValid(), "FMiningRun::Reset must run before the run is read.");
    return RunEntity.Get<FMiningRunComponent>();
}

const FOreRock* FMiningRun::GetMiningTarget() const
{
    const FRockComponent* const Rock = GetState().MiningRock.Find<FRockComponent>();
    return Rock != nullptr ? &Rock->Rock : nullptr;
}

const FOreRock* FMiningRun::GetRockInRange() const
{
    const TOptional<int32> Index = FMiningRules::FindRockInRange(GetState());
    return Index.IsSet() ? &GetState().Rocks[Index.GetValue()].Get<FRockComponent>().Rock : nullptr;
}

bool FMiningRun::IsShipInBase() const
{
    return FMiningRules::IsInBase(GetShip());
}
