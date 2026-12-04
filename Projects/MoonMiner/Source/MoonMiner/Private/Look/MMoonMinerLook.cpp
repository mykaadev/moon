#include "Look/MMoonMinerLook.h"

#include "Rocks/MRock.h"

#include "Game/GameTypes.h"

MMoonMinerLook::MMoonMinerLook(FMoonMinerLookState& InLook)
    : Look(InLook)
{
}

void MMoonMinerLook::OnFixedUpdate(MWorld& World, float)
{
    const FScenePlane Plane = FScenePlane::Of(World);
    if (Look.Run == nullptr)
    {
        return;
    }
    const FMiningRunState& RunState = Look.Run->GetState();
    const FShip Ship = Look.Run->GetShip();

    FTransformComponent& Camera = Look.Camera.Get<FTransformComponent>();
    Camera.Local.Location = Look.bFollowShip ? Plane.FromPlane(Ship.Position) : FVector::Zero();
    Camera.bTeleport = Look.bCameraJump;
    Look.bCameraJump = false;
    Look.Camera.Get<FCameraComponent>().ViewSize = Look.ViewSize * (Look.bFollowShip && !Look.SpeedZoom.Keys.IsEmpty() ? Look.SpeedZoom.Evaluate(Ship.Velocity.Length()) : 1.0f);

    Look.ShipLook.Get<FSpriteComponent>().bVisible = Look.bShowShip;
    Look.Flame.Get<FSpriteComponent>().bVisible = Look.bShowFlame && Ship.bThrusting;

    // The crystal shrinks as the rock runs out of ore, and stays upright while the rock spins
    const FQuat Upright = Plane.FromPlaneAngle(0.0f);
    for (const MEntity RockEntity : RunState.Rocks)
    {
        const MRock& Rock = *RockEntity.FindBehavior<MRock>();
        const MEntity Crystal = RockEntity.FindChild("Crystal");
        const float OreFraction = static_cast<float>(Rock.Ore) / static_cast<float>(FMath::Max(1, Rock.StartOre));
        const float Scale = 0.5f + 0.5f * OreFraction;
        Crystal.Get<FTransformComponent>().Local.Scale = FVector(Scale, Scale, 1.0f);
        Crystal.Get<FTransformComponent>().Local.Rotation = RockEntity.Get<FTransformComponent>().Local.Rotation.Inverse() * Upright;
    }

    // Juice: the base pulses when ore is banked, and the ship squashes and springs back when debris hits it
    if (MTweens* const Tweens = World.GetSubsystem<MTweens>())
    {
        PlayJuice(*Tweens, RunState);
    }

    // The mining range, for development: how far the laser reaches from the ship, and a line to the rock it would mine
    MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>();
    if (Debug != nullptr && Debug->IsShown(MiningRangeCategory) && Look.bShowShip)
    {
        const FVector ShipLocation = Plane.FromPlane(Ship.Position);
        Debug->Circle(MiningRangeCategory, ShipLocation, Look.Run->GetSettings().MiningRange);
        if (const TOptional<FOreRock> Rock = Look.Run->GetRockInRange(); Rock.IsSet())
        {
            Debug->Line(MiningRangeCategory, ShipLocation, Plane.FromPlane(Rock->Position));
            Debug->Text(MiningRangeCategory, Plane.FromPlane(Rock->Position + FVector2{0.0f, Rock->Radius + 30.0f}), FString::Format("{} ore", Rock->Ore));
        }
    }
}

void MMoonMinerLook::PlayJuice(MTweens& Tweens, const FMiningRunState& RunState)
{
    // A new run starts counting again
    Look.SeenBankedOre = FMath::Min(Look.SeenBankedOre, RunState.BankedOre);
    if (RunState.BankedOre > Look.SeenBankedOre)
    {
        const MEntity Base = Look.Run->GetBase();
        if (Base.IsValid() && Base.Has<FSpriteComponent>())
        {
            if (!Tweens.IsActive(Look.BasePulse))
            {
                Look.BaseRestSize = Base.Get<FSpriteComponent>().Size;
            }
            Tweens.Cancel(Look.BasePulse);
            const FVector2 Rest = Look.BaseRestSize;
            Look.BasePulse = Tweens.Create(1.0f, 1.12f, 0.12f).WithEase(EEase::OutQuad).WithLoops(2, ETweenLoop::Yoyo).WithEntity(Base).Bind([Base, Rest](float Scale)
            {
                Base.Get<FSpriteComponent>().Size = Rest * Scale;
            });
        }
    }
    if (RunState.HitFlashTime > Look.SeenHitFlash && Look.ShipLook.IsValid())
    {
        const MEntity Ship = Look.ShipLook;
        Tweens.CancelAll(Ship);
        Tweens.Create(0.7f, 1.0f, 0.45f).WithEase(EEase::OutElastic).WithEntity(Ship).Bind([Ship](float Scale)
        {
            Ship.Get<FTransformComponent>().Local.Scale = FVector(Scale, Scale, 1.0f);
        });
    }
    Look.SeenBankedOre = RunState.BankedOre;
    Look.SeenHitFlash = RunState.HitFlashTime;
}
