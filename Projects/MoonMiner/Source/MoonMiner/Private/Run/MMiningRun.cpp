#include "Run/MMiningRun.h"

#include "Base/MBase.h"
#include "Components/Data/Components.h"
#include "Debris/MDebris.h"
#include "Debug/MDebugDraw.h"
#include "Physics2D/MPhysics2D.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"
#include "Rocks/MRock.h"
#include "Run/Library/FMiningRules.h"
#include "Ship/MMiningLaser.h"
#include "Ship/MShipController.h"
#include "World/FScenePlane.h"

MMiningRun::MMiningRun(MWorld& InWorld, MPrefabLibrary& InPrefabs)
    : World(InWorld)
    , Prefabs(InPrefabs)
{
}

MMiningRun& MMiningRun::AddSubsystems(MWorld& World, MPrefabLibrary& Prefabs)
{
    // The physics moves the bodies; a world from the application has it already
    if (World.GetSubsystem<MPhysics2D>() == nullptr)
    {
        World.AddSubsystem<MPhysics2D>(ETickGroup::Physics);
    }
    return World.AddSubsystem<MMiningRun>(ETickGroup::Late, World, Prefabs);
}

void MMiningRun::OnFixedUpdate(MWorld&, float FixedDeltaTime)
{
    // Settings changed in play, such as a cheat, count from the next step
    Settings = FScene::GetSettings<FMiningRunSettings>(World);
    if (!IsActive() || !State.Ship.IsValid())
    {
        return;
    }
    State.HitCooldownLeft = FMath::Max(0.0f, State.HitCooldownLeft - FixedDeltaTime);
    State.HitFlashTime = FMath::Max(0.0f, State.HitFlashTime - FixedDeltaTime);
    State.BankFlashTime = FMath::Max(0.0f, State.BankFlashTime - FixedDeltaTime);

    // Outside the base the ship breathes, more while its engine fires
    if (!IsShipInBase() && !Settings.bInfiniteOxygen)
    {
        const MShipController* const Controller = State.Ship.FindBehavior<MShipController>();
        const float Use = Settings.OxygenUse + (Controller != nullptr && Controller->IsThrusting() ? Settings.ThrustOxygenUse : 0.0f);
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

TResult<void> MMiningRun::Reset(uint64 Seed)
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
    Settings = FScene::GetSettings<FMiningRunSettings>(World);
    State = FMiningRunState{.Random = MRandomStream(Seed), .Oxygen = Settings.MaxOxygen, .TimeLeft = Settings.RunLength};

    // Each size of rock takes its radius and ore from its prefab
    const FAssetId RockPrefabs[] = {Settings.SmallRock, Settings.MediumRock, Settings.LargeRock};
    float Radii[3] = {};
    int32 BaseOre[3] = {};
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const MEntity Template = Prefabs.FindPath(RockPrefabs[Index], "");
        const MRock* const Rock = Template.IsValid() ? Template.FindBehavior<MRock>() : nullptr;
        if (Rock == nullptr || !Template.Has<FCollider2DComponent>())
        {
            return MakeError("The Mining Run settings need three rock prefabs, each with a Rock behavior and a Collider 2D.");
        }
        Radii[Index] = Template.Get<FCollider2DComponent>().Radius;
        BaseOre[Index] = Rock->BaseOre;
    }

    // The ship bounces off the rocks and the walls
    TResult<MEntity> Ship = Prefabs.Instantiate(World, Settings.Ship);
    if (Ship.IsError())
    {
        return MakeError("The Mining Run settings need a ship prefab: {}", Ship.GetError().Message);
    }
    State.Ship = *Ship;
    const FScenePlane Plane = FScenePlane::Of(World);
    State.Ship.Edit<FTransformComponent>().Local = FMiningRules::MakeTransform(Plane, FVector2::Zero(), FMath::Pi / 2.0f);

    // The rocks drift as kinematic bodies: the ship bounces off them, and cannot push them
    for (const FOreRock& Rock : FMiningRules::MakeRocks(State.Random, Settings, Radii, BaseOre))
    {
        TResult<MEntity> Entity = Prefabs.Instantiate(World, RockPrefabs[static_cast<int32>(Rock.Size)]);
        if (Entity.IsError())
        {
            return MakeError("{}", Entity.GetError().Message);
        }
        Entity->Edit<FTransformComponent>().Local = FMiningRules::MakeTransform(Plane, Rock.Position, Rock.Angle);
        FBody2DComponent& Body = Entity->Edit<FBody2DComponent>();
        Body.Velocity = Rock.Velocity;
        Body.AngularVelocity = FMath::RadiansToDegrees(Rock.SpinRate);
        MRock& Behavior = *Entity->FindBehavior<MRock>();
        Behavior.Ore = Rock.Ore;
        Behavior.StartOre = Rock.StartOre;
        State.Rocks.Add(*Entity);
    }

    // The debris move as kinematic sensors, which touch nothing and notice the ship
    for (const FDebris& Piece : FMiningRules::MakeDebris(State.Random, Settings))
    {
        TResult<MEntity> Entity = Prefabs.Instantiate(World, Settings.Debris);
        if (Entity.IsError())
        {
            return MakeError("The Mining Run settings need a debris prefab: {}", Entity.GetError().Message);
        }
        Entity->Edit<FTransformComponent>().Local = FMiningRules::MakeTransform(Plane, Piece.Position, Piece.Angle);
        FBody2DComponent& Body = Entity->Edit<FBody2DComponent>();
        Body.Velocity = Piece.Velocity;
        Body.AngularVelocity = FMath::RadiansToDegrees(Piece.SpinRate);
        State.Debris.Add(*Entity);
    }

    // Four walls just outside the world's edge. A box is as long as its facing: the side walls face up, the others to the right
    static constexpr float WallThickness = 200.0f;
    const float WallLength = 2.0f * (Settings.WorldHalfSize + WallThickness);
    const float WallCenter = Settings.WorldHalfSize + WallThickness * 0.5f;
    const FVector2 WallPlaces[] = {{WallCenter, 0.0f}, {-WallCenter, 0.0f}, {0.0f, WallCenter}, {0.0f, -WallCenter}};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const MEntity Wall = World.CreateEntity("Wall");
        Wall.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Plane, WallPlaces[Index], Index < 2 ? FMath::Pi / 2.0f : 0.0f)});
        Wall.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {WallLength, WallThickness}});
        State.Walls.Add(Wall);
    }

    TResult<MEntity> Base = Prefabs.Instantiate(World, Settings.Base);
    if (Base.IsError())
    {
        return MakeError("The Mining Run settings need a base prefab: {}", Base.GetError().Message);
    }
    State.Base = *Base;
    return {};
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
            .Radius = Rock.GetRadius(),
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
    float ClosestGap = Settings.MiningRange;
    for (const MEntity Rock : State.Rocks)
    {
        const float Gap = FVector2::Distance(ShipPosition, FMiningRules::GetPosition(Rock)) - Rock.FindBehavior<MRock>()->GetRadius();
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
    return State.Ship.IsValid() && FMiningRules::GetPosition(State.Ship).LengthSquared() <= Settings.BaseRadius * Settings.BaseRadius;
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

bool MMiningRun::HitShip(MEntity Piece)
{
    if (State.HitCooldownLeft > 0.0f || Settings.bNoDebrisHits)
    {
        return false;
    }
    const FVector2 Offset = FMiningRules::GetPosition(State.Ship) - FMiningRules::GetPosition(Piece);
    const FVector2 Normal = Offset.IsNearlyZero() ? FVector2{0.0f, 1.0f} : Offset.GetSafeNormal();
    FBody2DComponent& ShipBody = State.Ship.Edit<FBody2DComponent>();
    FBody2DComponent& PieceBody = Piece.Edit<FBody2DComponent>();
    ShipBody.Velocity += Normal * Settings.DebrisPush;
    PieceBody.Velocity -= Normal * (2.0f * FVector2::DotProduct(PieceBody.Velocity, Normal));
    State.Oxygen = FMath::Max(0.0f, State.Oxygen - Settings.DebrisHitOxygen);
    State.HitCooldownLeft = Settings.HitCooldown;
    State.HitFlashTime = Settings.HitFlashLength;

    // For development: where the hit was, for a moment
    if (MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>())
    {
        const FScenePlane Plane = FScenePlane::Of(World);
        const FVector2 At = FMiningRules::GetPosition(State.Ship);
        Debug->Circle(DebrisHitsCategory, Plane.FromPlane(At), 60.0f, 1.5f);
        Debug->Text(DebrisHitsCategory, Plane.FromPlane(At + FVector2{0.0f, 90.0f}), FString::Format("-{:.0f} oxygen", Settings.DebrisHitOxygen), 1.5f);
    }
    return true;
}

int32 MMiningRun::RefillAndBank(float DeltaTime)
{
    State.Oxygen = FMath::Min(Settings.MaxOxygen, State.Oxygen + Settings.OxygenRefill * DeltaTime);
    const int32 Banked = State.CarriedOre;
    if (Banked > 0)
    {
        State.BankedOre += Banked;
        State.LastBankedOre = Banked;
        State.CarriedOre = 0;
        State.BankFlashTime = Settings.BankFlashLength;
    }
    return Banked;
}
