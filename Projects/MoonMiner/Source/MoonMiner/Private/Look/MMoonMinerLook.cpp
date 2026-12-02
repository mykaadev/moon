#include "Look/MMoonMinerLook.h"

#include "Game/GameTypes.h"

MMoonMinerLook::MMoonMinerLook(FMoonMinerLookState& InLook)
    : Look(InLook)
{
}

void MMoonMinerLook::OnFixedUpdate(MWorld& World, float)
{
    if (Look.Run == nullptr)
    {
        return;
    }
    const FMiningRunComponent& RunState = Look.Run->GetState();
    const FShip Ship = Look.Run->GetShip();

    FTransformComponent& Camera = Look.Camera.Get<FTransformComponent>();
    Camera.Local.Location = Look.bFollowShip ? FTopDownPlane::FromPlane(Ship.Position) : FVector::Zero();
    Camera.bTeleport = Look.bCameraJump;
    Look.bCameraJump = false;
    Look.Camera.Get<FCameraComponent>().ViewSize = Look.ViewSize * (Look.bFollowShip && !Look.SpeedZoom.Keys.IsEmpty() ? Look.SpeedZoom.Evaluate(Ship.Velocity.Length()) : 1.0f);

    Look.ShipLook.Get<FSpriteComponent>().bVisible = Look.bShowShip;
    Look.Flame.Get<FSpriteComponent>().bVisible = Look.bShowFlame && Ship.bThrusting;

    // The crystal shrinks as the rock runs out of ore, and stays upright while the rock spins
    const FQuat Upright = FTopDownPlane::FromPlaneAngle(0.0f);
    for (const MEntity RockEntity : RunState.Rocks)
    {
        const FRockComponent& Rock = RockEntity.Get<FRockComponent>();
        const MEntity Crystal = RockEntity.Get<FMoonMinerCrystalComponent>().Crystal;
        const float OreFraction = static_cast<float>(Rock.Ore) / static_cast<float>(FMath::Max(1, Rock.StartOre));
        const float Size = Rock.Radius * (0.6f + 0.6f * OreFraction);
        Crystal.Get<FSpriteComponent>().Size = {Size, Size};
        Crystal.Get<FTransformComponent>().Local.Rotation = RockEntity.Get<FTransformComponent>().Local.Rotation.Inverse() * Upright;
    }

    // The mining range, for development: how far the laser reaches from the ship, and a line to the rock it would mine
    MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>();
    if (Debug != nullptr && Debug->IsShown(MiningRangeCategory) && Look.bShowShip)
    {
        const FVector ShipLocation = FTopDownPlane::FromPlane(Ship.Position);
        Debug->Circle(MiningRangeCategory, ShipLocation, MMiningRun::MiningRange);
        if (const TOptional<FOreRock> Rock = Look.Run->GetRockInRange(); Rock.IsSet())
        {
            Debug->Line(MiningRangeCategory, ShipLocation, FTopDownPlane::FromPlane(Rock->Position));
        }
    }
}

void MMoonMinerLook::OnUpdate(MWorld&, float)
{
    if (Look.Run == nullptr)
    {
        return;
    }

    // The flame's wide end stays on the engine while its length flickers
    const float FlameLength = FlameSpriteSize * (0.85f + 0.15f * FMath::Sin(Look.ElapsedTime * 40.0f));
    Look.Flame.Get<FSpriteComponent>().Size = {FlameLength, FlameSpriteSize * 0.7f};
    Look.Flame.Get<FTransformComponent>().Local.Location = {-(EngineOffset + FlameLength * 0.5f), 0.0f, 0.0f};

    // The base turns with real time, so it is not blended between steps
    FTransformComponent& Base = Look.Run->GetBase().Get<FTransformComponent>();
    Base.Local.Rotation = FTopDownPlane::FromPlaneAngle(Look.ElapsedTime * 0.1f);
    Base.bTeleport = true;
}
