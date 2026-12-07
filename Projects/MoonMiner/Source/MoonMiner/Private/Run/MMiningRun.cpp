#include "Run/MMiningRun.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rocks/MRock.h"
#include "Run/Library/FMiningRules.h"
#include "Scenes/Library/FScene.h"
#include "Ship/MMiningLaser.h"
#include "Ship/MShipController.h"
#include "World/FScenePlane.h"

MMiningRun::MMiningRun(MWorld& InWorld, MPrefabLibrary& InPrefabs)
    : World(InWorld), Prefabs(InPrefabs)
{
}

MMiningRun& MMiningRun::AddSubsystems(MWorld& World, MPrefabLibrary& Prefabs)
{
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
        const bool bThrusting = Controller != nullptr && Controller->IsThrusting();
        const float Use = Settings.OxygenUse + (bThrusting ? Settings.ThrustOxygenUse : 0.0f);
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
    DestroyEntities();
    Settings = FScene::GetSettings<FMiningRunSettings>(World);
    State = FMiningRunState{
        .Random = MRandomStream(Seed),
        .Oxygen = Settings.MaxOxygen,
        .TimeLeft = Settings.RunLength,
    };

    // Each size of rock takes its radius and ore from its prefab
    const TResult<FRockSizes> Sizes = ReadRockSizes();
    if (Sizes.IsError())
    {
        return Sizes.GetError();
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    if (const TResult<void> Made = MakeShip(Plane); Made.IsError())
    {
        return Made.GetError();
    }
    if (const TResult<void> Made = MakeRocks(Plane, Sizes.GetValue()); Made.IsError())
    {
        return Made.GetError();
    }
    if (const TResult<void> Made = MakeDebris(Plane); Made.IsError())
    {
        return Made.GetError();
    }
    MakeWalls(Plane);
    TResult<MEntity> Base = Prefabs.Instantiate(World, Settings.Base);
    if (Base.IsError())
    {
        return MakeError("The Mining Run settings need a base prefab: {}", Base.GetError().Message);
    }
    State.Base = *Base;
    return {};
}

void MMiningRun::DestroyEntities()
{
    // Destroying an entity destroys its children too
    for (const TArray<MEntity>* const Entities : {&State.Rocks, &State.Debris, &State.Walls})
    {
        for (const MEntity Entity : *Entities)
        {
            Entity.Destroy();
        }
    }
    for (const MEntity Entity : {State.Ship, State.Base})
    {
        if (Entity.IsValid())
        {
            Entity.Destroy();
        }
    }
}

FAssetId MMiningRun::GetRockPrefab(ERockSize Size) const
{
    const FAssetId RockPrefabs[] = {Settings.SmallRock, Settings.MediumRock, Settings.LargeRock};
    static_assert(GetArrayCount(RockPrefabs) == static_cast<int32>(ERockSize::Count), "One prefab for each rock size.");
    return RockPrefabs[static_cast<int32>(Size)];
}

TResult<FRockSizes> MMiningRun::ReadRockSizes() const
{
    FRockSizes Sizes;
    for (int32 Index = 0; Index < Sizes.Num(); ++Index)
    {
        const MEntity Template = Prefabs.FindPath(GetRockPrefab(static_cast<ERockSize>(Index)), "");
        const MRock* const Rock = Template.IsValid() ? Template.FindBehavior<MRock>() : nullptr;
        if (Rock == nullptr || !Template.Has<FCollider2DComponent>())
        {
            return MakeError("The Mining Run settings need three rock prefabs, each with a Rock behavior and a "
                             "Collider 2D.");
        }
        Sizes[Index] = {.Radius = Template.Get<FCollider2DComponent>().Radius, .BaseOre = Rock->BaseOre};
    }
    return Sizes;
}

TResult<void> MMiningRun::MakeShip(const FScenePlane& Plane)
{
    // The ship bounces off the rocks and the walls
    TResult<MEntity> Ship = Prefabs.Instantiate(World, Settings.Ship);
    if (Ship.IsError())
    {
        return MakeError("The Mining Run settings need a ship prefab: {}", Ship.GetError().Message);
    }
    State.Ship = *Ship;
    const FTransform Facing = FMiningRules::MakeTransform(Plane, FVector2::Zero(), FMath::Pi / 2.0f);
    State.Ship.Edit<FTransformComponent>().Local = Facing;
    return {};
}

TResult<void> MMiningRun::MakeRocks(const FScenePlane& Plane, const FRockSizes& Sizes)
{
    // The rocks drift as kinematic bodies: the ship bounces off them, and cannot push them
    for (const FOreRock& Rock : FMiningRules::MakeRocks(State.Random, Settings, Sizes))
    {
        TResult<MEntity> Entity =
            MakeMover(GetRockPrefab(Rock.Size), Plane, Rock.Position, Rock.Angle, Rock.Velocity, Rock.SpinRate);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        MRock& Behavior = *Entity->FindBehavior<MRock>();
        Behavior.Ore = Rock.Ore;
        Behavior.StartOre = Rock.StartOre;
        State.Rocks.Add(*Entity);
    }
    return {};
}

TResult<void> MMiningRun::MakeDebris(const FScenePlane& Plane)
{
    // The debris move as kinematic sensors, which touch nothing and notice the ship
    for (const FDebris& Piece : FMiningRules::MakeDebris(State.Random, Settings))
    {
        TResult<MEntity> Entity =
            MakeMover(Settings.Debris, Plane, Piece.Position, Piece.Angle, Piece.Velocity, Piece.SpinRate);
        if (Entity.IsError())
        {
            return MakeError("The Mining Run settings need a debris prefab: {}", Entity.GetError().Message);
        }
        State.Debris.Add(*Entity);
    }
    return {};
}

TResult<MEntity> MMiningRun::MakeMover(FAssetId Prefab, const FScenePlane& Plane, FVector2 Position, float Angle,
    FVector2 Velocity, float SpinRate)
{
    TResult<MEntity> Entity = Prefabs.Instantiate(World, Prefab);
    if (Entity.IsError())
    {
        return Entity;
    }
    Entity->Edit<FTransformComponent>().Local = FMiningRules::MakeTransform(Plane, Position, Angle);
    FBody2DComponent& Body = Entity->Edit<FBody2DComponent>();
    Body.Velocity = Velocity;
    Body.AngularVelocity = FMath::RadiansToDegrees(SpinRate);
    return Entity;
}

void MMiningRun::MakeWalls(const FScenePlane& Plane)
{
    // Four walls just outside the world's edge. A box is as long as its facing: the side walls face up, the others
    // to the right
    const float WallLength = 2.0f * (Settings.WorldHalfSize + WallThickness);
    const float WallCenter = Settings.WorldHalfSize + WallThickness * 0.5f;
    const FVector2 WallPlaces[] = {{WallCenter, 0.0f}, {-WallCenter, 0.0f}, {0.0f, WallCenter}, {0.0f, -WallCenter}};
    for (int32 Index = 0; Index < GetArrayCount(WallPlaces); ++Index)
    {
        const MEntity Wall = World.CreateEntity("Wall");
        const float Angle = Index < 2 ? FMath::Pi / 2.0f : 0.0f;
        Wall.Add<FTransformComponent>({.Local = FMiningRules::MakeTransform(Plane, WallPlaces[Index], Angle)});
        Wall.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {WallLength, WallThickness}});
        State.Walls.Add(Wall);
    }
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
    return Laser != nullptr && Laser->GetTarget().IsValid() ? Laser->GetTarget() : MEntity();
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
        const float Distance = FVector2::Distance(ShipPosition, FMiningRules::GetPosition(Rock));
        const float Gap = Distance - Rock.FindBehavior<MRock>()->GetRadius();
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
    const float BaseRadiusSquared = Settings.BaseRadius * Settings.BaseRadius;
    return State.Ship.IsValid() && FMiningRules::GetPosition(State.Ship).LengthSquared() <= BaseRadiusSquared;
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
        const FString Label = FString::Format("-{:.0f} oxygen", Settings.DebrisHitOxygen);
        Debug->Text(DebrisHitsCategory, Plane.FromPlane(At + FVector2{0.0f, 90.0f}), Label, 1.5f);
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
