#include "Run/MMiningRun.h"

#include "Base/MBase.h"
#include "Components/Data/Components.h"
#include "Debris/MDebris.h"
#include "Physics2D/MPhysics2D.h"
#include "Rocks/MRock.h"
#include "Run/Library/FMiningRules.h"
#include "Ship/MMiningLaser.h"
#include "Ship/MShipController.h"

MMiningRun::MMiningRun(MWorld& InWorld)
    : World(InWorld)
{
}

MMiningRun& MMiningRun::AddSubsystems(MWorld& World)
{
    // The physics moves the bodies; a world from the application has it already
    if (World.GetSubsystem<MPhysics2D>() == nullptr)
    {
        World.AddSubsystem<MPhysics2D>(ETickGroup::Physics);
    }
    return World.AddSubsystem<MMiningRun>(ETickGroup::Late, World);
}

void MMiningRun::OnFixedUpdate(MWorld&, float FixedDeltaTime)
{
    if (!IsActive() || !State.Ship.IsValid())
    {
        return;
    }
    State.HitCooldownLeft = FMath::Max(0.0f, State.HitCooldownLeft - FixedDeltaTime);
    State.HitFlashTime = FMath::Max(0.0f, State.HitFlashTime - FixedDeltaTime);
    State.BankFlashTime = FMath::Max(0.0f, State.BankFlashTime - FixedDeltaTime);

    // Outside the base the ship breathes, more while its engine fires
    if (!IsShipInBase())
    {
        const MShipController* const Controller = State.Ship.FindBehavior<MShipController>();
        const float Use = OxygenUse + (Controller != nullptr && Controller->IsThrusting() ? ThrustOxygenUse : 0.0f);
        State.Oxygen = FMath::Max(0.0f, State.Oxygen - Use * FixedDeltaTime);
    }
    State.TimeLeft = FMath::Max(0.0f, State.TimeLeft - FixedDeltaTime);

    // Ore still in the ship is lost; only banked ore counts
    if (State.Oxygen <= 0.0f)
    {
        State.End = ERunEnd::OutOfOxygen;
        State.CarriedOre = 0;
    }
    else if (State.TimeLeft <= 0.0f)
    {
        State.End = ERunEnd::OutOfTime;
        State.CarriedOre = 0;
    }
}

void MMiningRun::Reset(uint64 Seed)
{
    // The last run's entities go first, with their children
    for (const MEntity Rock : State.Rocks)
    {
        Rock.Destroy();
    }
    for (const MEntity Piece : State.Debris)
    {
        Piece.Destroy();
    }
    for (const MEntity Wall : State.Walls)
    {
        Wall.Destroy();
    }
    if (State.Ship.IsValid())
    {
        State.Ship.Destroy();
    }
    if (State.Base.IsValid())
    {
        State.Base.Destroy();
    }
    State = FMiningRunState{.Random = MRandomStream(Seed), .Oxygen = MaxOxygen, .TimeLeft = RunLength};

    // The ship: a dynamic body that bounces off the rocks and the walls. Without friction, a bump never turns it
    State.Ship = World.CreateEntity("Ship");
    State.Ship.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(FVector2::Zero(), FMath::Pi / 2.0f)});
    State.Ship.Add<FBody2DComponent>({.Type = EBody2DType::Dynamic});
    State.Ship.Add<FCollider2DComponent>({.Radius = ShipRadius, .Friction = 0.0f, .Restitution = ShipBounce});
    State.Ship.AddBehavior<MShipController>();
    State.Ship.AddBehavior<MMiningLaser>();

    // The rocks drift as kinematic bodies: the ship bounces off them, and cannot push them
    for (const FOreRock& Rock : FMiningRules::MakeRocks(State.Random))
    {
        const MEntity Entity = World.CreateEntity("Rock");
        Entity.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Rock.Position, Rock.Angle)});
        Entity.Add<FBody2DComponent>({.Type = EBody2DType::Kinematic, .Velocity = Rock.Velocity, .AngularVelocity = FMath::RadiansToDegrees(Rock.SpinRate)});
        Entity.Add<FCollider2DComponent>({.Radius = Rock.Radius, .Friction = 0.0f});
        MRock& Behavior = Entity.AddBehavior<MRock>();
        Behavior.Size = Rock.Size;
        Behavior.Radius = Rock.Radius;
        Behavior.Ore = Rock.Ore;
        Behavior.StartOre = Rock.StartOre;
        State.Rocks.Add(Entity);
    }

    // The debris move as kinematic sensors, which touch nothing and notice the ship
    for (const FDebris& Piece : FMiningRules::MakeDebris(State.Random))
    {
        const MEntity Entity = World.CreateEntity("Debris");
        Entity.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Piece.Position, Piece.Angle)});
        Entity.Add<FBody2DComponent>({.Type = EBody2DType::Kinematic, .Velocity = Piece.Velocity, .AngularVelocity = FMath::RadiansToDegrees(Piece.SpinRate)});
        Entity.Add<FCollider2DComponent>({.Radius = DebrisRadius, .bSensor = true});
        Entity.AddBehavior<MDebris>();
        State.Debris.Add(Entity);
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
        State.Walls.Add(Wall);
    }

    State.Base = World.CreateEntity("Base");
    State.Base.Add<FTransformComponent>();
    State.Base.AddBehavior<MBase>();
}

void MMiningRun::SetControls(const FShipControls& Controls)
{
    if (MShipController* const Controller = State.Ship.FindBehavior<MShipController>())
    {
        Controller->Controls = Controls;
        Controller->bReadsInput = false;
    }
}

void MMiningRun::SetPlayerControlled(bool bPlayer)
{
    if (MShipController* const Controller = State.Ship.FindBehavior<MShipController>())
    {
        Controller->bReadsInput = bPlayer;
        Controller->Controls = {};
    }
}

FShip MMiningRun::GetShip() const
{
    const MShipController* const Controller = State.Ship.FindBehavior<MShipController>();
    return {
        .Position = FMiningRules::GetPosition(State.Ship),
        .PreviousPosition = FMiningRules::GetPreviousPosition(State.Ship),
        .Velocity = State.Ship.Get<FBody2DComponent>().Velocity,
        .Angle = FMiningRules::GetAngle(State.Ship),
        .bThrusting = Controller != nullptr && Controller->IsThrusting(),
    };
}

TArray<FOreRock> MMiningRun::GetRocks() const
{
    TArray<FOreRock> Rocks;
    for (const MEntity Entity : State.Rocks)
    {
        const MRock& Rock = *Entity.FindBehavior<MRock>();
        const FBody2DComponent& Body = Entity.Get<FBody2DComponent>();
        Rocks.Add({
            .Position = FMiningRules::GetPosition(Entity),
            .PreviousPosition = FMiningRules::GetPreviousPosition(Entity),
            .Velocity = Body.Velocity,
            .Angle = FMiningRules::GetAngle(Entity),
            .SpinRate = FMath::DegreesToRadians(Body.AngularVelocity),
            .Size = Rock.Size,
            .Radius = Rock.Radius,
            .Ore = Rock.Ore,
            .StartOre = Rock.StartOre,
        });
    }
    return Rocks;
}

TArray<FDebris> MMiningRun::GetDebris() const
{
    TArray<FDebris> Debris;
    for (const MEntity Piece : State.Debris)
    {
        const FBody2DComponent& Body = Piece.Get<FBody2DComponent>();
        Debris.Add({
            .Position = FMiningRules::GetPosition(Piece),
            .PreviousPosition = FMiningRules::GetPreviousPosition(Piece),
            .Velocity = Body.Velocity,
            .Angle = FMiningRules::GetAngle(Piece),
            .SpinRate = FMath::DegreesToRadians(Body.AngularVelocity),
        });
    }
    return Debris;
}

MEntity MMiningRun::GetMiningRock() const
{
    const MMiningLaser* const Laser = State.Ship.IsValid() ? State.Ship.FindBehavior<MMiningLaser>() : nullptr;
    const MEntity Rock = Laser != nullptr ? Laser->GetTarget() : MEntity();
    return Rock.IsValid() ? Rock : MEntity();
}

TOptional<FOreRock> MMiningRun::GetMiningTarget() const
{
    const int32 Index = State.Rocks.Find(GetMiningRock());
    return Index != IndexNone ? TOptional<FOreRock>(GetRocks()[Index]) : TOptional<FOreRock>();
}

MEntity MMiningRun::FindRockInRange() const
{
    const FVector2 ShipPosition = FMiningRules::GetPosition(State.Ship);
    MEntity Closest;
    float ClosestGap = MiningRange;
    for (const MEntity Rock : State.Rocks)
    {
        const float Gap = FVector2::Distance(ShipPosition, FMiningRules::GetPosition(Rock)) - Rock.FindBehavior<MRock>()->Radius;
        if (Gap <= ClosestGap)
        {
            ClosestGap = Gap;
            Closest = Rock;
        }
    }
    return Closest;
}

TOptional<FOreRock> MMiningRun::GetRockInRange() const
{
    const int32 Index = State.Rocks.Find(FindRockInRange());
    return Index != IndexNone ? TOptional<FOreRock>(GetRocks()[Index]) : TOptional<FOreRock>();
}

bool MMiningRun::IsShipInBase() const
{
    return State.Ship.IsValid() && FMiningRules::GetPosition(State.Ship).LengthSquared() <= BaseRadius * BaseRadius;
}

void MMiningRun::RemoveRock(MEntity Rock)
{
    const int32 Index = State.Rocks.Find(Rock);
    if (Index != IndexNone)
    {
        State.Rocks.RemoveAtSwap(Index);
    }
    Rock.Destroy();
}

void MMiningRun::HitShip(MEntity Piece)
{
    if (State.HitCooldownLeft > 0.0f)
    {
        return;
    }
    const FVector2 Offset = FMiningRules::GetPosition(State.Ship) - FMiningRules::GetPosition(Piece);
    const FVector2 Normal = Offset.IsNearlyZero() ? FVector2{0.0f, 1.0f} : Offset.GetSafeNormal();
    FBody2DComponent& ShipBody = State.Ship.Get<FBody2DComponent>();
    FBody2DComponent& PieceBody = Piece.Get<FBody2DComponent>();
    ShipBody.Velocity += Normal * DebrisPush;
    PieceBody.Velocity -= Normal * (2.0f * FVector2::DotProduct(PieceBody.Velocity, Normal));
    State.Oxygen = FMath::Max(0.0f, State.Oxygen - DebrisHitOxygen);
    State.HitCooldownLeft = HitCooldown;
    State.HitFlashTime = HitFlashLength;
}

void MMiningRun::RefillAndBank(float DeltaTime)
{
    State.Oxygen = FMath::Min(MaxOxygen, State.Oxygen + OxygenRefill * DeltaTime);
    if (State.CarriedOre > 0)
    {
        State.BankedOre += State.CarriedOre;
        State.LastBankedOre = State.CarriedOre;
        State.CarriedOre = 0;
        State.BankFlashTime = BankFlashLength;
    }
}
