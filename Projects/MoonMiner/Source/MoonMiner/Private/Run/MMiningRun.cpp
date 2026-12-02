#include "Run/MMiningRun.h"

#include "Physics2D/MPhysics2D.h"
#include "Components/Data/Components.h"
#include "World/Library/FTopDownPlane.h"

// The rules of a run, step by step. Each behaviour below runs one of these, in a fixed order;
// together with the physics, they are one step of the run. The physics moves the ship, the
// rocks and the debris, and bounces the ship off the rocks and the walls; the rules steer them
// by their velocities. Rocks and debris are handled in the run's order
class FMiningRules final
{
public: // Functions
    FMiningRules() = delete;

    /** The state of the world's run, or null when the world has none */
    [[nodiscard]] static FMiningRunComponent* FindRun(MWorld& World)
    {
        FMiningRunComponent* Found = nullptr;
        World.Each<FMiningRunComponent>([&Found](MEntity, FMiningRunComponent& Run)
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

    /** Where Entity is on the run's 2D plane, in centimeters */
    [[nodiscard]] static FVector2 GetPosition(MEntity Entity) { return FTopDownPlane::ToPlane(Entity.Get<FTransformComponent>().Local.Location); }

    /** Where Entity was at the previous step, for smooth drawing */
    [[nodiscard]] static FVector2 GetPreviousPosition(MEntity Entity) { return FTopDownPlane::ToPlane(Entity.Get<FTransformComponent>().PreviousWorld.Location); }

    /** Which way Entity faces on the 2D plane, in radians */
    [[nodiscard]] static float GetAngle(MEntity Entity) { return FTopDownPlane::ToPlaneAngle(Entity.Get<FTransformComponent>().Local.Rotation); }

    /** Moves Entity to Position on the 2D plane at once; the physics takes it from there */
    static void SetPosition(MEntity Entity, FVector2 Position)
    {
        FTransformComponent& Transform = Entity.Get<FTransformComponent>();
        Transform.Local.Location = FTopDownPlane::FromPlane(Position, Transform.Local.Location.Z);
    }

    /** Turns, thrusts and brakes the ship by its velocity; the physics moves it, and bounces it off the walls and the rocks */
    static void StepShip(MEntity ShipEntity, float DeltaTime)
    {
        FShipComponent& Ship = ShipEntity.Get<FShipComponent>();
        FBody2DComponent& Body = ShipEntity.Get<FBody2DComponent>();
        const FShipControls& Controls = Ship.Controls;

        Body.AngularVelocity = FMath::Clamp(Controls.Turn, -1.0f, 1.0f) * MMiningRun::ShipTurnRateDegrees;

        Ship.bThrusting = Controls.bThrust;
        if (Controls.bThrust)
        {
            Body.Velocity += FVector2::FromAngle(GetAngle(ShipEntity)) * (MMiningRun::ShipThrust * DeltaTime);
        }
        else
        {
            Body.Velocity *= FMath::Exp(-MMiningRun::ShipDrag * DeltaTime);
        }

        if (Controls.bBrake)
        {
            const float Speed = Body.Velocity.Length();
            const float NewSpeed = FMath::Max(0.0f, Speed - MMiningRun::ShipBrake * DeltaTime);
            Body.Velocity = Body.Velocity.GetSafeNormal() * NewSpeed;
        }

        const float Speed = Body.Velocity.Length();
        if (Speed > MMiningRun::ShipTopSpeed)
        {
            Body.Velocity *= MMiningRun::ShipTopSpeed / Speed;
        }
    }

    /** Turns a rock back before it reaches the base, and back from the world edge; the physics drifts and spins it */
    static void StepRock(MEntity RockEntity)
    {
        const float Radius = RockEntity.Get<FRockComponent>().Radius;
        FBody2DComponent& Body = RockEntity.Get<FBody2DComponent>();
        FVector2 Position = GetPosition(RockEntity);

        // Rocks turn back before they reach the base, so the way home stays open
        const float ClearDistance = MMiningRun::BaseRadius + Radius + 150.0f;
        if (Position.LengthSquared() < ClearDistance * ClearDistance && FVector2::DotProduct(Body.Velocity, Position) < 0.0f)
        {
            const FVector2 Outward = Position.GetSafeNormal();
            Body.Velocity -= Outward * (2.0f * FVector2::DotProduct(Body.Velocity, Outward));
        }

        // The walls stop only the ship; a rock turns back at the edge by this rule
        const float Limit = MMiningRun::WorldHalfSize - Radius;
        bool bMoved = false;
        if (FMath::Abs(Position.X) > Limit)
        {
            Position.X = FMath::Clamp(Position.X, -Limit, Limit);
            Body.Velocity.X = -Body.Velocity.X;
            bMoved = true;
        }
        if (FMath::Abs(Position.Y) > Limit)
        {
            Position.Y = FMath::Clamp(Position.Y, -Limit, Limit);
            Body.Velocity.Y = -Body.Velocity.Y;
            bMoved = true;
        }
        if (bMoved)
        {
            SetPosition(RockEntity, Position);
        }
    }

    /** Wraps a piece of debris around the world edge; the physics moves and spins it */
    static void StepDebris(MEntity Piece)
    {
        FVector2 Position = GetPosition(Piece);
        bool bWrapped = false;
        if (FMath::Abs(Position.X) > MMiningRun::WorldHalfSize)
        {
            Position.X -= 2.0f * MMiningRun::WorldHalfSize * (Position.X > 0.0f ? 1.0f : -1.0f);
            bWrapped = true;
        }
        if (FMath::Abs(Position.Y) > MMiningRun::WorldHalfSize)
        {
            Position.Y -= 2.0f * MMiningRun::WorldHalfSize * (Position.Y > 0.0f ? 1.0f : -1.0f);
            bWrapped = true;
        }

        // A wrapped piece jumps; blending across the world would draw it in between
        if (bWrapped)
        {
            SetPosition(Piece, Position);
            Piece.Get<FTransformComponent>().bTeleport = true;
        }
    }

    /** Lets debris that touches the ship hit it, while the hit cooldown allows: it costs oxygen and pushes the two apart */
    static void HitShip(FMiningRunComponent& Run, const MPhysics2D& Physics)
    {
        const FVector2 ShipPosition = GetPosition(Run.Ship);
        FBody2DComponent& ShipBody = Run.Ship.Get<FBody2DComponent>();
        for (const MEntity Piece : Run.Debris)
        {
            if (Run.HitCooldownLeft > 0.0f || !Physics.IsTouching(Piece, Run.Ship))
            {
                continue;
            }

            const FVector2 Offset = ShipPosition - GetPosition(Piece);
            const FVector2 Normal = Offset.IsNearlyZero() ? FVector2{0.0f, 1.0f} : Offset.GetSafeNormal();
            FBody2DComponent& PieceBody = Piece.Get<FBody2DComponent>();
            ShipBody.Velocity += Normal * MMiningRun::DebrisPush;
            PieceBody.Velocity -= Normal * (2.0f * FVector2::DotProduct(PieceBody.Velocity, Normal));
            Run.Oxygen = FMath::Max(0.0f, Run.Oxygen - MMiningRun::DebrisHitOxygen);
            Run.HitCooldownLeft = MMiningRun::HitCooldown;
            Run.HitFlashTime = MMiningRun::HitFlashLength;
        }
    }

    /** The ship as its entity holds it */
    [[nodiscard]] static FShip ReadShip(MEntity Entity)
    {
        return {
            .Position = GetPosition(Entity),
            .PreviousPosition = GetPreviousPosition(Entity),
            .Velocity = Entity.Get<FBody2DComponent>().Velocity,
            .Angle = GetAngle(Entity),
            .bThrusting = Entity.Get<FShipComponent>().bThrusting,
        };
    }

    /** A rock as its entity holds it */
    [[nodiscard]] static FOreRock ReadRock(MEntity Entity)
    {
        const FRockComponent& Rock = Entity.Get<FRockComponent>();
        const FBody2DComponent& Body = Entity.Get<FBody2DComponent>();
        return {
            .Position = GetPosition(Entity),
            .PreviousPosition = GetPreviousPosition(Entity),
            .Velocity = Body.Velocity,
            .Angle = GetAngle(Entity),
            .SpinRate = FMath::DegreesToRadians(Body.AngularVelocity),
            .Size = Rock.Size,
            .Radius = Rock.Radius,
            .Ore = Rock.Ore,
            .StartOre = Rock.StartOre,
        };
    }

    /** A piece of debris as its entity holds it */
    [[nodiscard]] static FDebris ReadDebris(MEntity Entity)
    {
        const FBody2DComponent& Body = Entity.Get<FBody2DComponent>();
        return {
            .Position = GetPosition(Entity),
            .PreviousPosition = GetPreviousPosition(Entity),
            .Velocity = Body.Velocity,
            .Angle = GetAngle(Entity),
            .SpinRate = FMath::DegreesToRadians(Body.AngularVelocity),
        };
    }

    /** Takes ore from the rock in range while the laser is on, and removes rocks that run out */
    static void StepMining(FMiningRunComponent& Run, bool bMining, float DeltaTime)
    {
        const TOptional<int32> InRange = bMining ? FindRockInRange(Run) : TOptional<int32>();
        if (!InRange.IsSet())
        {
            Run.MiningRock = MEntity();
            Run.MiningTimer = 0.0f;
            return;
        }

        const MEntity RockEntity = Run.Rocks[InRange.GetValue()];
        if (Run.MiningRock != RockEntity)
        {
            Run.MiningTimer = 0.0f;
        }
        Run.MiningRock = RockEntity;

        Run.MiningTimer += DeltaTime;
        FRockComponent& Rock = RockEntity.Get<FRockComponent>();
        while (Run.MiningTimer >= MMiningRun::MiningInterval && Rock.Ore > 0)
        {
            Run.MiningTimer -= MMiningRun::MiningInterval;
            --Rock.Ore;
            ++Run.CarriedOre;
        }

        if (Rock.Ore == 0)
        {
            Run.Rocks.RemoveAtSwap(InRange.GetValue());
            RockEntity.Destroy();
            Run.MiningRock = MEntity();
            Run.MiningTimer = 0.0f;
        }
    }

    /** Uses or refills oxygen, banks ore at the base, counts the time down, and ends the run */
    static void StepOxygenAndTime(FMiningRunComponent& Run, float DeltaTime)
    {
        if (IsInBase(GetPosition(Run.Ship)))
        {
            Run.Oxygen = FMath::Min(MMiningRun::MaxOxygen, Run.Oxygen + MMiningRun::OxygenRefill * DeltaTime);
            if (Run.CarriedOre > 0)
            {
                Run.BankedOre += Run.CarriedOre;
                Run.LastBankedOre = Run.CarriedOre;
                Run.CarriedOre = 0;
                Run.BankFlashTime = MMiningRun::BankFlashLength;
            }
        }
        else
        {
            const float Use = MMiningRun::OxygenUse + (Run.Ship.Get<FShipComponent>().bThrusting ? MMiningRun::ThrustOxygenUse : 0.0f);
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
        const FVector2 ShipPosition = GetPosition(Run.Ship);
        TOptional<int32> Closest;
        float ClosestGap = MMiningRun::MiningRange;
        for (int32 Index = 0; Index < Run.Rocks.Num(); ++Index)
        {
            const MEntity Rock = Run.Rocks[Index];
            const float Gap = FVector2::Distance(ShipPosition, GetPosition(Rock)) - Rock.Get<FRockComponent>().Radius;
            if (Gap <= ClosestGap)
            {
                ClosestGap = Gap;
                Closest = Index;
            }
        }
        return Closest;
    }

    /** True when a ship at Position is inside the base ring */
    [[nodiscard]] static bool IsInBase(FVector2 Position)
    {
        return Position.LengthSquared() <= MMiningRun::BaseRadius * MMiningRun::BaseRadius;
    }

    /** A random point at least MinDistance from the base and away from the world edge */
    [[nodiscard]] static FVector2 RandomPointAwayFromBase(MRandomStream& Random, float MinDistance)
    {
        const float Edge = MMiningRun::WorldHalfSize - 150.0f;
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
    [[nodiscard]] static TArray<FOreRock> MakeRocks(MRandomStream& Random)
    {
        // Base ore of a small, medium and large rock. Rocks at the world edge hold three times as much
        static constexpr int32 BaseOre[] = {2, 4, 6};
        static constexpr float Radii[] = {45.0f, 75.0f, 105.0f};

        TArray<FOreRock> Rocks;
        for (int32 Count = 0; Count < MMiningRun::RockCount; ++Count)
        {
            FOreRock Rock;
            Rock.Size = static_cast<ERockSize>(Random.IntInRange(0, 2));
            Rock.Radius = Radii[static_cast<int32>(Rock.Size)];

            // A few tries to keep a gap to the other rocks; a crowded spot is fine after that
            for (int32 Attempt = 0; Attempt < 20; ++Attempt)
            {
                Rock.Position = RandomPointAwayFromBase(Random, MMiningRun::RockClearRadius);
                bool bTooClose = false;
                for (const FOreRock& Other : Rocks)
                {
                    const float Gap = Rock.Radius + Other.Radius + MMiningRun::RockSpacing;
                    bTooClose = bTooClose || FVector2::DistanceSquared(Rock.Position, Other.Position) < Gap * Gap;
                }
                if (!bTooClose)
                {
                    break;
                }
            }

            const float Distance = Rock.Position.Length();
            const float DistanceFraction = FMath::Clamp((Distance - MMiningRun::RockClearRadius) / (MMiningRun::WorldHalfSize - MMiningRun::RockClearRadius), 0.0f, 1.0f);
            const int32 Ore = BaseOre[static_cast<int32>(Rock.Size)];
            Rock.StartOre = Ore + static_cast<int32>(FMath::Floor(static_cast<float>(Ore) * 2.0f * DistanceFraction + 0.5f));
            Rock.Ore = Rock.StartOre;

            Rock.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(0.0f, MMiningRun::RockMaxDrift);
            Rock.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
            Rock.SpinRate = Random.FloatInRange(-0.4f, 0.4f);
            Rock.PreviousPosition = Rock.Position;
            Rocks.Add(Rock);
        }
        return Rocks;
    }

    /** The debris of a new run, in order, from Random */
    [[nodiscard]] static TArray<FDebris> MakeDebris(MRandomStream& Random)
    {
        TArray<FDebris> Debris;
        for (int32 Count = 0; Count < MMiningRun::DebrisCount; ++Count)
        {
            FDebris Piece;
            Piece.Position = RandomPointAwayFromBase(Random, MMiningRun::RockClearRadius + 300.0f);
            Piece.PreviousPosition = Piece.Position;
            Piece.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(MMiningRun::DebrisMinSpeed, MMiningRun::DebrisMaxSpeed);
            Piece.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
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
class MMiningClock final : public MBehaviour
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

// Steers the ship from its controls
class MMiningShip final : public MBehaviour
{
public: // Functions
    /** Steers the ship */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override
    {
        if (FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World))
        {
            FMiningRules::StepShip(Run->Ship, FixedDeltaTime);
        }
    }
};

// Turns the rocks back from the base and the edge, and wraps the debris, in the run's order
class MMiningField final : public MBehaviour
{
public: // Functions
    /** The rocks' rules, then the debris' */
    void OnFixedUpdate(MWorld& World, float) override
    {
        FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World);
        if (Run == nullptr)
        {
            return;
        }
        for (const MEntity Rock : Run->Rocks)
        {
            FMiningRules::StepRock(Rock);
        }
        for (const MEntity Piece : Run->Debris)
        {
            FMiningRules::StepDebris(Piece);
        }
    }
};

// Lets debris that the physics found touching the ship hit it
class MMiningHits final : public MBehaviour
{
public: // Functions
    /** Hits the ship with the debris that touches it */
    void OnFixedUpdate(MWorld& World, float) override
    {
        FMiningRunComponent* const Run = FMiningRules::FindActiveRun(World);
        const MPhysics2D* const Physics = World.GetSubsystem<MPhysics2D>();
        if (Run != nullptr && Physics != nullptr)
        {
            FMiningRules::HitShip(*Run, *Physics);
        }
    }
};

// Mines the rock in range while the laser is on
class MMiningLaser final : public MBehaviour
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
class MMiningOxygen final : public MBehaviour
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

MMiningRun::MMiningRun(MWorld& InWorld)
    : World(InWorld)
{
}

void MMiningRun::AddBehaviours(MWorld& World)
{
    // The physics moves the bodies; a world from the application has it already
    if (World.GetSubsystem<MPhysics2D>() == nullptr)
    {
        World.AddSubsystem<MPhysics2D>(ETickGroup::Physics);
    }

    // Before the physics: the clocks, the ship's controls, the rocks' and the debris' rules. After it: the hits, the laser, oxygen and time
    World.AddBehaviour<MMiningClock>(ETickGroup::PrePhysics);
    World.AddBehaviour<MMiningShip>(ETickGroup::PrePhysics);
    World.AddBehaviour<MMiningField>(ETickGroup::PrePhysics);
    World.AddBehaviour<MMiningHits>(ETickGroup::PostPhysics);
    World.AddBehaviour<MMiningLaser>(ETickGroup::PostPhysics);
    World.AddBehaviour<MMiningOxygen>(ETickGroup::PostPhysics);
}

void MMiningRun::Reset(uint64 Seed)
{
    // The last run's entities go first, with their children
    if (RunEntity.IsValid())
    {
        const FMiningRunComponent& Old = RunEntity.Get<FMiningRunComponent>();
        Old.Ship.Destroy();
        for (const MEntity Rock : Old.Rocks)
        {
            Rock.Destroy();
        }
        for (const MEntity Piece : Old.Debris)
        {
            Piece.Destroy();
        }
        for (const MEntity Wall : Old.Walls)
        {
            Wall.Destroy();
        }
        Base.Destroy();
        RunEntity.Destroy();
    }

    RunEntity = World.CreateEntity("Run");
    FMiningRunComponent& Run = RunEntity.Add<FMiningRunComponent>();
    Run.Random = MRandomStream(Seed);

    // The ship: a dynamic body that bounces off the rocks and the walls. Without friction, a bump never turns it
    Run.Ship = World.CreateEntity("Ship");
    Run.Ship.Add<FShipComponent>();
    Run.Ship.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(FVector2::Zero(), FMath::Pi / 2.0f)});
    Run.Ship.Add<FBody2DComponent>({.Type = EBody2DType::Dynamic});
    Run.Ship.Add<FCollider2DComponent>({.Radius = ShipRadius, .Friction = 0.0f, .Restitution = ShipBounce});

    // The rocks drift as kinematic bodies: the ship bounces off them, and cannot push them
    for (const FOreRock& Rock : FMiningRules::MakeRocks(Run.Random))
    {
        const MEntity Entity = World.CreateEntity("Rock");
        Entity.Add<FRockComponent>({.Size = Rock.Size, .Radius = Rock.Radius, .Ore = Rock.Ore, .StartOre = Rock.StartOre});
        Entity.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Rock.Position, Rock.Angle)});
        Entity.Add<FBody2DComponent>({.Type = EBody2DType::Kinematic, .Velocity = Rock.Velocity, .AngularVelocity = FMath::RadiansToDegrees(Rock.SpinRate)});
        Entity.Add<FCollider2DComponent>({.Radius = Rock.Radius, .Friction = 0.0f});
        Run.Rocks.Add(Entity);
    }

    // The debris move as kinematic sensors, which touch nothing and notice the ship
    for (const FDebris& Piece : FMiningRules::MakeDebris(Run.Random))
    {
        const MEntity Entity = World.CreateEntity("Debris");
        Entity.Add<FDebrisComponent>();
        Entity.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Piece.Position, Piece.Angle)});
        Entity.Add<FBody2DComponent>({.Type = EBody2DType::Kinematic, .Velocity = Piece.Velocity, .AngularVelocity = FMath::RadiansToDegrees(Piece.SpinRate)});
        Entity.Add<FCollider2DComponent>({.Radius = DebrisRadius, .bSensor = true});
        Run.Debris.Add(Entity);
    }

    // Four walls just outside the world's edge. A box is as long as its facing: the side walls face up, the others to the right
    static constexpr float WallThickness = 200.0f;
    const float WallLength = 2.0f * (WorldHalfSize + WallThickness);
    const float WallCenter = WorldHalfSize + WallThickness * 0.5f;
    const FVector2 WallPlaces[] = {{WallCenter, 0.0f}, {-WallCenter, 0.0f}, {0.0f, WallCenter}, {0.0f, -WallCenter}};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const MEntity Wall = World.CreateEntity("Wall");
        Wall.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(WallPlaces[Index], Index < 2 ? FMath::Pi / 2.0f : 0.0f)});
        Wall.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {WallLength, WallThickness}});
        Run.Walls.Add(Wall);
    }

    Base = World.CreateEntity("Base");
    Base.Add<FTransformComponent>();

    Run.Oxygen = MaxOxygen;
    Run.TimeLeft = RunLength;
}

void MMiningRun::SetControls(const FShipControls& Controls)
{
    GetState().Ship.Get<FShipComponent>().Controls = Controls;
}

FShip MMiningRun::GetShip() const
{
    return FMiningRules::ReadShip(GetState().Ship);
}

TArray<FOreRock> MMiningRun::GetRocks() const
{
    TArray<FOreRock> Rocks;
    for (const MEntity Rock : GetState().Rocks)
    {
        Rocks.Add(FMiningRules::ReadRock(Rock));
    }
    return Rocks;
}

TArray<FDebris> MMiningRun::GetDebris() const
{
    TArray<FDebris> Debris;
    for (const MEntity Piece : GetState().Debris)
    {
        Debris.Add(FMiningRules::ReadDebris(Piece));
    }
    return Debris;
}

const FMiningRunComponent& MMiningRun::GetState() const
{
    ENGINE_CHECKF(RunEntity.IsValid(), "MMiningRun::Reset must run before the run is read.");
    return RunEntity.Get<FMiningRunComponent>();
}

TOptional<FOreRock> MMiningRun::GetMiningTarget() const
{
    const MEntity Rock = GetState().MiningRock;
    return Rock.IsValid() && Rock.Has<FRockComponent>() ? TOptional<FOreRock>(FMiningRules::ReadRock(Rock)) : TOptional<FOreRock>();
}

TOptional<FOreRock> MMiningRun::GetRockInRange() const
{
    const TOptional<int32> Index = FMiningRules::FindRockInRange(GetState());
    return Index.IsSet() ? TOptional<FOreRock>(FMiningRules::ReadRock(GetState().Rocks[Index.GetValue()])) : TOptional<FOreRock>();
}

bool MMiningRun::IsShipInBase() const
{
    return FMiningRules::IsInBase(FMiningRules::GetPosition(GetState().Ship));
}
