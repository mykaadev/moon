#include "Look/MMoonMinerLook.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Rocks/MRock.h"
#include "Run/MMiningRun.h"
#include "Tweens/MTweens.h"
#include "World/FScenePlane.h"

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
    const FScenePlane Plane = FScenePlane::Of(World);
    const FShip Ship = Look.Run->GetShip();
    MoveCamera(Plane, Ship);
    Look.ShipLook.Edit<FSpriteComponent>().bVisible = Look.bShowShip;
    ShapeCrystals(Plane);

    // Juice: the base pulses when ore is banked, and the ship squashes and springs back when debris hits it
    if (MTweens* const Tweens = World.GetSubsystem<MTweens>())
    {
        PlayJuice(*Tweens, Look.Run->GetState());
    }
    MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>();
    if (Debug != nullptr && Debug->IsShown(MiningRangeCategory) && Look.bShowShip)
    {
        DrawMiningRange(*Debug, Plane, Ship);
    }
}

void MMoonMinerLook::MoveCamera(const FScenePlane& Plane, const FShip& Ship)
{
    FTransformComponent& Camera = Look.Camera.Edit<FTransformComponent>();
    Camera.Local.Location = Look.bFollowShip ? Plane.FromPlane(Ship.Position) : FVector::Zero();
    Camera.bTeleport = Look.bCameraJump;
    Look.bCameraJump = false;
    const bool bZooms = Look.bFollowShip && !Look.SpeedZoom.Keys.IsEmpty();
    Look.Camera.Edit<FCameraComponent>().ViewSize = Look.ViewSize * (bZooms ? Look.SpeedZoom.Evaluate(Ship.Velocity.Length()) : 1.0f);
}

void MMoonMinerLook::ShapeCrystals(const FScenePlane& Plane)
{
    const FQuat Upright = Plane.FromPlaneAngle(0.0f);
    for (const MEntity RockEntity : Look.Run->GetState().Rocks)
    {
        const MRock& Rock = *RockEntity.FindBehavior<MRock>();
        const float OreFraction = static_cast<float>(Rock.Ore) / static_cast<float>(FMath::Max(1, Rock.StartOre));
        const float Scale = 0.5f + 0.5f * OreFraction;
        FTransformComponent& Crystal = RockEntity.FindChild("Crystal").Edit<FTransformComponent>();
        Crystal.Local.Scale = FVector(Scale, Scale, 1.0f);
        Crystal.Local.Rotation = RockEntity.Get<FTransformComponent>().Local.Rotation.Inverse() * Upright;
    }
}

void MMoonMinerLook::DrawMiningRange(MDebugDraw& Debug, const FScenePlane& Plane, const FShip& Ship) const
{
    const FVector ShipLocation = Plane.FromPlane(Ship.Position);
    Debug.Circle(MiningRangeCategory, ShipLocation, Look.Run->GetSettings().MiningRange);
    if (const TOptional<FOreRock> Rock = Look.Run->GetRockInRange(); Rock.IsSet())
    {
        Debug.Line(MiningRangeCategory, ShipLocation, Plane.FromPlane(Rock->Position));
        Debug.Text(MiningRangeCategory, Plane.FromPlane(Rock->Position + FVector2{0.0f, Rock->Radius + 30.0f}), FString::Format("{} ore", Rock->Ore));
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
            { Base.Edit<FSpriteComponent>().Size = Rest * Scale; });
        }
    }
    if (RunState.HitFlashTime > Look.SeenHitFlash && Look.ShipLook.IsValid())
    {
        const MEntity Ship = Look.ShipLook;
        Tweens.CancelAll(Ship);
        Tweens.Create(0.7f, 1.0f, 0.45f).WithEase(EEase::OutElastic).WithEntity(Ship).Bind([Ship](float Scale)
        { Ship.Edit<FTransformComponent>().Local.Scale = FVector(Scale, Scale, 1.0f); });
    }
    Look.SeenBankedOre = RunState.BankedOre;
    Look.SeenHitFlash = RunState.HitFlashTime;
}
